// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

namespace viet_keyboard {
// MSAA constants from Oleacc.h. Keep the portable policy free of COM types.
constexpr unsigned long LegacyGroupingRole = 20;
constexpr unsigned long LegacyFocused = 0x4, LegacyFocusable = 0x100000;
constexpr unsigned long LegacyRejectedStates = 0x40 | 0x20000000 | 0x1 | 0x8000 | 0x10000;
// Only metadata, never the control's value, name, or document text.
struct InputMetadata {
    bool known = false;
    int controlType = 0;
    bool password = true, focused = false, enabled = false, sameProcess = false;
    bool standardTextControl = false, comboBoxControl = false, groupControl = false, paneControl = false;
    bool valuePattern = false, readOnlyKnown = false, readOnly = true;
    bool valuePatternUnavailableKnown = false, legacyKnown = false;
    unsigned long legacyRole = 0, legacyState = 0;
    bool textEditPattern = false, textReadOnlyKnown = false, textReadOnly = true;
    bool zaloProcess = false, chromiumFramework = false, zaloRichInput = false;
    bool chromeProcess = false, chromeOmniboxControl = false;
    bool wordProcess = false, wordFocusClass = false, wordDocument = false;
    bool textPattern = false;
    bool notepadPlusProcess = false, scintillaControl = false, scintillaStateKnown = false;
    bool scintillaReadOnly = true, scintillaSingleSelection = false;
    bool scintillaStreamSelection = false, scintillaInsertMode = false;
};

// Focus moving inside a background app says nothing about the field being typed in.
// Treating it as a focus change reset the word in progress and the pending undo, about
// once a second on a machine with busy browsers or automation in the background.
inline bool focusEventConcernsForeground(bool hasForeground, unsigned long eventProcess,
                                         unsigned long foregroundProcess, bool sameRootWindow) {
    return !hasForeground || eventProcess == foregroundProcess || sameRootWindow;
}

inline bool editableInput(const InputMetadata& m) {
    if (!m.known || m.password || !m.focused || !m.enabled || !m.sameProcess) return false;
    // Notepad++'s Win32 Scintilla editor is exposed as a Pane. Only the
    // exact focused native editor, with successful metadata queries, qualifies.
    if (m.paneControl && m.notepadPlusProcess && m.scintillaControl)
        return m.scintillaStateKnown && !m.scintillaReadOnly && m.scintillaSingleSelection &&
               m.scintillaStreamSelection && m.scintillaInsertMode;
    // Word exposes the caret below a custom UIA subtree instead of as a
    // standard Edit/Document focused element. Only admit its exact document
    // HWND and a Document ancestor whose TextPattern proves it is writable.
    if (m.wordProcess && m.wordFocusClass)
        return m.wordDocument && m.textPattern && m.textReadOnlyKnown && !m.textReadOnly;
    // Zalo's contenteditable composer is exposed as a Group, not an Edit.
    // Identify this particular editor. Its share dialog omits ValuePattern,
    // but exposes MSAA state for the same known contenteditable component.
    const bool zaloComposer = m.groupControl && m.zaloProcess &&
                              m.chromiumFramework && m.zaloRichInput;
    // Chrome also exposes writable ValuePattern on selection-only dropdowns.
    // Require TextEdit support as evidence of a text editor, plus a known
    // writable ValuePattern. TextEdit/MSAA alone cannot authorize a combobox.
    if (!m.standardTextControl && !m.comboBoxControl && !zaloComposer) return false;
    if (m.comboBoxControl)
        return m.textEditPattern && m.valuePattern && m.readOnlyKnown && !m.readOnly;
    if (m.valuePattern) return m.readOnlyKnown && !m.readOnly;
    if (zaloComposer) {
        return m.valuePatternUnavailableKnown && m.legacyKnown && m.legacyRole == LegacyGroupingRole &&
               (m.legacyState & (LegacyFocused | LegacyFocusable)) == (LegacyFocused | LegacyFocusable) &&
               !(m.legacyState & LegacyRejectedStates);
    }
    return m.standardTextControl && m.textEditPattern && m.textReadOnlyKnown && !m.textReadOnly;
}

// Chrome's native OmniboxViewViews selects inline completion backwards,
// with the caret immediately after the user's typed prefix. HTML editors
// and unidentified controls must keep the ordinary Backspace replacement.
inline bool reverseInlineReplacement(const InputMetadata& m) {
    return editableInput(m) && m.standardTextControl && m.chromeProcess &&
           m.chromiumFramework && m.chromeOmniboxControl;
}
}
