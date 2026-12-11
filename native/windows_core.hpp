// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <windows.h>
#ifdef WIN32
#undef WIN32
#endif
#define TCHAR UnikeyLegacyTchar
#include "ukengine.h"
#undef TCHAR
#include "generated_data.hpp"
#include "text_metrics.hpp"
#include "candidate_index.hpp"
#include <algorithm>
#include <array>
#include <cwctype>
#include <iterator>
#include <map>
#include <set>
#include <stdexcept>
#include <string>
#include <string_view>
#include <tuple>
#include <vector>

namespace viet_keyboard {
inline std::wstring utf8(const char* data, int length) {
    int size = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, data, length, nullptr, 0);
    if (length && !size) throw std::runtime_error("Invalid UTF-8 from engine");
    std::wstring result(size, L'\0');
    if (size) MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, data, length, result.data(), size);
    return result;
}
inline bool uppercase(const std::wstring& raw) {
    bool letter = false;
    for (wchar_t c : raw) {
        if (c >= L'a' && c <= L'z') return false;
        letter |= c >= L'A' && c <= L'Z';
    }
    return letter;
}
// Uppercase tokens with digits or symbols (VN30, AT&T) are codes, not Telex/VNI.
inline bool uppercaseCode(const std::wstring& raw) {
    if (!uppercase(raw)) return false;
    for (wchar_t c : raw) if (c < 128 && !(c >= L'A' && c <= L'Z')) return true;
    return false;
}
// Vietnamese syllable structure: onset + rhyme + tone, no word list. Same rules as
// viet_keyboard/syllable.py over data/phonotactics.json. A well-formed syllable may be a
// different word from its neighbour (cô/có, cửa/của), so inference must not touch it.
struct SyllableRules {
    enum Tone { Level = 0, Acute = 2, Dot = 5 };
    std::set<std::wstring> onsets{std::begin(vgdata::syllableOnsets), std::end(vgdata::syllableOnsets)};
    std::set<std::wstring> rhymes{std::begin(vgdata::syllableRhymes), std::end(vgdata::syllableRhymes)};
    std::set<std::wstring> quRhymes{rhymes};
    std::map<wchar_t, std::pair<wchar_t, int>> toned;
    std::set<wchar_t> vowels;
    SyllableRules() {
        quRhymes.insert(std::begin(vgdata::syllableQuRhymes), std::end(vgdata::syllableQuRhymes));
        for (const auto& row : vgdata::syllableToneRows) {
            vowels.insert(row[0]);
            for (size_t tone = 0; tone < row.size(); ++tone) toned[row[tone]] = {row[0], int(tone)};
        }
    }
    // Accept both hòa/hoà and thúy/thuý, reject cuả, ngừơi, chíêu.
    bool toneAllowed(const std::wstring& rhyme, size_t position) const {
        static const std::wstring modified = L"ăâêôơư"; // ă â ê ô ơ ư
        std::wstring nucleus;
        for (wchar_t c : rhyme) { if (!vowels.count(c)) break; nucleus.push_back(c); }
        if (position >= nucleus.size()) return false;
        if (nucleus.size() == 1) return true;
        if (nucleus.find(L'ơ') != std::wstring::npos && nucleus.find(L'ư') != std::wstring::npos)
            return nucleus[position] == L'ơ';
        if (nucleus.find_first_of(modified) != std::wstring::npos)
            return modified.find(nucleus[position]) != std::wstring::npos;
        // Closed rhyme: the last vowel carries the tone.
        if (nucleus.size() < rhyme.size()) return position == nucleus.size() - 1 || (nucleus == L"oo" && position == 0);
        if (nucleus.size() == 3) return position == 1;
        return nucleus == L"oa" || nucleus == L"oe" || nucleus == L"uy" || position == 0;
    }
    bool partsValid(const std::wstring& onset, std::wstring rhyme, int tone, int position) const {
        if (tone != Level && position < 0) return false; // The tone sits on a letter the onset absorbed.
        const wchar_t first = rhyme.empty() ? L'\0' : rhyme[0];
        const bool front = first == L'e' || first == L'ê' || first == L'i' || first == L'y';
        if (onset == L"gi") {
            // `gi` absorbs the `i` of `iê`: giếng = gi + ếng.
            if (!vowels.count(first) || first == L'i') return false;
            if (!rhymes.count(rhyme)) {
                rhyme.insert(rhyme.begin(), L'i'); ++position;
                if (!rhymes.count(rhyme)) return false;
            }
        } else if (onset == L"qu") {
            if (!first || first == L'o' || first == L'u' || first == L'ư' || !quRhymes.count(rhyme)) return false;
        } else if (onset == L"g" && first == L'i') {
            // `gì`, `gin`: this `i` is the vowel, since no other vowel follows it.
            if (!rhymes.count(rhyme) || (rhyme.size() > 1 && vowels.count(rhyme[1]))) return false;
        } else {
            if (!rhymes.count(rhyme)) return false;
            if ((onset == L"k" || onset == L"gh" || onset == L"ngh") && !front) return false;
            if ((onset == L"gh" || onset == L"ngh") && first == L'y') return false;
            if ((onset == L"c" || onset == L"ng" || onset == L"g") && front) return false;
            if (onset == L"c" && (rhyme.compare(0, 2, L"oa") == 0 || rhyme.compare(0, 2, L"oă") == 0 ||
                                  rhyme.compare(0, 2, L"oe") == 0)) return false; // Spelled with `qu`.
        }
        const wchar_t last = rhyme.empty() ? L'\0' : rhyme.back();
        const bool stopCoda = last == L'c' || last == L'p' || last == L't' ||
                              (rhyme.size() >= 2 && rhyme.compare(rhyme.size() - 2, 2, L"ch") == 0);
        if (stopCoda && tone != Acute && tone != Dot) return false;
        return tone == Level || toneAllowed(rhyme, size_t(position));
    }
    bool valid(const std::wstring& input) const {
        auto word = normalize(input);
        if (word.empty() || word.size() > 8) return false;
        std::wstring plain; int tone = Level, toneIndex = -1;
        for (size_t i = 0; i < word.size(); ++i) {
            const wchar_t c = word[i];
            auto entry = toned.find(c);
            if (entry != toned.end()) {
                if (entry->second.second != Level) {
                    if (tone != Level) return false;
                    tone = entry->second.second; toneIndex = int(i);
                }
                plain.push_back(entry->second.first);
            } else if (c == L'đ' || (c >= L'b' && c <= L'x' && wcschr(L"bcdghklmnpqrstvx", c))) {
                plain.push_back(c);
            } else return false;
        }
        for (int size : {3, 2, 1, 0}) { // Longest onset first; `gi`/`g` may both apply.
            if (plain.size() < size_t(size) || !onsets.count(plain.substr(0, size_t(size)))) continue;
            if (partsValid(plain.substr(0, size_t(size)), plain.substr(size_t(size)), tone, toneIndex >= 0 ? toneIndex - size : -1))
                return true;
        }
        return false;
    }
};
inline const SyllableRules& syllableRules() { static const SyllableRules rules; return rules; }
inline bool vietnameseSyllable(const std::wstring& word) { return syllableRules().valid(word); }

