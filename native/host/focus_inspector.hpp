// SPDX-License-Identifier: GPL-2.0-or-later
// --inspect-focus: user-invoked diagnostic printing control flags only.
// Part of the VietKeyboard.exe translation unit: include only from windows_host.cpp,
// directly or through another native/host header. See native/host/README.md.
#pragma once
#include "uia_metadata.hpp"
#include "platform.hpp"

namespace {
// A user-invoked diagnostic. Only flags and an ASCII control identifier,
// without the control's value/name/text or clipboard data.
int inspectFocus() {
    CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    IUIAutomation* automation{};
    CoCreateInstance(CLSID_CUIAutomation, nullptr, CLSCTX_INPROC_SERVER, IID_IUIAutomation,
                     reinterpret_cast<void**>(&automation));
    HWND foreground = GetForegroundWindow();
    DWORD pid{}, thread = GetWindowThreadProcessId(foreground, &pid);
    GUITHREADINFO info{sizeof(info)};
    std::wstring processName;
    bool safeWindow = foreground && thread && GetGUIThreadInfo(thread, &info) && info.hwndFocus &&
                      !passwordStyle(info.hwndFocus) && processAllowed(pid, &processName);
    InputMetadata m;
    std::wstring automationId;
    IUIAutomationElement* element{};
    if (safeWindow && automation && SUCCEEDED(automation->GetFocusedElement(&element)) && element)
        m = inputMetadata(automation, element, pid, processName, info.hwndFocus, &automationId);
    bool textPattern = false, textReadOnlyKnown = false, textReadOnly = true;
    if (element && m.known && !m.password && m.focused && m.enabled && m.sameProcess && m.zaloProcess) {
        IUIAutomationTextPattern* pattern{};
        if (SUCCEEDED(element->GetCurrentPatternAs(UIA_TextPatternId, IID_IUIAutomationTextPattern,
                                                 reinterpret_cast<void**>(&pattern))) && pattern) {
            textPattern = true;
            documentReadOnly(pattern, textReadOnlyKnown, textReadOnly);
        }
        if (pattern) pattern->Release();
    }
    bool stable = foreground == GetForegroundWindow();
    GUITHREADINFO current{sizeof(current)};
    stable = stable && GetGUIThreadInfo(thread, &current) && current.hwndFocus == info.hwndFocus;
    std::ostringstream report;
    auto asciiMetadata = [](BSTR value) {
        std::string result;
        if (!value || SysStringLen(value) > 128) return std::string("<omitted>");
        for (UINT i = 0; i < SysStringLen(value); ++i) {
            wchar_t c = value[i];
            if (!((c >= L'a' && c <= L'z') || (c >= L'A' && c <= L'Z') ||
                  (c >= L'0' && c <= L'9') || c == L'_' || c == L'-' || c == L'.'))
                return std::string("<omitted>");
            result += char(c);
        }
        return result.empty() ? std::string("<empty>") : result;
    };
    std::string identifier;
    if (automationId.size() <= 128) {
        for (wchar_t c : automationId) {
            if (!((c >= L'a' && c <= L'z') || (c >= L'A' && c <= L'Z') ||
                  (c >= L'0' && c <= L'9') || c == L'_' || c == L'-' || c == L'.' || c == L':')) {
                identifier = "<omitted>"; break;
            }
            identifier += char(c);
        }
    } else identifier = "<omitted>";
    if (identifier.empty()) identifier = "<empty>";
    wchar_t focusClass[100]{};
    GetClassNameW(info.hwndFocus, focusClass, 100);
    std::string focusClassAscii;
    for (wchar_t c : std::wstring(focusClass))
        focusClassAscii += c <= 0x7f ? char(c) : '?';
    DWORD_PTR hostPolicy{};
    if (HWND host = FindWindowW(HostClass, nullptr))
    {
        SendMessageTimeoutW(host, PolicyStatus, 0, 0, SMTO_ABORTIFHUNG, 200, &hostPolicy);
    }
    report << "focus-metadata safe-window=" << safeWindow << " stable=" << stable
           << " known=" << m.known << " password=" << m.password << " focused=" << m.focused
           << " enabled=" << m.enabled << " same-process=" << m.sameProcess
           << " control-type=" << m.controlType
           << " standard-text=" << m.standardTextControl << " group=" << m.groupControl
           << " combo-box=" << m.comboBoxControl
           << " pane=" << m.paneControl << " notepad-plus=" << m.notepadPlusProcess
           << " scintilla=" << m.scintillaControl << " scintilla-state-known=" << m.scintillaStateKnown
           << " scintilla-readonly=" << m.scintillaReadOnly
           << " scintilla-single-selection=" << m.scintillaSingleSelection
           << " scintilla-stream-selection=" << m.scintillaStreamSelection
           << " scintilla-insert-mode=" << m.scintillaInsertMode
           << " zalo=" << m.zaloProcess << " chrome=" << m.chromiumFramework << " rich-input=" << m.zaloRichInput
           << " chrome-process=" << m.chromeProcess << " chrome-omnibox=" << m.chromeOmniboxControl
           << " word-process=" << m.wordProcess << " word-focus-class=" << m.wordFocusClass
           << " word-document=" << m.wordDocument
           << " automation-id=" << identifier
           << " value-pattern=" << m.valuePattern << " readonly-known=" << m.readOnlyKnown
           << " readonly=" << m.readOnly << " text-edit=" << m.textEditPattern
           << " text-edit-readonly-known=" << m.textReadOnlyKnown
           << " text-edit-readonly=" << m.textReadOnly
           << " generic-text-pattern=" << m.textPattern
           << " text-pattern=" << textPattern << " text-readonly-known=" << textReadOnlyKnown
           << " text-readonly=" << textReadOnly
           << " value-unavailable-known=" << m.valuePatternUnavailableKnown
           << " legacy-known=" << m.legacyKnown << " legacy-role=" << m.legacyRole << " legacy-state=" << m.legacyState
           << " permitted=" << (safeWindow && stable && editableInput(m))
           << " host-policy=" << hostPolicy << " focus-class=" << focusClassAscii;
    if (element && automation) {
        IUIAutomationTreeWalker* walker{};
        if (SUCCEEDED(automation->get_ControlViewWalker(&walker)) && walker) {
            IUIAutomationElement* current = element; current->AddRef();
            report << " ancestors=";
            for (int depth = 0; current && depth < 8; ++depth) {
                CONTROLTYPEID currentType{}; BSTR currentClass{}, framework{}; UIA_HWND native{};
                current->get_CurrentControlType(&currentType);
                current->get_CurrentClassName(&currentClass);
                current->get_CurrentFrameworkId(&framework);
                current->get_CurrentNativeWindowHandle(&native);
                report << (depth ? "," : "") << currentType << ":" << asciiMetadata(currentClass)
                       << ":" << asciiMetadata(framework) << ":" << (reinterpret_cast<HWND>(native) == info.hwndFocus);
                SysFreeString(currentClass); SysFreeString(framework);
                IUIAutomationElement* parent{};
                if (FAILED(walker->GetParentElement(current, &parent))) parent = nullptr;
                current->Release(); current = parent;
            }
            if (current) current->Release();
            walker->Release();
        }
    }
    report << '\n';
    output(report.str());
    if (element) element->Release();
    if (automation) automation->Release();
    CoUninitialize();
    return 0;
}
}  // namespace
