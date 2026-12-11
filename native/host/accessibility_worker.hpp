// SPDX-License-Identifier: GPL-2.0-or-later
// Worker thread that classifies the focused control off the hook thread.
// Part of the VietKeyboard.exe translation unit: include only from windows_host.cpp,
// directly or through another native/host header. See native/host/README.md.
#pragma once
#include "uia_metadata.hpp"
#include "focus_permit.hpp"
#include "platform.hpp"

namespace {
// All cross-process COM calls run off the hook thread. No value/text property
// is read. A stale or failed classification means pass-through.
void accessibilityWorker() {
    CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    IUIAutomation* automation{};
    HRESULT created = CoCreateInstance(CLSID_CUIAutomation, nullptr, CLSCTX_INPROC_SERVER, IID_IUIAutomation,
                                       reinterpret_cast<void**>(&automation));
    if (FAILED(created) || !automation) {
        char text[64]{};
        snprintf(text, sizeof(text), "uia.unavailable hr=0x%08lX", static_cast<unsigned long>(created));
        activityLog.write("ERROR", text);
    }
    std::wstring detailProcess; bool detailAllowed = false;
    while (workerRunning.load()) {
        ++counters.uiaRuns;
        auto epoch = focusEpoch.load();
        HWND foreground = GetForegroundWindow();
        DWORD pid{}, thread = GetWindowThreadProcessId(foreground, &pid);
        GUITHREADINFO info{sizeof(info)};
        std::wstring processName;
        bool allowed = foreground && thread && GetGUIThreadInfo(thread, &info) && info.hwndFocus &&
                       !passwordStyle(info.hwndFocus) && processAllowed(pid, &processName);
        bool reverseInline = false;
        bool scintilla = false;
        if (allowed && automation) {
            IUIAutomationElement* element{};
            allowed = SUCCEEDED(automation->GetFocusedElement(&element)) && element;
            if (!allowed) ++counters.uiaFailures;
            if (allowed) {
                auto metadata = inputMetadata(automation, element, pid, processName, info.hwndFocus);
                allowed = editableInput(metadata);
                reverseInline = reverseInlineReplacement(metadata);
                scintilla = allowed && metadata.paneControl && metadata.notepadPlusProcess && metadata.scintillaControl;
                element->Release();
            }
        } else allowed = false;
        GUITHREADINFO current{sizeof(current)};
        if (epoch == focusEpoch.load() && foreground == GetForegroundWindow() &&
            GetGUIThreadInfo(thread, &current) && current.hwndFocus == info.hwndFocus) {
            permitForeground.store(foreground); permitFocus.store(info.hwndFocus);
            permitEpoch.store(epoch); permitTime.store(GetTickCount64());
            permitFlags.store(allowed ? (PermitAllowed | (reverseInline ? PermitReverseInline : 0u) | (scintilla ? PermitScintilla : 0u)) : 0u);
        }
        // Opt-in support detail: executable name and decision, never titles or field contents.
        if (logDetail && (processName != detailProcess || allowed != detailAllowed)) {
            detailProcess = processName; detailAllowed = allowed;
            activityLog.write("DEBUG", "policy process=" + logUtf8(processName) + " allowed=" + (allowed ? "1" : "0"));
        }
        const ULONGLONG lastKey = lastKeyTick.load(std::memory_order_relaxed), now = GetTickCount64();
        if (now > lastKey && now - lastKey > ActiveWindowMs && epoch == focusEpoch.load()) {
            // Nobody is typing: stop waking the focused app 28 times a second. The flag goes
            // up before the epoch is read again, so a focus event either sees it or is seen.
            workerIdle.store(true);
            if (epoch == focusEpoch.load()) WaitForSingleObject(workerWake, sessionLocked.load() ? INFINITE : IdlePollMs);
            workerIdle.store(false);
        } else std::this_thread::sleep_for(std::chrono::milliseconds(ActivePollMs));
    }
    if (automation) automation->Release();
    CoUninitialize();
}
}  // namespace
