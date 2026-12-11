// SPDX-License-Identifier: GPL-2.0-or-later
// --self-test, --benchmark-context and --benchmark-boundary: native regression checks without a desktop.
// Part of the VietKeyboard.exe translation unit: include only from windows_host.cpp,
// directly or through another native/host header. See native/host/README.md.
#pragma once
#include "personal_window.hpp"
#include "focus_permit.hpp"
#include "platform.hpp"

namespace {
// Counts every check; the first failure is printed and ends the run.
struct CheckCounter {
    int checks = 0;
    void operator()(bool ok, const char* label) {
        ++checks; if (!ok) { output(std::string("FAIL ") + label + "\n"); throw std::runtime_error(label); }
    }
};
// Host-only logic: manager window placement, input policy per editor kind, and the
// Notepad++ autocomplete focus exception on hidden owned windows.
void checkHostPolicy(CheckCounter& require) {
    RECT placementWork{100, 200, 1700, 1200};
    auto centered = centeredPlacement(placementWork, 790, 690);
    require(centered.x == 505 && centered.y == 355 && centered.width == 790 && centered.height == 690,
            "personal window centered in monitor work area");
    auto constrained = centeredPlacement(RECT{0, 0, 640, 480}, 790, 690);
    require(constrained.x == 0 && constrained.y == 0 && constrained.width == 640 && constrained.height == 480,
            "personal window constrained to small monitor work area");
    require(retainedListSelection(1, 3) == 1, "personal list keeps the next row after a middle removal");
    require(retainedListSelection(2, 2) == 1, "personal list moves to the previous row after a last removal");
    require(retainedListSelection(0, 0) == -1, "personal list permits an empty result after removal");
    InputMetadata editor;
    editor.known = editor.focused = editor.enabled = editor.sameProcess = true;
    editor.password = false;
    editor.valuePattern = editor.readOnlyKnown = true; editor.readOnly = false;
    editor.standardTextControl = true;
    require(editableInput(editor), "writable standard editor");
    InputMetadata scintilla;
    scintilla.known = scintilla.focused = scintilla.enabled = scintilla.sameProcess = true;
    scintilla.password = false;
    scintilla.paneControl = scintilla.notepadPlusProcess = scintilla.scintillaControl = true;
    scintilla.scintillaStateKnown = scintilla.scintillaSingleSelection = true;
    scintilla.scintillaStreamSelection = scintilla.scintillaInsertMode = true;
    scintilla.scintillaReadOnly = false;
    require(editableInput(scintilla), "Notepad++ writable Scintilla pane");
    require(!reverseInlineReplacement(scintilla), "Scintilla uses ordinary Unicode replacement");
    InputMetadata word;
    word.known = word.focused = word.enabled = word.sameProcess = true;
    word.password = false;
    word.wordProcess = word.wordFocusClass = word.wordDocument = true;
    word.textPattern = word.textReadOnlyKnown = true; word.textReadOnly = false;
    require(editableInput(word), "writable Word document");
    require(!reverseInlineReplacement(word), "Word uses ordinary Unicode replacement");
    for (auto field : {&InputMetadata::known, &InputMetadata::focused, &InputMetadata::enabled,
                       &InputMetadata::sameProcess, &InputMetadata::wordProcess,
                       &InputMetadata::wordFocusClass, &InputMetadata::wordDocument,
                       &InputMetadata::textPattern, &InputMetadata::textReadOnlyKnown}) {
        auto rejected = word; rejected.*field = false;
        require(!editableInput(rejected), "Word missing identity/safety/write evidence");
    }
    for (auto field : {&InputMetadata::password, &InputMetadata::textReadOnly}) {
        auto rejected = word; rejected.*field = true;
        require(!editableInput(rejected), "Word password/readonly rejected");
    }
    auto wordWrongControl = word; wordWrongControl.standardTextControl = true;
    require(editableInput(wordWrongControl), "Word document identity is not weakened by generic control metadata");
    for (auto field : {&InputMetadata::known, &InputMetadata::focused, &InputMetadata::enabled,
                       &InputMetadata::sameProcess, &InputMetadata::paneControl,
                       &InputMetadata::notepadPlusProcess, &InputMetadata::scintillaControl,
                       &InputMetadata::scintillaStateKnown, &InputMetadata::scintillaSingleSelection,
                       &InputMetadata::scintillaStreamSelection, &InputMetadata::scintillaInsertMode}) {
        auto rejected = scintilla; rejected.*field = false;
        require(!editableInput(rejected), "Scintilla missing identity/safety or unsupported editing mode");
    }
    for (auto field : {&InputMetadata::password, &InputMetadata::scintillaReadOnly}) {
        auto rejected = scintilla; rejected.*field = true;
        require(!editableInput(rejected), "Scintilla password/readonly rejected");
    }
    auto contradictoryScintilla = scintilla;
    contradictoryScintilla.valuePattern = contradictoryScintilla.readOnlyKnown = true;
    contradictoryScintilla.readOnly = false; contradictoryScintilla.scintillaReadOnly = true;
    require(!editableInput(contradictoryScintilla), "ValuePattern does not override Scintilla readonly");
    // Hidden owned windows check real Win32 popup-owner promotion and the
    // negative boundaries of the autocomplete focus-event exception.
    WNDCLASSW popupFixture{}; popupFixture.lpfnWndProc = DefWindowProcW;
    popupFixture.hInstance = GetModuleHandleW(nullptr); popupFixture.lpszClassName = L"ListBoxX";
    require(RegisterClassW(&popupFixture) != 0, "register hidden suggestion fixture");
    HWND frame = CreateWindowW(L"STATIC", L"", WS_OVERLAPPED, 0,0,10,10, nullptr,nullptr,popupFixture.hInstance,nullptr);
    HWND otherFrame = CreateWindowW(L"STATIC", L"", WS_OVERLAPPED, 0,0,10,10, nullptr,nullptr,popupFixture.hInstance,nullptr);
    HWND childEditor = CreateWindowW(L"STATIC", L"", WS_CHILD, 0,0,10,10, frame,nullptr,popupFixture.hInstance,nullptr);
    HWND popup = CreateWindowW(L"ListBoxX", L"", WS_POPUP, 0,0,10,10, childEditor,nullptr,popupFixture.hInstance,nullptr);
    HWND list = CreateWindowW(L"LISTBOX", L"", WS_CHILD, 0,0,10,10, popup,nullptr,popupFixture.hInstance,nullptr);
    HWND otherList = CreateWindowW(L"LISTBOX", L"", WS_CHILD, 0,0,10,10, frame,nullptr,popupFixture.hInstance,nullptr);
    require(frame && otherFrame && childEditor && popup && list && otherList, "hidden focus fixture windows");
    require(scintillaSuggestionWindow(list, childEditor, GetCurrentThreadId()), "known suggestion popup owned by editor frame");
    require(!scintillaSuggestionWindow(list, otherFrame, GetCurrentThreadId()), "suggestion from another frame rejected");
    require(!scintillaSuggestionWindow(otherList, childEditor, GetCurrentThreadId()), "ordinary listbox rejected");
    require(!scintillaSuggestionWindow(childEditor, childEditor, GetCurrentThreadId()), "editor focus event is not a suggestion");
    require(!scintillaSuggestionWindow(list, childEditor, GetCurrentThreadId() + 1), "other UI thread rejected");
    require(!scintillaSuggestionWindow(nullptr, childEditor, GetCurrentThreadId()), "missing event window rejected");
    require(!scintillaSuggestionWindow(list, nullptr, GetCurrentThreadId()), "missing editor rejected");
    DestroyWindow(popup); DestroyWindow(frame); DestroyWindow(otherFrame);
    UnregisterClassW(L"ListBoxX", popupFixture.hInstance);
    auto combo = editor; combo.standardTextControl = false; combo.comboBoxControl = true;
    combo.textEditPattern = true;
    require(editableInput(combo), "writable editable combobox");
    for (auto field : {&InputMetadata::known, &InputMetadata::focused, &InputMetadata::enabled,
                       &InputMetadata::sameProcess, &InputMetadata::comboBoxControl, &InputMetadata::textEditPattern,
                       &InputMetadata::valuePattern, &InputMetadata::readOnlyKnown}) {
        auto rejected = combo; rejected.*field = false;
        require(!editableInput(rejected), "combobox missing safety/write evidence");
    }
    for (auto field : {&InputMetadata::password, &InputMetadata::readOnly}) {
        auto rejected = combo; rejected.*field = true;
        require(!editableInput(rejected), "combobox password/readonly rejected");
    }
    auto textOnlyCombo = combo; textOnlyCombo.valuePattern = false;
    textOnlyCombo.textEditPattern = textOnlyCombo.textReadOnlyKnown = true;
    textOnlyCombo.textReadOnly = false;
    require(!editableInput(textOnlyCombo), "combobox TextEdit does not substitute Value write evidence");
    combo.chromeProcess = combo.chromiumFramework = combo.chromeOmniboxControl = true;
    require(!reverseInlineReplacement(combo), "HTML combobox does not use native omnibox selection strategy");
    auto textEdit = editor; textEdit.valuePattern = false; textEdit.textEditPattern = true;
    textEdit.textReadOnlyKnown = true; textEdit.textReadOnly = false;
    require(editableInput(textEdit), "standard TextEdit fallback");
    auto textEditUnknown = textEdit; textEditUnknown.textReadOnlyKnown = false;
    require(!editableInput(textEditUnknown), "TextEdit missing readonly evidence");
    auto textEditReadonly = textEdit; textEditReadonly.textReadOnly = true;
    require(!editableInput(textEditReadonly), "TextEdit readonly");
    auto missingPattern = editor; missingPattern.valuePattern = false;
    require(!editableInput(missingPattern), "standard editor missing write evidence");
    auto omnibox = editor;
    omnibox.chromeProcess = omnibox.chromiumFramework = omnibox.chromeOmniboxControl = true;
    require(reverseInlineReplacement(omnibox), "known writable Chrome omnibox");
    require(!reverseInlineReplacement(editor), "ordinary editor keeps Backspace strategy");
    for (auto field : {&InputMetadata::known, &InputMetadata::focused, &InputMetadata::enabled,
                       &InputMetadata::sameProcess, &InputMetadata::standardTextControl,
                       &InputMetadata::chromeProcess, &InputMetadata::chromiumFramework,
                       &InputMetadata::chromeOmniboxControl, &InputMetadata::readOnlyKnown}) {
        auto rejected = omnibox; rejected.*field = false;
        require(!reverseInlineReplacement(rejected), "omnibox incomplete identity/safety metadata");
    }
    for (auto field : {&InputMetadata::password, &InputMetadata::readOnly}) {
        auto rejected = omnibox; rejected.*field = true;
        require(!reverseInlineReplacement(rejected), "omnibox password/readonly rejected");
    }
    auto zalo = editor; zalo.standardTextControl = false;
    zalo.groupControl = zalo.zaloProcess = zalo.chromiumFramework = zalo.zaloRichInput = true;
    require(editableInput(zalo), "Zalo writable richInput group");
    auto share = zalo; share.valuePattern = false; share.readOnlyKnown = false; share.readOnly = true;
    share.valuePatternUnavailableKnown = share.legacyKnown = true;
    share.legacyRole = LegacyGroupingRole; share.legacyState = LegacyFocused | LegacyFocusable;
    require(editableInput(share), "Zalo share composer with known MSAA write state");
    for (auto field : {&InputMetadata::known, &InputMetadata::focused, &InputMetadata::enabled,
                       &InputMetadata::sameProcess, &InputMetadata::groupControl, &InputMetadata::zaloProcess,
                       &InputMetadata::chromiumFramework, &InputMetadata::zaloRichInput,
                       &InputMetadata::valuePatternUnavailableKnown, &InputMetadata::legacyKnown}) {
        auto rejected = share; rejected.*field = false;
        require(!editableInput(rejected), "share incomplete safety metadata");
    }
    auto sharePassword = share; sharePassword.password = true;
    require(!editableInput(sharePassword), "share UIA password");
    for (unsigned long state : {STATE_SYSTEM_READONLY, STATE_SYSTEM_PROTECTED, STATE_SYSTEM_UNAVAILABLE,
                                STATE_SYSTEM_INVISIBLE, STATE_SYSTEM_OFFSCREEN}) {
        auto rejected = share; rejected.legacyState |= state;
        require(!editableInput(rejected), "share readonly/password/unavailable/hidden");
    }
    for (unsigned long required : {LegacyFocused, LegacyFocusable}) {
        auto rejected = share; rejected.legacyState &= ~required;
        require(!editableInput(rejected), "share missing MSAA focus/focusable");
    }
    auto otherRole = share; otherRole.legacyRole = ROLE_SYSTEM_STATICTEXT;
    require(!editableInput(otherRole), "share unexpected MSAA role");
    auto contradictoryValue = share; contradictoryValue.valuePattern = true;
    require(!editableInput(contradictoryValue), "MSAA does not override unknown Value readonly");
    contradictoryValue.readOnlyKnown = true;
    require(!editableInput(contradictoryValue), "MSAA does not override Value readonly true");
    for (auto field : {&InputMetadata::known, &InputMetadata::focused, &InputMetadata::enabled,
                       &InputMetadata::sameProcess, &InputMetadata::readOnlyKnown}) {
        auto rejected = editor; rejected.*field = false;
        require(!editableInput(rejected), "standard editor incomplete safety metadata");
        rejected = zalo; rejected.*field = false;
        require(!editableInput(rejected), "Zalo incomplete safety metadata");
    }
    for (auto field : {&InputMetadata::password, &InputMetadata::readOnly}) {
        auto rejected = editor; rejected.*field = true;
        require(!editableInput(rejected), "standard password/readonly");
        rejected = zalo; rejected.*field = true;
        require(!editableInput(rejected), "Zalo password/readonly");
    }
    for (auto field : {&InputMetadata::groupControl, &InputMetadata::zaloProcess,
                       &InputMetadata::chromiumFramework, &InputMetadata::zaloRichInput,
                       &InputMetadata::valuePattern}) {
        auto rejected = zalo; rejected.*field = false; rejected.textEditPattern = true;
        require(!editableInput(rejected), "unidentified group/TextEdit alone rejected");
    }
}
// Engine, correction, composition, left context and personal store: the core shared
// with the TSF preview. Sections share one Corrector on purpose; keep their order.
void checkCoreTyping(CheckCounter& require) {
    Engine engine; engine.configure(0, false, false);
    for (const auto& entry : vgdata::fixtures) require(engine.compose(entry.first) == entry.second, "upstream Telex");
    engine.configure(1);
    require(engine.compose(L"to6i d9u7o7c5") == L"t\u00f4i \u0111\u01b0\u1ee3c", "VNI");
    Corrector corrector;
    require(focusEventConcernsForeground(true, 7, 7, false), "focus event in the foreground process counts");
    require(focusEventConcernsForeground(true, 9, 7, true), "focus event in an embedded child window counts");
    require(focusEventConcernsForeground(false, 9, 7, false), "focus event with no foreground window counts");
    require(!focusEventConcernsForeground(true, 9, 7, false), "focus event in a background app is ignored");
    for (const auto& word : vgdata::syllableValidCases) {
        require(vietnameseSyllable(word), "valid syllable fixture");
        require(corrector.rules.count(word) || corrector.correct(word) == word, "valid syllable is never rewritten");
        require(corrector.reviewSuggestion(word).empty() || asciiWord(word), "valid marked syllable is not a suspect");
    }
    for (const auto& word : vgdata::syllableInvalidCases) require(!vietnameseSyllable(word), "invalid syllable fixture");
    for (const auto& word : vgdata::words) require(vietnameseSyllable(word), "dictionary word is a syllable");
    for (const auto& entry : vgdata::rules) {
        require(vietnameseSyllable(entry.second), "rule target is a syllable");
        require(!vietnameseSyllable(entry.first) || entry.first == L"s\u01b0a", "rule source is not a word");
    }
    require(vietnameseSyllable(L"nam") && vietnameseSyllable(L"c\u00f4") && vietnameseSyllable(L"\u0111\u1eebng"), "real words stay valid");
    for (auto word : {L"tool", L"took", L"tools", L"hook", L"needs", L"nam", L"cam", L"cua", L"voi", L"thi", L"on", L"go", L"can"})
        require(corrector.correct(word) == word, "English or plain word near Telex keys is kept");
    for (auto word : {L"c\u00f4", L"b\u00e0i", L"c\u1eeda", L"tool", L"chat", L"pro", L"git", L"view", L"load", L"a", L"ok", L"pc", L"\u0111c"})
        require(corrector.reviewSuggestion(word).empty(), "noise stays out of the review queue");
    const std::pair<const wchar_t*, const wchar_t*> suspects[] = {
        {L"nguoif", L"ng\u01b0\u1eddi"}, {L"biet", L"bi\u1ebft"}, {L"khong", L"kh\u00f4ng"}, {L"nesu", L"n\u1ebfu"},
        {L"nafyu", L"n\u00e0y"}, {L"bnafn", L"b\u00e0n"}, {L"chwua", L"ch\u01b0a"}, {L"nhuwngh", L"nh\u01b0ng"},
        {L"\u0111\u0103gn", L"\u0111ang"}};
    for (const auto& suspect : suspects) require(corrector.reviewSuggestion(suspect.first) == suspect.second, "real suspect stays in the review queue");
    require(corrector.correct(L"cxhuwa") == L"ch\u01b0a" && corrector.correct(L"mowius") == L"m\u1edbi" &&
            corrector.correct(L"tieesngg") == L"ti\u1ebfng" && corrector.correct(L"vi\u1eb9c") == L"vi\u1ec7c", "real typos are still fixed");
    Composition literalState;
    literalState.key(L'@'); literalState.backspace();
    for (wchar_t key : std::wstring(L"tooi")) literalState.key(key);
    require(literalState.word == L"t\u00f4i", "next word composes after deleting a literal symbol");
    literalState.reset();
    for (wchar_t key : std::wstring(L"tooi@")) literalState.key(key);
    require(literalState.word == L"tooi@" && literalState.backspace() == L"t\u00f4i", "deleting a literal symbol restores the word");
    require(literalState.key(L's') == L"t\u1ed1i", "typing continues after a restored word");
    // After a plain Backspace `raw` holds composed text; leaving literal/code mode again must
    // resume the engine, never replay \u00e2/\u0111 as keys (wrong letters, then "Invalid UTF-8").
    // Invariant: a symbol or digit typed and deleted at once changes nothing. '<' = Backspace.
    auto play = [](const std::wstring& script) {
        Composition state; std::wstring shown;
        for (wchar_t key : script) {
            state.engine.shift = key >= L'A' && key <= L'Z';
            shown = key == L'<' ? state.backspace() : state.key(key);
        }
        state.engine.shift = false;
        return shown + L'|' + state.boundary(L' ');
    };
    require(play(L"aac<@<oo") == play(L"aac<oo") && play(L"aa1<") == play(L"aa"), "symbol after Backspace resumes typing");
    for (const auto* word : {L"aac", L"dduowcj", L"tieengs", L"TOOIS", L"VIEETJ", L"nguoif"}) {
        const std::wstring text(word);
        for (size_t cut = 1; cut <= text.size(); ++cut) {
            const auto base = text.substr(0, cut) + L"<" + text.substr(cut);
            const auto expected = play(base);
            for (size_t at = 1; at <= base.size(); ++at)
                for (wchar_t symbol : std::wstring(L"@/\\_=<>`1")) {
                    if (symbol == L'<') continue;
                    require(play(base.substr(0, at) + symbol + L"<" + base.substr(at)) == expected,
                            "typing and deleting a symbol changes nothing");
                }
        }
    }
    PersonalData polluted;
    polluted.replacements = {{L"c\u00f4", L"c\u00f3"}, {L"tool", L"t\u00f4i"}, {L"nam", L"n\u0103m"}, {L"m\u1eddi", L"m\u1edbi"},
                             {L"t\u00f4ii", L"t\u00f4i"}, {L"mowius", L"m\u1edbi"}};
    polluted.reviews = {{L"b\u00e0i", {L"b\u00e0n", L""}}, {L"chat", {L"c\u1ee7a", L""}}, {L"nguoif", {L"ng\u01b0\u1eddi", L"t\u00f4i"}}};
    polluted.dismissedReviews.insert({L"m\u1eddi", L"m\u1edbi"});
    polluted.protectedWords.insert(L"l\u1ea1");
    auto audit = auditPersonal(polluted);
    require(audit.demoted.size() == 4 && audit.droppedReviews == 2, "audit counts");
    require(polluted.replacements.size() == 2 && polluted.replacements.count(L"t\u00f4ii") && polluted.replacements.count(L"mowius"), "audit keeps real typos");
    require(polluted.reviews.at(L"c\u00f4").suggestion == L"c\u00f3" && polluted.reviews.at(L"nam").suggestion == L"n\u0103m" &&
            polluted.reviews.count(L"tool") && polluted.reviews.count(L"nguoif") && !polluted.reviews.count(L"b\u00e0i"), "audit moves valid-word pairs to review");
    require(!polluted.reviews.count(L"m\u1eddi"), "audit keeps a dismissed pair out of review");
    require(polluted.protectedWords.count(L"l\u1ea1") && polluted.dismissedReviews.size() == 1, "audit keeps user decisions");
    require(decodePersonal(encodePersonal(polluted)) == polluted, "audit result is a valid store");
    PersonalData mergedInto, mergedFrom;
    mergedInto.replacements = {{L"t\u1ed1i", L"t\u00f4i"}, {L"keep", L"gi\u1eef"}};
    mergedInto.reviews = {{L"x\u1ea5u", {L"x\u1ea5", L""}}};
    mergedFrom.protectedWords = {L"t\u1ed1i"};
    mergedFrom.replacements = {{L"keep", L"other"}, {L"bizt", L"bi\u1ebft"}};
    mergedFrom.reviews = {{L"bizt", {L"other", L""}}, {L"nguoif", {L"ng\u01b0\u1eddi", L""}}};
    mergedFrom.dismissedReviews = {{L"x\u1ea5u", L"x\u1ea5"}};
    mergePersonal(mergedInto, mergedFrom);
    require(mergedInto.protectedWords.count(L"t\u1ed1i") && !mergedInto.replacements.count(L"t\u1ed1i"), "merge lets protect beat a pair");
    require(mergedInto.replacements.at(L"keep") == L"gi\u1eef" && mergedInto.replacements.at(L"bizt") == L"bi\u1ebft", "merge keeps own pair and adds new");
    require(!mergedInto.reviews.count(L"x\u1ea5u") && !mergedInto.reviews.count(L"bizt") && mergedInto.reviews.count(L"nguoif"), "merge respects dismissals and pairs");
    require(decodePersonal(encodePersonal(mergedInto)) == mergedInto, "merge result is a valid store");
    for (const auto& entry : vgdata::rules) {
        require(corrector.correct(entry.first) == entry.second, "rule");
        require(corrector.correct(entry.second) == entry.second, "idempotent");
    }
    for (const auto& word : vgdata::words) require(corrector.correct(word) == word, "valid word");
    for (auto word : {L"FPT", L"HPG", L"VN30", L"Lan", L"hello", L"foo@bar.com", L"b\u1ea1"}) require(corrector.correct(word) == word, "protected/uncertain");
    require(corrector.correct(L"neesuu") == L"n\u1ebfu", "new Telex typo inference distance two");
    require(corrector.correct(L"looixi") == L"l\u1ed7i", "new Telex typo inference deletion");
    require(corrector.correct(L"suwa") == L"s\u1eeda", "new Telex typo inference missing tone");
    for (auto word : {L"need", L"news", L"nguoif", L"lan", L"book"})
        require(corrector.correct(word) == word, "novel inference conservative protection");
    corrector.novelInference = false;
    require(corrector.correct(L"suwa") == L"suwa", "novel inference follows learning toggle");
    require(corrector.correct(L"\u0111\u01b0o\u031bc") == L"\u0111\u01b0\u1ee3c", "NFC");
    require(difference(L"t\u00f4ii", L"t\u00f4i").backspaces == 1, "Unicode delta");
    Composition c;
    for (wchar_t key : std::wstring(L"tooi")) c.key(key);
    require(c.word == L"t\u00f4i", "composition");
    require(c.backspace() == L"t\u00f4", "Backspace");
    require(c.key(L'n') == L"t\u00f4n", "typing after Backspace");
    c.reset(); for (wchar_t key : std::wstring(L"Aa")) c.key(key);
    require(c.word == L"\u00c2", "initial capital");
    c.reset(); for (wchar_t key : std::wstring(L"DDI")) c.key(key);
    require(c.word == L"\u0110I", "Shift uppercase Telex composition");
    require(c.backspace() == L"\u0110", "Shift uppercase Backspace");
    require(c.key(L'A') == L"\u0110A", "Shift uppercase typing after Backspace");
    require(c.key(L'S') == L"\u0110\u00c1", "Shift uppercase tone after Backspace");
    c.reset(); for (wchar_t key : std::wstring(L"VN3")) c.key(key);
    require(c.word == L"VN3", "uppercase code stays raw");
    require(c.backspace() == L"VN", "uppercase code Backspace");
    c.reset(); for (wchar_t key : std::wstring(L"GAS")) c.key(key);
    require(c.word == L"GAS", "listed uppercase code stays raw before boundary");
    require(c.backspace() == L"GA", "listed uppercase code Backspace");
    require(c.key(L'F') == L"GÀ", "tone after listed uppercase code Backspace");
    c.reset(); c.engine.caps = true;
    for (wchar_t key : std::wstring(L"TOOI")) c.key(key);
    require(c.word == L"T\u00d4I", "Caps Lock Telex composition");
    require(c.boundary(L' ') == L"T\u00d4I ", "Caps Lock Telex boundary");
    c.engine.configure(1);
    for (wchar_t key : std::wstring(L"TO6I")) c.key(key);
    require(c.boundary(L' ') == L"T\u00d4I ", "Caps Lock VNI boundary");
    c.engine.configure(0);
    c.engine.caps = false;
    auto finished = [&c](const std::wstring& keys) {
        c.reset(); for (wchar_t key : keys) c.key(key);
        return c.finish();
    };
    require(finished(L"BOOK") == L"BOOK", "Enter restores uppercase non-Vietnamese");
    require(finished(L"book") == L"book", "Enter restores lowercase non-Vietnamese");
    require(finished(L"TEST") == L"TEST", "Enter keeps protected English");
    require(finished(L"GAS") == L"GAS", "Enter keeps listed uppercase code");
    require(finished(L"DDI") == L"ĐI", "Enter keeps uppercase Vietnamese");
    require(finished(L"tooii") == L"tôi", "Enter applies verified correction");
    require(c.raw.empty() && c.word.empty() && c.undoAfter.empty(), "Enter leaves no state or undo");
    auto type = [](Composition& state, const std::wstring& keys) {
        std::wstring output;
        for (wchar_t key : keys) {
            if (key == L' ' || wcschr(L".,!?;:()[]{}\"'", key)) output += state.boundary(key);
            else state.key(key);
        }
        if (!state.raw.empty()) { auto token = state.boundary(L' '); token.pop_back(); output += token; }
        return output;
    };
    for (const auto& fixture : vgdata::contextFixtures) {
        Composition state; state.engine.configure(fixture.method);
        require(type(state, fixture.keys) == fixture.expected, "shared context typing corpus");
    }
    for (const auto& entry : vgdata::contextRules) {
        std::vector<std::wstring> left(entry.second.left.begin(), entry.second.left.begin() + entry.second.length);
        require(corrector.correct(entry.first, left) == entry.second.target, "context rule with prefix");
        require(corrector.correct(entry.first) == entry.first, "context rule without evidence");
    }
    const std::vector<std::wstring> subject{L"t\u00f4i"};
    for (const auto& word : vgdata::words) require(corrector.correct(word, subject) == word, "valid word in context");
    for (auto word : {L"Khoogn", L"KHOOGN", L"khoogn1", L"khoogn_id", L"foo@khoogn.com"})
        require(corrector.correct(word, subject) == word, "context protected token");
    corrector.contextRules[L"khoogn"].push_back({L"bi\u1ebft", {L"t\u00f4i"}, 1});
    require(corrector.correct(L"khoogn", subject) == L"khoogn", "conflicting context preserves token");
    Composition state;
    type(state, L"tooi ");
    require(state.leftContext == subject, "self-typed context");
    for (wchar_t key : std::wstring(L"khoogn")) state.key(key);
    require(state.boundary(L' ') == L"kh\u00f4ng ", "context at boundary");
    require(state.undoBefore == L"kh\u00f4gn ", "context undo stores composed original");
    state.rememberUndo(); state.reset();
    require(type(state, L"tooi khoogn ") == L"t\u00f4i kh\u00f4gn ", "undo exception in context");
    state.corrector.exceptions.clear(); state.reset();
    type(state, L"tooi "); state.reset();
    require(type(state, L"khoogn ") == L"khoogn ", "reset removes context");
    state.reset(); type(state, L"tooi ");
    for (wchar_t key : std::wstring(L"khoogx")) state.key(key);
    state.backspace(); state.key(L'n');
    require(state.boundary(L' ') == L"khoogn ", "backspace invalidates context");
    state.reset(); state.automatic = false;
    require(type(state, L"tooi khoogn ") == L"t\u00f4i khoogn ", "autocorrect disabled in context");
    state.reset(); state.automatic = true; state.contextual = false;
    require(type(state, L"tooi khoogn ") == L"t\u00f4i khoogn ", "TSF preview context opt-out");
    state.reset(); state.contextual = true;
    type(state, L"hoom nay tooi ddang muoons ");
    require(state.leftContext.size() == vgdata::maxLeftWords && state.leftContext.front() == L"t\u00f4i", "bounded context");
    PersonalData preferences; preferences.protectedWords.insert(L"t\u00f4ii"); preferences.replacements[L"bizt"] = L"bi\u1ebft";
    preferences.reviews[L"nguoif"] = {L"ng\u01b0\u1eddi", L"t\u00f4i"};
    preferences.dismissedReviews.insert({L"chaof", L"c\u1ea7n"});
    require(decodePersonal(encodePersonal(preferences)) == preferences, "personal UTF8 roundtrip");
    PersonalData manyReviews;
    for (int index = 0; index < 300; ++index) {
        std::wstring source{L'z', wchar_t(L'a' + index / 26), wchar_t(L'a' + index % 26)};
        manyReviews.reviews[source] = {L"t\u00f4i", L""};
    }
    require(decodePersonal(encodePersonal(manyReviews)).reviews.size() == 300, "review queue has no row count limit");
    for (auto raw : {"", "VietKeyboard-Personal\t2\nlearning\t1\n", "VietKeyboard-Personal\t1\nlearning\t2\n",
                     "VietKeyboard-Personal\t1\nlearning\t1\nprotect\tfoo@bar\n",
                     "VietKeyboard-Personal\t1\nlearning\t1\nprotect\tfoo\nprotect\tfoo\n",
                     "VietKeyboard-Personal\t1\nlearning\t1\nreplace\tfoo\tfoo\n"}) {
        bool rejected = false; try { decodePersonal(raw); } catch (...) { rejected = true; }
        require(rejected, "invalid personal data rejected");
    }
    {   // Stores written before the rename to Viet Keyboard by TD.
        auto legacyPlain = encodePersonal(preferences);
        legacyPlain.replace(0, std::strlen("VietKeyboard-Personal"), "VietGPT-Personal");
        require(decodePersonal(legacyPlain) == preferences, "pre-rename personal header accepted");
        auto sealed = sealPersonal(legacyPlain);
        require(sealed.compare(0, PersonalSealMagicSize, PersonalSealMagic) == 0, "seal writes current magic");
        auto legacySealed = std::string(PersonalLegacySealMagic) + sealed.substr(PersonalSealMagicSize);
        require(personalSealed(legacySealed) && unsealPersonal(legacySealed) == legacyPlain, "pre-rename seal magic accepted");
    }
    Corrector custom; custom.personalRules[L"bizt"] = L"bi\u1ebft";
    require(custom.correct(L"bizt") == L"bi\u1ebft", "explicit personal correction");
    require(custom.reviewSuggestion(L"nguoif") == L"ng\u01b0\u1eddi", "manual review suggestion");
    custom.dismissedReviews.insert({L"nguoif", L"ng\u01b0\u1eddi"});
    require(custom.reviewSuggestion(L"nguoif").empty(), "dismissed review pair stays suppressed");
    custom.dismissedReviews.clear();
    {   // Top-k API over the shared candidate index (docs/CANDIDATE_ENGINE.md).
        auto ranked = custom.suggestions(L"khong");
        require(!ranked.empty() && ranked.front() == L"không" && ranked.size() <= 3, "top-k suggestions rank the accentless word first");
        require(custom.suggestions(L"khong", 1).size() == 1 && custom.suggestions(L"khong", 0).empty(), "top-k respects the limit");
        require(custom.suggestions(L"tôi").empty() && custom.suggestions(L"hello").empty(), "known and English words get no suggestions");
        for (const auto& suspect : suspects) {
            auto best = custom.suggestions(suspect.first, 1);
            require(!best.empty() && best.front() == custom.reviewSuggestion(suspect.first), "review suggestion is the top-1 suggestion");
        }
        auto variants = custom.suggestions(L"đăgn", 5);
        std::set<std::wstring> distinct(variants.begin(), variants.end());
        require(distinct.size() == variants.size(), "top-k suggestions are distinct");
    }
    Composition reviewState;
    require(type(reviewState, L"tooi nguoif ") == L"t\u00f4i nguoif ", "manual review preserves uncertain word");
    require(reviewState.reviewSource == L"nguoif" && reviewState.reviewSuggestion == L"ng\u01b0\u1eddi" &&
            reviewState.reviewContext == L"t\u00f4i", "manual review captures bounded left context");
    {   // Deferred review: the hook only marks the token; ranking later gives the same row.
        Composition deferred; deferred.deferReview = true;
        require(type(deferred, L"tooi nguoif ") == L"t\u00f4i nguoif ", "deferred review keeps the typed word");
        require(deferred.reviewSource == L"nguoif" && deferred.reviewSuggestion.empty() &&
                deferred.reviewContext == L"t\u00f4i", "deferred review marks the token without ranking");
        require(deferred.corrector.reviewSuggestion(deferred.reviewSource) == L"ng\u01b0\u1eddi", "deferred ranking matches the synchronous suggestion");
        for (const wchar_t* text : {L"tooi ", L"hello ", L"c\u00f4 ", L"tool "}) {
            Composition sync, later; later.deferReview = true;
            type(sync, text); type(later, text);
            require(sync.reviewSource.empty() == later.corrector.reviewSuggestion(later.reviewSource).empty(),
                    "deferred marking never adds a review row the synchronous path rejects");
        }
        for (const auto& word : vgdata::syllableValidCases)
            require(corrector.reviewSuggestion(word).empty() || corrector.reviewEligible(word), "eligibility is a superset of suggestions");
    }
    custom.personalProtected.insert(L"bizt"); require(custom.correct(L"bizt") == L"bizt", "personal protection overrides pair");
    custom.personalRules[L"t\u00f4i"] = L"bi\u1ebft"; custom.personalRules[L"hello"] = L"bi\u1ebft";
    require(custom.correct(L"t\u00f4i") == L"t\u00f4i" && custom.correct(L"hello") == L"hello", "valid/English priority over personal rule");
    for (auto word : {L"Bizt", L"bizt1", L"bizt_id", L"bizt@example.com"}) require(custom.correct(word) == word, "personal protected structure");
    custom.personalWords.insert(L"kh\u00f4ng");
    require(custom.correct(L"khoogn", subject) == L"kh\u00f4ng", "personal target does not block context");
}
int selfTest() {
    CheckCounter require;
    try {
        checkHostPolicy(require);
        checkCoreTyping(require);
        output("Native checks passed: " + std::to_string(require.checks) + "\n"); return 0;
    } catch (...) { return 1; }
}

// Time spent inside boundary(), the part that runs in the hook callback, for
// tokens that reach the review path. Deferred mode leaves ranking to ReviewCompute.
int benchmarkBoundary() {
    const std::wstring tokens[] = {L"nguoif", L"khong", L"bnafn", L"chwua", L"nesu", L"ddawgn", L"tooi", L"hello"};
    LARGE_INTEGER frequency{}; QueryPerformanceFrequency(&frequency);
    std::string json = "{";
    for (bool deferred : {false, true}) {
        Composition state; state.deferReview = deferred;
        std::vector<double> samples;
        for (int round = 0; round < 3000; ++round) {
            for (const auto& token : tokens) {
                for (wchar_t key : token) state.key(key);
                LARGE_INTEGER start{}, end{};
                QueryPerformanceCounter(&start);
                state.boundary(L' ');
                QueryPerformanceCounter(&end);
                if (round >= 500) samples.push_back(1e6 * double(end.QuadPart - start.QuadPart) / double(frequency.QuadPart));
                state.leftContext.clear();
            }
        }
        std::sort(samples.begin(), samples.end());
        auto at = [&](double q) { return std::to_string(samples[size_t(double(samples.size()) * q)]); };
        json += std::string(deferred ? ",\"deferred\":" : "\"synchronous\":") + "{\"samples\":" + std::to_string(samples.size()) +
                ",\"p50_us\":" + at(.5) + ",\"p95_us\":" + at(.95) + ",\"p99_us\":" + at(.99) + "}";
    }
    output(json + ",\"scope\":\"Composition::boundary only, built-in table; excludes SendInput/UIA\"}\n");
    return 0;
}
int benchmarkContext() {
    Corrector corrector;
    const std::vector<std::wstring> left{L"t\u00f4i"};
    LARGE_INTEGER frequency{}, start{}, end{}; QueryPerformanceFrequency(&frequency);
    std::vector<double> samples;
    for (int i = 0; i < 12000; ++i) {
        QueryPerformanceCounter(&start);
        auto result = corrector.correct(L"kh\u00f4gn", left);
        QueryPerformanceCounter(&end);
        if (result != L"kh\u00f4ng") return 1;
        if (i >= 2000) samples.push_back(1000.0 * (end.QuadPart - start.QuadPart) / frequency.QuadPart);
    }
    std::sort(samples.begin(), samples.end());
    output("{\"samples\":10000,\"p50_ms\":" + std::to_string(samples[5000]) +
           ",\"p95_ms\":" + std::to_string(samples[9500]) +
           ",\"p99_ms\":" + std::to_string(samples[9900]) +
           ",\"scope\":\"Warm native contextual corrector; excludes hook/UIA/SendInput/render\"}\n");
    return 0;
}
}  // namespace
