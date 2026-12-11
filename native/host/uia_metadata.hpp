// SPDX-License-Identifier: GPL-2.0-or-later
// UI Automation/MSAA metadata collection for the focused control. Never reads text values.
// Part of the VietKeyboard.exe translation unit: include only from windows_host.cpp,
// directly or through another native/host header. See native/host/README.md.
#pragma once
#include "constants.hpp"

namespace {
// Reads only the read-only attribute of the whole document range, never its text.
// `known`/`readOnly` stay untouched when the document range is unavailable.
void documentReadOnly(IUIAutomationTextPattern* pattern, bool& known, bool& readOnly) {
    IUIAutomationTextRange* range{};
    if (FAILED(pattern->get_DocumentRange(&range)) || !range) { if (range) range->Release(); return; }
    VARIANT attribute; VariantInit(&attribute);
    known = SUCCEEDED(range->GetAttributeValue(TextReadOnlyAttribute, &attribute)) && attribute.vt == VT_BOOL;
    if (known) readOnly = attribute.boolVal != VARIANT_FALSE;
    VariantClear(&attribute); range->Release();
}

InputMetadata inputMetadata(IUIAutomation* automation, IUIAutomationElement* element, DWORD pid, const std::wstring& processName,
                            HWND focus, std::wstring* diagnosticId = nullptr) {
    InputMetadata m;
    BOOL password = TRUE, focused = FALSE, active = FALSE;
    int type = 0, elementPid = 0;
    m.known = SUCCEEDED(element->get_CurrentIsPassword(&password)) &&
              SUCCEEDED(element->get_CurrentHasKeyboardFocus(&focused)) &&
              SUCCEEDED(element->get_CurrentIsEnabled(&active)) &&
              SUCCEEDED(element->get_CurrentProcessId(&elementPid)) &&
              SUCCEEDED(element->get_CurrentControlType(&type));
    m.password = password; m.focused = focused; m.enabled = active;
    m.controlType = type;
    m.sameProcess = DWORD(elementPid) == pid;
    m.standardTextControl = type == UIA_EditControlTypeId || type == UIA_DocumentControlTypeId;
    m.comboBoxControl = type == UIA_ComboBoxControlTypeId;
    m.groupControl = type == UIA_GroupControlTypeId;
    m.paneControl = type == UIA_PaneControlTypeId;
    m.zaloProcess = processName == L"zalo.exe";
    m.chromeProcess = processName == L"chrome.exe";
    m.wordProcess = processName == L"winword.exe";
    m.notepadPlusProcess = processName == L"notepad++.exe";
    if (!m.known || m.password || !m.focused || !m.enabled || !m.sameProcess) return m;
    if (m.wordProcess) {
        wchar_t focusClass[100]{};
        m.wordFocusClass = focus && GetClassNameW(focus, focusClass, 100) && wcscmp(focusClass, L"_WwG") == 0;
        IUIAutomationTreeWalker* walker{};
        IUIAutomationElement* current = element; current->AddRef();
        if (m.wordFocusClass && automation && SUCCEEDED(automation->get_ControlViewWalker(&walker)) && walker) {
            for (int depth = 0; current && depth < 12; ++depth) {
                CONTROLTYPEID currentType{}; int currentPid{};
                if (SUCCEEDED(current->get_CurrentControlType(&currentType)) &&
                    SUCCEEDED(current->get_CurrentProcessId(&currentPid)) && DWORD(currentPid) == pid &&
                    currentType == UIA_DocumentControlTypeId) {
                    m.wordDocument = true;
                    IUIAutomationTextPattern* textPattern{};
                    if (SUCCEEDED(current->GetCurrentPatternAs(UIA_TextPatternId, IID_IUIAutomationTextPattern,
                                                               reinterpret_cast<void**>(&textPattern))) && textPattern) {
                        m.textPattern = true;
                        documentReadOnly(textPattern, m.textReadOnlyKnown, m.textReadOnly);
                        textPattern->Release();
                    }
                    break;
                }
                IUIAutomationElement* parent{};
                if (FAILED(walker->GetParentElement(current, &parent))) parent = nullptr;
                current->Release(); current = parent;
            }
        }
        if (current) current->Release();
        if (walker) walker->Release();
    }
    if (m.paneControl && m.notepadPlusProcess) {
        UIA_HWND nativeHandle{};
        wchar_t className[100]{}; DWORD focusPid{};
        GetWindowThreadProcessId(focus, &focusPid);
        m.scintillaControl = focus && focusPid == pid && IsWindowEnabled(focus) &&
            GetClassNameW(focus, className, 100) && wcscmp(className, L"Scintilla") == 0 &&
            SUCCEEDED(element->get_CurrentNativeWindowHandle(&nativeHandle)) &&
            reinterpret_cast<HWND>(nativeHandle) == focus;
        if (!m.scintillaControl) return m;
        // Scintilla's documented scalar GET messages only. Never read document
        // text or send pointers across processes. This runs on the worker (or
        // explicit diagnostic), never in the low-level keyboard callback.
        // https://www.scintilla.org/ScintillaDoc.html
        constexpr UINT GetReadOnly = 2140, GetSelections = 2570;
        constexpr UINT GetSelectionMode = 2423, GetOvertype = 2187;
        auto query = [&](UINT message, DWORD_PTR& result) {
            return SendMessageTimeoutW(focus, message, 0, 0,
                SMTO_ABORTIFHUNG | SMTO_BLOCK | SMTO_ERRORONEXIT, 40, &result) != 0;
        };
        DWORD_PTR readOnly{}, selections{}, selectionMode{}, overtype{};
        m.scintillaStateKnown = query(GetReadOnly, readOnly) && query(GetSelections, selections) &&
                              query(GetSelectionMode, selectionMode) && query(GetOvertype, overtype) &&
                              readOnly <= 1 && overtype <= 1 && selectionMode <= 3 && selections >= 1;
        if (m.scintillaStateKnown) {
            m.scintillaReadOnly = readOnly != 0;
            m.scintillaSingleSelection = selections == 1;
            m.scintillaStreamSelection = selectionMode == 0;
            m.scintillaInsertMode = overtype == 0;
        }
        return m;
    }
    if ((m.groupControl && m.zaloProcess) || ((m.standardTextControl || m.comboBoxControl) && m.chromeProcess) || diagnosticId) {
        BSTR framework{}, id{};
        m.chromiumFramework = SUCCEEDED(element->get_CurrentFrameworkId(&framework)) &&
                              framework && wcscmp(framework, L"Chrome") == 0;
        bool idKnown = SUCCEEDED(element->get_CurrentAutomationId(&id)) && id;
        m.zaloRichInput = m.zaloProcess && idKnown && wcscmp(id, L"richInput") == 0;
        if (m.chromeProcess && type == UIA_EditControlTypeId && m.chromiumFramework &&
            idKnown && wcscmp(id, L"view_1012") == 0) {
            BSTR className{};
            m.chromeOmniboxControl = SUCCEEDED(element->get_CurrentClassName(&className)) &&
                                    className && wcscmp(className, L"OmniboxViewViews") == 0;
            SysFreeString(className);
        }
        if (diagnosticId && id) diagnosticId->assign(id, SysStringLen(id));
        SysFreeString(framework); SysFreeString(id);
    }
    if (!m.standardTextControl && !m.comboBoxControl && !(m.groupControl && m.zaloProcess && m.chromiumFramework && m.zaloRichInput) &&
        !(diagnosticId && m.groupControl && m.zaloProcess && m.chromiumFramework))
        return m;
    IUIAutomationValuePattern* pattern{};
    HRESULT hr = element->GetCurrentPatternAs(UIA_ValuePatternId, IID_IUIAutomationValuePattern,
                                              reinterpret_cast<void**>(&pattern));
    if (SUCCEEDED(hr) && pattern) {
        m.valuePattern = true;
        BOOL readOnly = TRUE;
        m.readOnlyKnown = SUCCEEDED(pattern->get_CurrentIsReadOnly(&readOnly));
        m.readOnly = readOnly;
    }
    if (m.comboBoxControl || (!m.valuePattern && (m.standardTextControl || diagnosticId))) {
        VARIANT available; VariantInit(&available);
        m.textEditPattern = SUCCEEDED(element->GetCurrentPropertyValue(UIA_IsTextEditPatternAvailablePropertyId, &available)) &&
                            available.vt == VT_BOOL && available.boolVal == VARIANT_TRUE;
        VariantClear(&available);
    }
    if (pattern) pattern->Release();
    if (!m.valuePattern && m.standardTextControl && m.textEditPattern) {
        IUIAutomationTextPattern* textPattern{};
        if (SUCCEEDED(element->GetCurrentPatternAs(UIA_TextPatternId, IID_IUIAutomationTextPattern,
                                                   reinterpret_cast<void**>(&textPattern))) && textPattern) {
            documentReadOnly(textPattern, m.textReadOnlyKnown, m.textReadOnly);
            textPattern->Release();
        }
    }
    if (!m.valuePattern && m.groupControl && m.zaloProcess && m.chromiumFramework &&
        (m.zaloRichInput || diagnosticId)) {
        VARIANT available; VariantInit(&available);
        m.valuePatternUnavailableKnown = SUCCEEDED(element->GetCurrentPropertyValue(UIA_IsValuePatternAvailablePropertyId, &available)) &&
                                         available.vt == VT_BOOL && available.boolVal == VARIANT_FALSE;
        VariantClear(&available);
        IUIAutomationLegacyIAccessiblePattern* legacy{};
        if (SUCCEEDED(element->GetCurrentPatternAs(UIA_LegacyIAccessiblePatternId, IID_IUIAutomationLegacyIAccessiblePattern,
                                                  reinterpret_cast<void**>(&legacy))) && legacy) {
            DWORD role{}, state{};
            m.legacyKnown = SUCCEEDED(legacy->get_CurrentRole(&role)) && SUCCEEDED(legacy->get_CurrentState(&state));
            m.legacyRole = role; m.legacyState = state;
        }
        if (legacy) legacy->Release();
    }
    return m;
}
}  // namespace