struct Engine {
    UkSharedMem control{};
    UkEngine engine;
    bool shift = false, caps = false;
    Engine() {
        SetupUnikeyEngine();
        control.input.init();
        control.macStore.init();
        control.vietKey = true;
        control.charsetId = CONV_CHARSET_XUTF8;
        control.options.freeMarking = 1;
        engine.setCtrlInfo(&control);
        engine.setCheckKbCaseFunc([this](int* s, int* c) { *s = shift; *c = caps; });
        configure(0);
    }
    // `engine` keeps pointers into this object (control block, case callback capturing `this`),
    // and Composition::Resume snapshots rely on them: never copy or move an Engine.
    Engine(const Engine&) = delete;
    Engine& operator=(const Engine&) = delete;
    void configure(int method, bool spelling = true, bool restore = true) {
        control.input.setIM(method ? UkVni : UkTelex);
        control.options.spellCheckEnabled = spelling;
        control.options.autoNonVnRestore = restore;
        engine.reset();
    }
    void reset() { engine.reset(); }
    std::wstring feed(unsigned int key, const std::wstring& old) {
        unsigned char out[1024];
        int size = sizeof(out), backs = 0;
        UkOutputType type{};
        int handled = key == 8 ? engine.processBackspace(backs, out, size, type)
                               : engine.process(key, backs, out, size, type);
        if (!handled) return key == 8 ? old.substr(0, old.empty() ? 0 : old.size() - 1)
                                     : old + wchar_t(key);
        if (backs < 0 || size < 0 || size > 1024 || size_t(backs) > old.size())
            throw std::runtime_error("Composition mismatch");
        return old.substr(0, old.size() - backs) + utf8(reinterpret_cast<char*>(out), size);
    }
    std::wstring compose(const std::wstring& keys) {
        reset();
        std::wstring output;
        for (wchar_t key : keys) output = feed(key, output);
        return output;
    }
};

