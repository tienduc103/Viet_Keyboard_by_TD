// SPDX-License-Identifier: GPL-2.0-or-later
// Pure text helpers shared by the corrector and the candidate index.
// Moved verbatim from windows_core.hpp; no UniKey, hook or UI dependency.
#pragma once
#include <windows.h>
#include <algorithm>
#include <array>
#include <string>
#include <vector>

namespace viet_keyboard {
inline std::wstring normalize(const std::wstring& word) {
    if (word.empty()) return word;
    int size = NormalizeString(NormalizationC, word.data(), int(word.size()), nullptr, 0);
    if (size <= 0) return word;
    std::wstring result(size, L'\0');
    int written = NormalizeString(NormalizationC, word.data(), int(word.size()), result.data(), size);
    if (written <= 0) return word;
    result.resize(written);
    return result;
}
inline std::wstring lower(std::wstring text) {
    if (!text.empty()) CharLowerBuffW(text.data(), DWORD(text.size()));
    return text;
}
inline bool lowerLetters(const std::wstring& word) {
    if (word.empty() || word.size() > 32 || word != lower(word)) return false;
    std::vector<WORD> types(word.size());
    if (!GetStringTypeW(CT_CTYPE1, word.data(), int(word.size()), types.data())) return false;
    for (WORD type : types) if (!(type & C1_ALPHA)) return false;
    return true;
}
inline bool asciiLowerWord(const std::wstring& word) {
    if (word.size() < 4 || word.size() > 16) return false;
    for (wchar_t c : word) if (c < L'a' || c > L'z') return false;
    return true;
}
inline bool strongTelexSequence(const std::wstring& word) {
    for (const auto* sequence : {L"aa", L"aw", L"ee", L"oo", L"ow", L"uw", L"dd"})
        if (word.find(sequence) != std::wstring::npos) return true;
    return false;
}
// Bounded optimal-string-alignment distance (adjacent swaps cost one), same as
// viet_keyboard/correction.py edit_distance. Runs on the keyboard-hook thread for every
// candidate, so the three DP rows live on the stack instead of being reallocated per row.
inline int telexDistance(const std::wstring& a, const std::wstring& b, int limit = 2) {
    if (a.size() > b.size() + size_t(limit) || b.size() > a.size() + size_t(limit)) return limit + 1;
    constexpr size_t InlineWidth = 72;
    const size_t width = b.size() + 1;
    std::array<int, 3 * InlineWidth> inlineRows;
    std::vector<int> heapRows;
    int* rows = inlineRows.data();
    if (width > InlineWidth) { heapRows.resize(3 * width); rows = heapRows.data(); }
    int* twoBack = rows; int* previous = rows + width; int* current = rows + 2 * width;
    for (size_t j = 0; j < width; ++j) previous[j] = int(j);
    for (size_t i = 1; i <= a.size(); ++i) {
        current[0] = int(i);
        for (size_t j = 1; j < width; ++j) {
            const int cost = a[i - 1] == b[j - 1] ? 0 : 1;
            int value = std::min({previous[j] + 1, current[j - 1] + 1, previous[j - 1] + cost});
            if (i > 1 && j > 1 && a[i - 1] == b[j - 2] && a[i - 2] == b[j - 1])
                value = std::min(value, twoBack[j - 2] + 1);
            current[j] = value;
        }
        int* recycled = twoBack; twoBack = previous; previous = current; current = recycled;
    }
    return std::min(previous[width - 1], limit + 1);
}
inline bool strongTelexEvidence(const std::wstring& source, const std::wstring& keys, int distance) {
    if (!strongTelexSequence(source) || !strongTelexSequence(keys)) return false;
    std::array<int, 26> difference{};
    for (wchar_t c : source) ++difference[size_t(c - L'a')];
    for (wchar_t c : keys) --difference[size_t(c - L'a')];
    if (distance == 1) {
        // A replaced letter is how English collides with keys (tool/tooi, hook/hoom);
        // only an inserted, dropped or swapped letter is evidence of a slip.
        return source.size() != keys.size() ||
               std::all_of(difference.begin(), difference.end(), [](int count) { return count == 0; });
    }
    if (distance != 2 || source.size() != keys.size() + 1) return false;
    int extra = 0;
    for (int count : difference) { if (count < 0) return false; extra += count; }
    return extra == 1;
}
// Letters left once Telex modifiers are ignored: drop `w`, merge aa/ee/oo/dd.
inline std::array<int, 26> reducedLetters(const std::wstring& value) {
    std::wstring text;
    for (wchar_t c : value) if (c != L'w') text.push_back(c);
    for (wchar_t letter : {L'a', L'e', L'o', L'd'}) {
        std::wstring merged;
        for (size_t i = 0; i < text.size(); ++i) {
            merged.push_back(text[i]);
            if (text[i] == letter && i + 1 < text.size() && text[i + 1] == letter) ++i;
        }
        text = std::move(merged);
    }
    std::array<int, 26> counts{};
    for (wchar_t c : text) if (c >= L'a' && c <= L'z') ++counts[size_t(c - L'a')];
    return counts;
}
// Evidence for offering a suggestion, never for applying it automatically.
inline bool reviewTelexEvidence(const std::wstring& source, const std::wstring& keys, int distance) {
    if (distance < 1 || distance > 2) return false;
    auto a = reducedLetters(source), b = reducedLetters(keys);
    int delta = 0;
    for (size_t i = 0; i < a.size(); ++i) delta += a[i] > b[i] ? a[i] - b[i] : b[i] - a[i];
    return delta <= 1;
}
inline bool asciiWord(const std::wstring& word) {
    return std::all_of(word.begin(), word.end(), [](wchar_t c) { return c < 128; });
}
inline std::wstring accentSkeleton(const std::wstring& word) {
    if (word.empty()) return word;
    int size = NormalizeString(NormalizationD, word.data(), int(word.size()), nullptr, 0);
    if (size <= 0) return lower(word);
    std::wstring decomposed(size, L'\0');
    int written = NormalizeString(NormalizationD, word.data(), int(word.size()), decomposed.data(), size);
    if (written <= 0) return lower(word);
    decomposed.resize(written); std::wstring result;
    for (wchar_t c : decomposed) {
        if (c == L'\u0111' || c == L'\u0110') { result.push_back(L'd'); continue; }
        if (c >= L'\u0300' && c <= L'\u036f') continue;
        result.push_back(c);
    }
    return lower(result);
}
}
