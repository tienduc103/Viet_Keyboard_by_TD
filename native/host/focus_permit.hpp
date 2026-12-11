// SPDX-License-Identifier: GPL-2.0-or-later
// Focus epoch and the permit the accessibility worker publishes for the hook.
// Part of the VietKeyboard.exe translation unit: include only from windows_host.cpp,
// directly or through another native/host header. See native/host/README.md.
#pragma once
#include "state.hpp"

namespace {
ULONGLONG permitAge() {
    const ULONGLONG now = GetTickCount64(), published = permitTime.load();
    return now > published ? now - published : 0;
}
void wakeWorker() {
    if (workerIdle.load(std::memory_order_relaxed) && workerWake) SetEvent(workerWake);
}

void invalidate() { permitFlags.store(0); focusEpoch.fetch_add(1); wakeWorker(); }
bool scintillaSuggestionWindow(HWND hwnd, HWND focus, DWORD thread) {
    if (!hwnd || !focus || !thread || GetWindowThreadProcessId(hwnd, nullptr) != thread) return false;
    HWND popup = GetParent(hwnd);
    wchar_t listClass[100]{}, popupClass[100]{};
    return GetClassNameW(hwnd, listClass, 100) && wcscmp(listClass, L"ListBox") == 0 &&
        GetClassNameW(popup, popupClass, 100) && wcscmp(popupClass, L"ListBoxX") == 0 &&
        // Win32 promotes a popup's child-window owner to its top-level frame.
        GetWindow(popup, GW_OWNER) == GetAncestor(focus, GA_ROOT);
}
void CALLBACK focusChanged(HWINEVENTHOOK, DWORD event, HWND hwnd, LONG object, LONG child, DWORD, DWORD) {
    if (event == EVENT_OBJECT_FOCUS && hwnd) {
        HWND foreground = GetForegroundWindow();
        DWORD foregroundProcess{}, eventProcess{};
        GetWindowThreadProcessId(foreground, &foregroundProcess);
        GetWindowThreadProcessId(hwnd, &eventProcess);
        if (!focusEventConcernsForeground(foreground != nullptr, eventProcess, foregroundProcess,
                                          GetAncestor(hwnd, GA_ROOT) == foreground)) {
            ++counters.focusEventsIgnored;
            return;
        }
    }
    // Scintilla's autocomplete ListBox reports focus on its selected item,
    // while native keyboard focus remains in the editor. Keep composition only
    // for this identified popup owned by the recently classified editor.
    if (event == EVENT_OBJECT_FOCUS && object == OBJID_CLIENT && child > 0 &&
        (permitFlags.load() & PermitScintilla) && permitEpoch.load() == focusEpoch.load() &&
        permitAge() < PermitMaxAgeMs && permitForeground.load() == GetForegroundWindow()) {
        HWND focus = permitFocus.load();
        DWORD thread = GetWindowThreadProcessId(GetForegroundWindow(), nullptr);
        GUITHREADINFO info{sizeof(info)};
        if (thread && GetGUIThreadInfo(thread, &info) && info.hwndFocus == focus &&
            scintillaSuggestionWindow(hwnd, focus, thread)) return;
    }
    invalidate();
}
}  // namespace
