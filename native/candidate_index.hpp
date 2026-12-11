// SPDX-License-Identifier: GPL-2.0-or-later
// Sub-linear candidate lookup for inference and review suggestions.
//
// The index only narrows the pool; every decision below re-checks the candidate
// with the same distance and evidence rules the linear scan used, so it can never
// add a candidate the linear scan would reject. Symmetric deletes of depth two
// find every pair within optimal-string-alignment distance two (substitution: one
// delete per side; insertion: one delete on one side; adjacent swap: delete one of
// the two letters per side), so it can never drop one either. Variants are stored
// as 32-bit hashes: a collision only adds a candidate, which is then re-checked.
// docs/CANDIDATE_ENGINE.md has the design, review and differential test.
#pragma once
#include "generated_data.hpp"
#include "text_metrics.hpp"
#include <algorithm>
#include <cstdint>
#include <set>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

namespace viet_keyboard {

struct CandidateEntry {
    std::wstring keys, target, skeleton;
    int frequency = 0;
};

using DismissedReviews = std::set<std::pair<std::wstring, std::wstring>>;

// Letter-presence bits. One edit flips at most two bits (a substitution removes one
// letter and adds another), so distance d implies popcount(x ^ y) <= 2d.
inline uint32_t letterMask(const std::wstring& word) {
    uint32_t mask = 0;
    for (wchar_t c : word)
        mask |= 1u << (c >= L'a' && c <= L'z' ? unsigned(c - L'a') : 26u + (uint32_t(c) * 2654435761u >> 16) % 6u);
    return mask;
}
inline bool maskWithin(uint32_t a, uint32_t b, int distance) { return __builtin_popcount(a ^ b) <= 2 * distance; }

constexpr size_t maxIndexedLength = 24;
constexpr size_t maxVariants = 1 + maxIndexedLength + maxIndexedLength * (maxIndexedLength - 1) / 2;

inline uint32_t mixHash(uint32_t hash, uint32_t value) { return (hash ^ value) * 16777619u; }

// Sorted, distinct hashes of text[from..] after deleting at most `depth` (1 or 2) characters.
inline size_t variantHashes(const std::wstring& text, size_t from, uint32_t seed, uint32_t* out, int depth = 2) {
    const size_t n = text.size(), none = size_t(-1);
    auto skipping = [&](size_t a, size_t b) {
        uint32_t hash = seed;
        for (size_t i = from; i < n; ++i) if (i != a && i != b) hash = mixHash(hash, uint32_t(text[i]));
        return hash;
    };
    size_t count = 0;
    out[count++] = skipping(none, none);
    for (size_t a = from; a < n; ++a) {
        out[count++] = skipping(a, none);
        if (depth > 1) for (size_t b = a + 1; b < n; ++b) out[count++] = skipping(a, b);
    }
    std::sort(out, out + count);
    return size_t(std::unique(out, out + count) - out);
}

// Hash -> ids in three flat arrays: one allocation each, binary-searched.
class FlatPostings {
public:
    void build(std::vector<std::pair<uint32_t, uint32_t>> pairs) {
        std::sort(pairs.begin(), pairs.end());
        pairs.erase(std::unique(pairs.begin(), pairs.end()), pairs.end());
        hashes_.clear(); offsets_.clear(); ids_.clear(); ids_.reserve(pairs.size());
        for (const auto& pair : pairs) {
            if (hashes_.empty() || hashes_.back() != pair.first) { hashes_.push_back(pair.first); offsets_.push_back(uint32_t(ids_.size())); }
            ids_.push_back(pair.second);
        }
        offsets_.push_back(uint32_t(ids_.size()));
        hashes_.shrink_to_fit(); offsets_.shrink_to_fit();
    }
    template <class Visit> void each(uint32_t hash, Visit&& visit) const {
        auto found = std::lower_bound(hashes_.begin(), hashes_.end(), hash);
        if (found == hashes_.end() || *found != hash) return;
        size_t slot = size_t(found - hashes_.begin());
        for (uint32_t i = offsets_[slot]; i < offsets_[slot + 1]; ++i) visit(ids_[i]);
    }
    size_t bytes() const { return (hashes_.capacity() + offsets_.capacity() + ids_.capacity()) * sizeof(uint32_t); }

private:
    std::vector<uint32_t> hashes_, offsets_, ids_;
};

class CandidateIndex {
public:
    CandidateIndex() = default;
    explicit CandidateIndex(std::vector<CandidateEntry> entries) : entries_(std::move(entries)) {
        std::vector<std::pair<uint32_t, uint32_t>> keys, targets1, targets2, skeletons;
        uint32_t buffer[maxVariants], shallow[maxVariants];
        for (uint32_t id = 0; id < entries_.size(); ++id) {
            const auto& entry = entries_[id];
            keyMasks_.push_back(letterMask(entry.keys));
            targetMasks_.push_back(letterMask(entry.target));
            skeletons.emplace_back(exactHash(entry.skeleton), id);
            if (entry.keys.size() > maxIndexedLength || entry.target.size() > maxIndexedLength) {
                overflow_.push_back(id); continue; // Never seen in practice; scanned on every query.
            }
            if (!entry.keys.empty()) {
                size_t count = variantHashes(entry.keys, 1, keySeed(entry.keys[0]), buffer);
                for (size_t i = 0; i < count; ++i) keys.emplace_back(buffer[i], id);
            }
            // Split by deletion depth: distance-one matches only need the shallow half.
            size_t shallowCount = variantHashes(entry.target, 0, targetSeed, shallow, 1);
            size_t count = variantHashes(entry.target, 0, targetSeed, buffer);
            for (size_t i = 0; i < shallowCount; ++i) targets1.emplace_back(shallow[i], id);
            for (size_t i = 0; i < count; ++i)
                if (!std::binary_search(shallow, shallow + shallowCount, buffer[i])) targets2.emplace_back(buffer[i], id);
        }
        keys_.build(std::move(keys)); targets1_.build(std::move(targets1)); targets2_.build(std::move(targets2));
        skeletons_.build(std::move(skeletons));
    }
    const std::vector<CandidateEntry>& entries() const { return entries_; }
    uint32_t keyMask(uint32_t id) const { return keyMasks_[id]; }
    uint32_t targetMask(uint32_t id) const { return targetMasks_[id]; }
    size_t bytes() const {
        size_t total = keys_.bytes() + targets1_.bytes() + targets2_.bytes() + skeletons_.bytes() +
                       (keyMasks_.capacity() + targetMasks_.capacity() + overflow_.capacity()) * sizeof(uint32_t);
        for (const auto& e : entries_)
            total += sizeof(e) + (e.keys.capacity() + e.target.capacity() + e.skeleton.capacity()) * sizeof(wchar_t);
        return total;
    }
    // Entries whose accent skeleton equals `skeleton`.
    std::vector<uint32_t> sameSkeleton(const std::wstring& skeleton) const {
        std::vector<uint32_t> ids;
        skeletons_.each(exactHash(skeleton), [&](uint32_t id) { if (entries_[id].skeleton == skeleton) ids.push_back(id); });
        return ids;
    }
    // Superset of the entries whose Telex keys start with word[0] and lie within distance two.
    std::vector<uint32_t> nearKeys(const std::wstring& word) const {
        if (word.empty()) return {};
        return lookup(keys_, nullptr, word, 1, keySeed(word[0]), 2);
    }
    // Superset of the entries whose target lies within `distance` (1 or 2) of `word`.
    std::vector<uint32_t> nearTargets(const std::wstring& word, int distance = 2) const {
        return distance < 2 ? lookup(targets1_, nullptr, word, 0, targetSeed, 1)
                            : lookup(targets1_, &targets2_, word, 0, targetSeed, 2);
    }

private:
    static constexpr uint32_t targetSeed = 0x9e3779b9u, skeletonSeed = 0x85ebca6bu;
    static uint32_t keySeed(wchar_t first) { return mixHash(2166136261u, uint32_t(first)); }
    static uint32_t exactHash(const std::wstring& text) {
        uint32_t hash = skeletonSeed;
        for (wchar_t c : text) hash = mixHash(hash, uint32_t(c));
        return hash;
    }
    // Distinct ids, unordered: every decision below is independent of visiting order.
    std::vector<uint32_t> lookup(const FlatPostings& postings, const FlatPostings* deep, const std::wstring& word,
                                 size_t from, uint32_t seed, int depth) const {
        std::vector<uint32_t> ids;
        if (word.size() > maxIndexedLength) { // Callers cap words at 16; keep the long path exact anyway.
            for (uint32_t id = 0; id < entries_.size(); ++id) ids.push_back(id);
            return ids;
        }
        std::vector<uint64_t> seen((entries_.size() + 63) / 64);
        auto add = [&](uint32_t id) {
            uint64_t bit = uint64_t(1) << (id & 63);
            if (!(seen[id >> 6] & bit)) { seen[id >> 6] |= bit; ids.push_back(id); }
        };
        uint32_t buffer[maxVariants];
        size_t count = variantHashes(word, from, seed, buffer, depth);
        for (size_t i = 0; i < count; ++i) {
            postings.each(buffer[i], add);
            if (deep) deep->each(buffer[i], add);
        }
        for (uint32_t id : overflow_) add(id);
        return ids;
    }
    std::vector<CandidateEntry> entries_;
    std::vector<uint32_t> keyMasks_, targetMasks_, overflow_;
    FlatPostings keys_, targets1_, targets2_, skeletons_;
};

// Shared, read-only after construction (C++11 guarantees thread-safe static init).
// Corrector's constructor builds it on the startup thread, never in the keyboard hook.
inline const CandidateIndex& defaultCandidateIndex() {
    static const CandidateIndex index = [] {
        std::vector<CandidateEntry> entries;
        for (const auto& candidate : vgdata::novelCandidates)
            entries.push_back({candidate.keys, candidate.target, accentSkeleton(candidate.target), candidate.frequency});
        return CandidateIndex(std::move(entries));
    }();
    return index;
}

// ---- Decisions. Callers apply the protection, case and syllable filters first. ----

// One high-confidence target for an invalid token, or `word` when unsure.
inline std::wstring inferNovelTarget(const CandidateIndex& index, const std::wstring& word) {
    const auto& entries = index.entries();
    if (!asciiWord(word)) {
        std::wstring target; bool ambiguous = false;
        for (uint32_t id : index.sameSkeleton(accentSkeleton(word))) {
            const auto& candidate = entries[id];
            if (candidate.target == word || telexDistance(word, candidate.target, 1) != 1) continue;
            if (target.empty()) target = candidate.target;
            else if (target != candidate.target) ambiguous = true;
        }
        return target.empty() || ambiguous ? word : target;
    }
    if (!strongTelexSequence(word)) return word;
    const uint32_t mask = letterMask(word);
    int bestDistance = 3; std::wstring target; bool ambiguous = false;
    for (uint32_t id : index.nearKeys(word)) {
        const auto& candidate = entries[id];
        if (candidate.frequency < 80 || candidate.keys.empty() || candidate.keys[0] != word[0] ||
            candidate.keys.size() > word.size() + 2 || word.size() > candidate.keys.size() + 2 ||
            !maskWithin(mask, index.keyMask(id), 2)) continue;
        int distance = telexDistance(word, candidate.keys);
        if (distance > 2 || !strongTelexEvidence(word, candidate.keys, distance)) continue;
        if (distance < bestDistance) {
            bestDistance = distance; target = candidate.target; ambiguous = false;
        } else if (distance == bestDistance && target != candidate.target) ambiguous = true;
    }
    return target.empty() || ambiguous ? word : target;
}

// Ranked review suggestions, best first, at most `limit` distinct targets.
// Never applied automatically; the user decides.
inline std::vector<std::wstring> rankedSuggestions(const CandidateIndex& index, const std::wstring& word,
                                                   const DismissedReviews& dismissed, size_t limit) {
    const auto& entries = index.entries();
    std::vector<std::tuple<int, int, uint32_t>> ranked; // Ties fall back to the target text below.
    const uint32_t mask = letterMask(word);
    if (asciiWord(word)) {
        // Marks left out: `khong` for `không`.
        for (uint32_t id : index.sameSkeleton(word))
            if (!dismissed.count({word, entries[id].target})) ranked.emplace_back(0, -entries[id].frequency, id);
        if (ranked.empty() && asciiLowerWord(word)) {
            for (uint32_t id : index.nearKeys(word)) {
                const auto& candidate = entries[id];
                if (candidate.keys.empty() || candidate.keys[0] != word[0] ||
                    candidate.keys.size() > word.size() + 2 || word.size() > candidate.keys.size() + 2 ||
                    !maskWithin(mask, index.keyMask(id), 2)) continue;
                int distance = telexDistance(word, candidate.keys);
                if (reviewTelexEvidence(word, candidate.keys, distance) && !dismissed.count({word, candidate.target}))
                    ranked.emplace_back(distance, -candidate.frequency, id);
            }
        }
    } else {
        const auto skeleton = accentSkeleton(word);
        std::vector<uint32_t> scanned; // Stage one ids, sorted, so stage two never re-checks them.
        auto scan = [&](int reach) {
            for (uint32_t id : index.nearTargets(word, reach)) {
                if (reach == 2 && std::binary_search(scanned.begin(), scanned.end(), id)) continue;
                if (reach == 1) scanned.push_back(id);
                const auto& candidate = entries[id];
                if (candidate.target.size() > word.size() + 2 || word.size() > candidate.target.size() + 2 ||
                    !maskWithin(mask, index.targetMask(id), 2)) continue;
                int distance = telexDistance(word, candidate.target);
                if (distance > 0 && distance <= 2 && !dismissed.count({word, candidate.target}))
                    ranked.emplace_back(distance, skeleton == candidate.skeleton ? 0 : 1, id);
            }
        };
        // Every distance-one match shares a shallow variant. When those alone fill
        // `limit` distinct targets, no distance-two match can enter the result.
        scan(1);
        std::sort(scanned.begin(), scanned.end());
        std::vector<std::wstring> close;
        for (const auto& item : ranked)
            if (std::get<0>(item) == 1 && std::find(close.begin(), close.end(), entries[std::get<2>(item)].target) == close.end())
                close.push_back(entries[std::get<2>(item)].target);
        if (close.size() < limit) scan(2);
    }
    std::sort(ranked.begin(), ranked.end(), [&](const auto& a, const auto& b) {
        if (std::get<0>(a) != std::get<0>(b)) return std::get<0>(a) < std::get<0>(b);
        if (std::get<1>(a) != std::get<1>(b)) return std::get<1>(a) < std::get<1>(b);
        return entries[std::get<2>(a)].target < entries[std::get<2>(b)].target;
    });
    std::vector<std::wstring> result;
    for (const auto& item : ranked) {
        if (result.size() >= limit) break;
        const auto& target = entries[std::get<2>(item)].target;
        if (std::find(result.begin(), result.end(), target) == result.end()) result.push_back(target);
    }
    return result;
}
}
