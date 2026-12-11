// SPDX-License-Identifier: GPL-2.0-or-later
// SendInput output of the Unicode delta, and the fail-safe when Windows rejects it.
// Part of the VietKeyboard.exe translation unit: include only from windows_host.cpp,
// directly or through another native/host header. See native/host/README.md.
#pragma once
#include "tray.hpp"

namespace {
void failInjection() {
    PostMessageW(hostWindow, LogEvent, LogInputFailed, GetLastError());
    ++counters.injectFailed;
}
void failInput() {
    enabled = false; failed = true; composition.reset(); updateTray();
    showTrayWarning(L"Viet Keyboard by TD đã tạm tắt",
                    L"Windows không nhận đủ phím thay thế. Bật lại bằng Ctrl+Shift+Space nếu ô nhập hỗ trợ.");
}

bool replace(const std::wstring& before, const std::wstring& after, HWND foreground, bool reverseInline = false) {
    if (GetForegroundWindow() != foreground) { composition.reset(); ++counters.foregroundRaces; return false; }
    auto delta = difference(before, after);
    std::vector<INPUT> events;
    auto virtualKey = [&](WORD key, DWORD flags) {
        INPUT event{}; event.type = INPUT_KEYBOARD; event.ki.wVk = key;
        event.ki.dwFlags = flags; event.ki.dwExtraInfo = InjectionTag; events.push_back(event);
    };
    if (reverseInline && delta.backspaces) {
        // Backspace alone would only remove Chrome's selected suggestion,
        // leaving the old vowel behind. Extend its reverse selection over
        // our suffix, then delete once. With no suggestion this selects only
        // our suffix, including when text remains to the right of the caret.
        bool shiftHeld = (GetAsyncKeyState(VK_SHIFT) & 0x8000) != 0;
        if (!shiftHeld) virtualKey(VK_LSHIFT, 0);
        for (size_t i = 0; i < delta.backspaces; ++i) {
            virtualKey(VK_LEFT, KEYEVENTF_EXTENDEDKEY);
            virtualKey(VK_LEFT, KEYEVENTF_EXTENDEDKEY | KEYEVENTF_KEYUP);
        }
        if (!shiftHeld) virtualKey(VK_LSHIFT, KEYEVENTF_KEYUP);
        virtualKey(VK_BACK, 0); virtualKey(VK_BACK, KEYEVENTF_KEYUP);
    } else {
        for (size_t i = 0; i < delta.backspaces; ++i) { virtualKey(VK_BACK, 0); virtualKey(VK_BACK, KEYEVENTF_KEYUP); }
    }
    for (wchar_t c : delta.append) {
        INPUT event{}; event.type = INPUT_KEYBOARD; event.ki.wScan = c;
        event.ki.dwFlags = KEYEVENTF_UNICODE; event.ki.dwExtraInfo = InjectionTag; events.push_back(event);
        event.ki.dwFlags |= KEYEVENTF_KEYUP; events.push_back(event);
    }
    if (events.empty()) return true;
    if (SendInput(UINT(events.size()), events.data(), sizeof(INPUT)) != events.size()) { failInjection(); failInput(); return false; }
    ++counters.injected;
    return true;
}
}  // namespace