struct Corrector {
    std::map<std::wstring, std::wstring> rules{std::begin(vgdata::rules), std::end(vgdata::rules)};
    std::set<std::wstring> words{std::begin(vgdata::words), std::end(vgdata::words)};
    std::set<std::wstring> english{std::begin(vgdata::english), std::end(vgdata::english)};
    std::set<std::wstring> uppercaseCodes{std::begin(vgdata::uppercaseCodes), std::end(vgdata::uppercaseCodes)};
    std::set<std::wstring> exceptions;
    std::set<std::wstring> personalProtected, personalWords;
    std::set<std::pair<std::wstring, std::wstring>> dismissedReviews;
    std::map<std::wstring, std::wstring> personalRules;
    std::map<std::wstring, std::vector<vgdata::ContextRule>> contextRules;
    bool novelInference = true;
    Corrector() {
        for (const auto& entry : vgdata::contextRules) contextRules[entry.first].push_back(entry.second);
        // Build the shared candidate index (skeletons, deletes) before any hook is installed.
        (void)defaultCandidateIndex();
        // Build the syllable tables now (~0.1 ms) rather than on the first word boundary,
        // which runs inside the low-level keyboard hook.
        (void)syllableRules();
    }
    // `canonical` is already NFC and lowercase: callers on the typing path normalize once.
    bool excludedCanonical(const std::wstring& canonical) const {
        return exceptions.count(canonical) || personalProtected.count(canonical);
    }
    bool protectedCanonical(const std::wstring& canonical) const {
        return excludedCanonical(canonical) || personalWords.count(canonical);
    }
    bool excludedWord(const std::wstring& word) const { return excludedCanonical(lower(normalize(word))); }
    bool protectedWord(const std::wstring& word) const { return protectedCanonical(lower(normalize(word))); }
    std::wstring inferNovel(const std::wstring& word) const {
        if (!novelInference || !lowerLetters(word) || word.size() < 2 || word.size() > 16) return word;
        // A well-formed syllable may be a different word; only an invalid token is a typo.
        if (vietnameseSyllable(word)) return word;
        if (asciiWord(word) && !asciiLowerWord(word)) return word; // Too short to be evidence.
        return inferNovelTarget(defaultCandidateIndex(), word);
    }
    // Cheap filters only: whether `suggestions` could return anything for this token.
    bool reviewEligible(const std::wstring& input) const {
        auto word = lower(normalize(input));
        if (!novelInference || !lowerLetters(word) || word.size() > 16 || words.count(word) || english.count(word) ||
            protectedWord(word) || rules.count(word) || personalRules.count(word)) return false;
        // A well-formed word is not a suspect; two letters are chat shorthand (đc, đt).
        return asciiWord(word) || (word.size() >= 3 && !vietnameseSyllable(word));
    }
    // Ranked suggestions for review or a future candidate bar; never applied automatically.
    std::vector<std::wstring> suggestions(const std::wstring& input, size_t limit = 3) const {
        if (!reviewEligible(input)) return {};
        return rankedSuggestions(defaultCandidateIndex(), lower(normalize(input)), dismissedReviews, limit);
    }
    std::wstring reviewSuggestion(const std::wstring& input) const {
        auto best = suggestions(input, 1);
        return best.empty() ? std::wstring{} : best.front();
    }
    std::wstring correct(const std::wstring& input, const std::vector<std::wstring>& left = {}) const {
        auto word = normalize(input);
        // lowerLetters() guarantees `word` is already lowercase NFC.
        if (!lowerLetters(word) || words.count(word) || english.count(word) || protectedCanonical(word)) return input;
        auto personal = personalRules.find(word);
        if (personal != personalRules.end()) return personal->second;
        auto item = rules.find(word);
        if (item != rules.end()) return item->second;
        auto contextual = contextRules.find(word);
        if (contextual == contextRules.end()) return inferNovel(word);
        std::wstring target;
        for (const auto& rule : contextual->second) {
            if (excludedWord(rule.target) || left.size() < rule.length) continue;
            bool matched = true;
            for (size_t i = 0; i < rule.length; ++i)
                if (left[left.size() - rule.length + i] != rule.left[i]) { matched = false; break; }
            if (!matched) continue;
            if (!target.empty() && target != rule.target) return input;
            target = rule.target;
        }
        return target.empty() ? input : target;
    }
    bool namedRaw(const std::wstring& raw) const {
        return english.count(lower(raw)) || protectedWord(raw);
    }
    bool rawProtected(const std::wstring& raw) const {
        return uppercase(raw) || namedRaw(raw);
    }
};

