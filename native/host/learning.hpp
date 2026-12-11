// SPDX-License-Identifier: GPL-2.0-or-later
// Bridge from typing events to the personal store: apply loaded data, queue learned choices.
// Part of the VietKeyboard.exe translation unit: include only from windows_host.cpp,
// directly or through another native/host header. See native/host/README.md.
#pragma once
#include "state.hpp"

namespace {
// The hook never waits on the personal writer: it queues here and the host window
// hands the queue to PersonalWorker (PersonalFlush). A full queue is reported there.
constexpr size_t LearningQueueLimit = 64;
// The personal store is loaded and written by the real host and the two personal harnesses.
bool personalStoreEnabled() { return !testOnly || integrationLearningTest || integrationPersonalFocusTest; }
// Harness runs never learn, except the learning harness on its own fixture file; an
// elevated host never writes per-user state.
bool learningActive() { return !(testOnly && !integrationLearningTest) && !elevatedHost && personalData.learning; }
bool learningQueueFull() {
    if (pendingLearning.size() < LearningQueueLimit) return false;
    learningQueueOverflow = true; PostMessageW(hostWindow, PersonalFlush, 0, 0); return true;
}
void enqueueLearning(PersonalMutation mutation) {
    pendingLearning.push_back(std::move(mutation));
    PostMessageW(hostWindow, PersonalFlush, 0, 0);
}
void applyPersonal(const PersonalData& data) {
    for (const auto& word : personalData.protectedWords)
        if (!data.protectedWords.count(word)) composition.corrector.exceptions.erase(word);
    personalData = data;
    composition.corrector.personalProtected = data.protectedWords;
    composition.corrector.personalRules = data.replacements;
    composition.corrector.dismissedReviews = data.dismissedReviews;
    composition.corrector.novelInference = data.learning;
    composition.corrector.personalWords.clear();
    for (const auto& entry : data.replacements) composition.corrector.personalWords.insert(lower(entry.second));
    // Saves happen while typing continues: only evidence the new choices invalidate is dropped.
    const auto& left = composition.leftContext;
    if (std::any_of(left.begin(), left.end(), [](const std::wstring& word) { return composition.corrector.excludedWord(word); }))
        composition.leftContext.clear();
}
void queueUndoLearning(const std::wstring& word) {
    if (!learningActive() || word.empty() || word.size() > 32 || learningQueueFull()) return;
    enqueueLearning({PersonalOp::Undo, normalize(word)});
}
void queueAutomaticPair(const std::wstring& source, const std::wstring& target) {
    if (!learningActive()) return;
    try {
        auto normalizedSource = personalWord(source), normalizedTarget = personalWord(target, true);
        if (normalizedSource == normalizedTarget) return;
        auto existing = personalData.replacements.find(normalizedSource);
        if (existing != personalData.replacements.end() && existing->second == normalizedTarget) return;
        // A context-only correction must not become an unconditional personal rule.
        if (composition.corrector.correct(normalizedSource) != normalizedTarget) return;
        if (learningQueueFull()) return;
        enqueueLearning({PersonalOp::AutoReplace, normalizedSource, normalizedTarget});
        ++counters.pairsQueued;
    } catch (...) {
        // Tokens outside the personal-word contract are intentionally not recorded.
    }
}
void queueSuspicion(const std::wstring& source, const std::wstring& suggestion, const std::wstring& context) {
    if (!learningActive() || source.empty() || suggestion.empty() || learningQueueFull()) return;
    try {
        PersonalMutation mutation{PersonalOp::Review, personalWord(source), personalWord(suggestion, true)};
        if (personalData.dismissedReviews.count({mutation.source, mutation.target})) return;
        mutation.context = personalContext(context);
        enqueueLearning(std::move(mutation));
        ++counters.reviewsQueued;
    } catch (...) {
        // Only validated, bounded tokens/context may enter the review queue.
    }
}
// Hook side: remember the token only; the candidate search waits for ReviewCompute.
void deferSuspicion(const std::wstring& source, const std::wstring& context) {
    if (!learningActive() || source.empty()) return;
    if (pendingReviews.size() >= ReviewQueueLimit) return; // A burst only loses optional review rows.
    pendingReviews.push_back({source, context});
    PostMessageW(hostWindow, ReviewCompute, 0, 0); // Extra posts find an empty queue.
}
// Host window side: rank with the corrector state of now, so a choice saved in between counts.
void computePendingReviews() {
    while (!pendingReviews.empty()) {
        auto item = std::move(pendingReviews.front());
        pendingReviews.pop_front();
        auto suggestion = composition.corrector.reviewSuggestion(item.source);
        if (!suggestion.empty()) queueSuspicion(item.source, suggestion, item.context);
    }
}
}  // namespace
