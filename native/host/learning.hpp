// SPDX-License-Identifier: GPL-2.0-or-later
// Bridge from typing events to the personal store: apply loaded data, queue learned choices.
// Part of the VietGPT.exe translation unit: include only from windows_host.cpp,
// directly or through another native/host header. See native/host/README.md.
#pragma once
#include "state.hpp"

namespace {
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
    if ((testOnly && !integrationLearningTest) || elevatedHost || !personalData.learning || word.empty() || word.size() > 32) return;
    if (pendingLearning.size() >= 64) { learningQueueOverflow = true; PostMessageW(hostWindow, PersonalFlush, 0, 0); return; }
    pendingLearning.push_back({PersonalOp::Undo, normalize(word)});
    PostMessageW(hostWindow, PersonalFlush, 0, 0);
}
void queueAutomaticPair(const std::wstring& source, const std::wstring& target) {
    if ((testOnly && !integrationLearningTest) || elevatedHost || !personalData.learning) return;
    try {
        auto normalizedSource = personalWord(source), normalizedTarget = personalWord(target, true);
        if (normalizedSource == normalizedTarget) return;
        auto existing = personalData.replacements.find(normalizedSource);
        if (existing != personalData.replacements.end() && existing->second == normalizedTarget) return;
        // A context-only correction must not become an unconditional personal rule.
        if (composition.corrector.correct(normalizedSource) != normalizedTarget) return;
        if (pendingLearning.size() >= 64) {
            learningQueueOverflow = true; PostMessageW(hostWindow, PersonalFlush, 0, 0); return;
        }
        pendingLearning.push_back({PersonalOp::AutoReplace, normalizedSource, normalizedTarget});
        ++counters.pairsQueued;
        PostMessageW(hostWindow, PersonalFlush, 0, 0);
    } catch (...) {
        // Tokens outside the personal-word contract are intentionally not recorded.
    }
}
void queueSuspicion(const std::wstring& source, const std::wstring& suggestion, const std::wstring& context) {
    if ((testOnly && !integrationLearningTest) || elevatedHost || !personalData.learning || source.empty() || suggestion.empty()) return;
    if (pendingLearning.size() >= 64) { learningQueueOverflow = true; PostMessageW(hostWindow, PersonalFlush, 0, 0); return; }
    try {
        PersonalMutation mutation{PersonalOp::Review, personalWord(source), personalWord(suggestion, true)};
        if (personalData.dismissedReviews.count({mutation.source, mutation.target})) return;
        mutation.context = personalContext(context);
        pendingLearning.push_back(std::move(mutation));
        ++counters.reviewsQueued;
        PostMessageW(hostWindow, PersonalFlush, 0, 0);
    } catch (...) {
        // Only validated, bounded tokens/context may enter the review queue.
    }
}
}  // namespace