// A token containing one of these (e-mail, path, identifier, markup) is typed literally.
constexpr wchar_t LiteralSymbols[] = L"@/\\_=<>`";
inline bool literalSymbol(wchar_t c) { return c && std::wstring_view(LiteralSymbols).find(c) != std::wstring_view::npos; }
constexpr size_t LiteralRawLength = 64;

// Current word, at most three self-typed known words, and one undo, only in RAM.
struct Composition {
    Engine engine;
    Corrector corrector;
    std::wstring raw, word, undoBefore, undoAfter, reviewSource, reviewSuggestion, reviewContext;
    std::vector<std::wstring> leftContext;
    // TSF preview leaves this off until caret/focus tracking is verified.
    bool contextual = true;
    bool automatic = true, literal = false;
    // The hook host sets this: boundary() then only marks an eligible token in
    // reviewSource and leaves reviewSuggestion empty, so the candidate search runs
    // after the hook callback returns instead of while the key is held.
    bool deferReview = false;
    // Engine state from just before the token turned literal/code. After a plain Backspace
    // `raw` holds composed text (â, đ), which cannot be replayed as keystrokes; deleting the
    // symbol/digit again restores this instead.
    struct Resume { bool valid = false; UkEngine engine; std::wstring word, raw; } resume;
    void clearUndo() { undoBefore.clear(); undoAfter.clear(); }
    void clearReview() { reviewSource.clear(); reviewSuggestion.clear(); reviewContext.clear(); }
    void reset() {
        engine.reset(); raw.clear(); word.clear(); literal = false; resume.valid = false;
        clearUndo(); clearReview(); leftContext.clear();
    }
    // Recompose `raw` from scratch. Only ASCII keystrokes are valid UniKey input; composed
    // text stays as typed and the engine starts fresh rather than misreading it as keys.
    std::wstring recompose() {
        if (asciiWord(raw)) return engine.compose(raw);
        engine.reset();
        return raw;
    }
    void advanceContext(const std::wstring& token, wchar_t delimiter) {
        if (!contextual || !automatic || delimiter != L' ') { leftContext.clear(); return; }
        if (token.empty()) return; // Repeated spaces do not invent a word.
        auto candidate = lower(normalize(token));
        auto initialCapital = candidate;
        if (!initialCapital.empty()) CharUpperBuffW(initialCapital.data(), 1);
        if ((token != candidate && normalize(token) != initialCapital) ||
            !corrector.words.count(candidate) || corrector.english.count(candidate) ||
            corrector.excludedWord(candidate)) { leftContext.clear(); return; }
        if (leftContext.size() == vgdata::maxLeftWords) leftContext.erase(leftContext.begin());
        leftContext.push_back(candidate);
    }
    // Shift-typed codes stay raw while typing too, since Enter/Tab skip boundary().
    bool rawCode() const { return !engine.caps && (uppercaseCode(raw) || corrector.uppercaseCodes.count(raw)); }
    std::wstring key(wchar_t c) {
        clearUndo(); clearReview();
        const bool wasCode = rawCode(), wasRaw = literal || wasCode;
        const auto previousWord = word, previousRaw = raw;
        if (raw.size() >= LiteralRawLength) literal = true;
        raw += c;
        if (literalSymbol(c)) literal = true;
        if (literal || rawCode()) {
            if (!wasRaw) resume = {true, engine.engine, previousWord, previousRaw};
            engine.reset(); word = raw;
        }
        else if (wasCode) { word = recompose(); resume.valid = false; }
        else word = engine.feed(c, word);
        return word;
    }
    std::wstring boundary(wchar_t delimiter) {
        clearReview();
        std::wstring finalized = word;
        if (!contextual || !automatic) leftContext.clear();
        // Neither `raw`, `literal` nor the corrector change below, so decide once.
        const bool correctable = automatic && !literal && !corrector.rawProtected(raw);
        const auto direct = correctable ? corrector.correct(word, leftContext) : word;
        // Correct verified Unicode typos before UniKey restores an invalid word
        // to raw strokes (e.g. tooii -> tôii -> tôi).
        bool keepComposed = direct != word || corrector.protectedWord(word);
        if (!raw.empty() && !literal && !rawCode() && !keepComposed) {
            finalized = engine.feed(L' ', word);
            if (!finalized.empty() && finalized.back() == L' ') finalized.pop_back();
        }
        if (literal || rawCode() || (corrector.namedRaw(raw) && !(engine.caps && uppercase(raw)))) finalized = raw;
        // correct() is pure for fixed context: reuse `direct` when the token did not change.
        auto corrected = !correctable ? finalized
                       : finalized == word ? direct : corrector.correct(finalized, leftContext);
        // Store the pre-autocorrect finalized token, not intermediate Telex output.
        if (corrected != finalized) {
            undoBefore = finalized + delimiter;
            undoAfter = corrected + delimiter;
        } else clearUndo();
        if (corrected == finalized && delimiter == L' ' && correctable) {
            auto suggestion = deferReview ? std::wstring{} : corrector.reviewSuggestion(finalized);
            if (deferReview ? corrector.reviewEligible(finalized) : !suggestion.empty()) {
                reviewSource = lower(normalize(finalized)); reviewSuggestion = suggestion;
                for (size_t i = 0; i < leftContext.size(); ++i) {
                    if (i) reviewContext += L' ';
                    reviewContext += leftContext[i];
                }
            }
        }
        advanceContext(corrected, delimiter);
        engine.reset(); raw.clear(); word.clear(); literal = false; resume.valid = false;
        return corrected + delimiter;
    }
    // Enter/Tab end a word like a space, but the key may submit or move focus:
    // no Backspace undo can follow, so nothing is kept for undo or learning.
    std::wstring finish() {
        auto token = boundary(L'\n');
        token.pop_back();
        reset();
        return token;
    }
    std::wstring backspace() {
        leftContext.clear(); // Edits invalidate evidence from earlier commits.
        clearUndo();
        const bool wasCode = rawCode(), wasLiteral = literal;
        if (literal || wasCode) { if (!word.empty()) word.pop_back(); engine.reset(); }
        else word = engine.feed(8, word);
        raw = word;
        // Deleting the symbol that made a token literal must not leave the next word uncomposed.
        if (wasLiteral) literal = raw.size() >= LiteralRawLength || raw.find_first_of(LiteralSymbols) != std::wstring::npos;
        // Rebuild engine state when deleting the digit/symbol turns a code back into a word.
        if ((wasCode || wasLiteral) && !literal && !rawCode()) {
            // A literal/code token shows its raw keys, so deleting back to the raw text it
            // started from returns exactly to where it left normal typing: continue from there.
            if (resume.valid && raw == resume.raw) {
                engine.engine = resume.engine; word = resume.word;
            } else word = recompose();
            resume.valid = false;
        }
        return word;
    }
    void rememberUndo() {
        leftContext.clear();
        if (!undoBefore.empty()) corrector.exceptions.insert(normalize(undoBefore.substr(0, undoBefore.size() - 1)));
    }
};

struct Delta { size_t backspaces; std::wstring append; };
inline Delta difference(const std::wstring& before, const std::wstring& after) {
    size_t prefix = 0;
    while (prefix < before.size() && prefix < after.size() && before[prefix] == after[prefix]) ++prefix;
    return {before.size() - prefix, after.substr(prefix)};
}
}
