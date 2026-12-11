// SPDX-License-Identifier: GPL-2.0-or-later
// Low-level keyboard/mouse hooks: eligibility, composition and replacement per key.
// Part of the VietKeyboard.exe translation unit: include only from windows_host.cpp,
// directly or through another native/host header. See native/host/README.md.
#pragma once
#include "text_injection.hpp"
#include "focus_permit.hpp"
#include "learning.hpp"
#include "platform.hpp"

namespace {
bool eligible(HWND foreground, HWND focus, unsigned long long epoch, bool& reverseInline) {
    if (!focus || passwordStyle(focus)) { ++counters.policyDenied; return false; }
    wchar_t cls[100]{}; GetClassNameW(foreground, cls, 100);
    // Manager fields are explicit Unicode/literal data, never corrected by the global hook.
    if (wcscmp(cls, PersonalClass) == 0) return false;
    // The owned test editor is a known Win32 Edit, without COM warmup.
    if (wcscmp(cls, TestClass) == 0) {
        reverseInline = integrationTest && integrationInlineSelection;
        return focus == testEdit;
    }
    if (testOnly) return false;
    auto flags = permitFlags.load();
    if (permitEpoch.load() != epoch || permitForeground.load() != foreground || permitFocus.load() != focus) {
        ++counters.policyOtherFocus; return false;
    }
    if (permitAge() >= PermitMaxAgeMs) { ++counters.policyStale; return false; }
    if (!(flags & PermitAllowed)) { ++counters.policyDenied; return false; }
    reverseInline = (flags & PermitReverseInline) != 0;
    return true;
}

// Windows silently removes a low-level hook that stays too slow, so its time is tracked.
struct HookTimer {
    LARGE_INTEGER start{};
    HookTimer() { QueryPerformanceCounter(&start); }
    ~HookTimer() {
        LARGE_INTEGER end{}; QueryPerformanceCounter(&end);
        if (!qpcFrequency.QuadPart) return;
        const auto micros = static_cast<unsigned long long>(end.QuadPart - start.QuadPart) * 1000000ULL /
                            static_cast<unsigned long long>(qpcFrequency.QuadPart);
        if (micros > counters.hookMaxMicros.load(std::memory_order_relaxed))
            counters.hookMaxMicros.store(micros, std::memory_order_relaxed);
        if (micros > HookSlowMicros) ++counters.hookSlow;
    }
};

// Per-hook liveness for the watchdog's reinstall record: which chain went quiet. 0 = not yet called.
std::atomic<DWORD> lastKeyboardHookTick{0}, lastMouseHookTick{0};

LRESULT CALLBACK keyboard(int code, WPARAM message, LPARAM data) {
    if (code != HC_ACTION) return CallNextHookEx(keyboardHook, code, message, data);
    const DWORD hookTick = GetTickCount();
    lastHookTick.store(hookTick, std::memory_order_relaxed);
    lastKeyboardHookTick.store(hookTick, std::memory_order_relaxed);
    HookTimer timer;
    auto key = reinterpret_cast<KBDLLHOOKSTRUCT*>(data);
    if (key->dwExtraInfo == InjectionTag) return CallNextHookEx(keyboardHook, code, message, data);
    // Keys sent by another program (password manager auto-type, remote tools) are still
    // composed, but never learned: they may be a password typed into an unrecognised field.
    // The integration harness drives typing with SendInput and must keep exercising learning.
    const bool foreignInjected = (key->flags & LLKHF_INJECTED) != 0 && !integrationTest;
    bool up = message == WM_KEYUP || message == WM_SYSKEYUP;
    if (key->vkCode < 256 && up && suppressed[key->vkCode]) { suppressed[key->vkCode] = false; return 1; }
    if (up) return CallNextHookEx(keyboardHook, code, message, data);
    ++counters.keys;
    lastKeyTick.store(GetTickCount64(), std::memory_order_relaxed);
    wakeWorker();
    auto pass = [&]() {
        composition.reset();
        // This key-down reaches the app, so its key-up must too or the key stays held down.
        if (key->vkCode < 256) suppressed[key->vkCode] = false;
        return CallNextHookEx(keyboardHook, code, message, data);
    };
    if (!enabled || key->vkCode == VK_PACKET || (key->flags & LLKHF_LOWER_IL_INJECTED)) { ++counters.passDisabled; return pass(); }
    bool control = (GetAsyncKeyState(VK_CONTROL) & 0x8000) != 0;
    bool alt = (GetAsyncKeyState(VK_MENU) & 0x8000) != 0;
    if (control || alt || (GetAsyncKeyState(VK_LWIN) & 0x8000) || (GetAsyncKeyState(VK_RWIN) & 0x8000)) { ++counters.passModifier; return pass(); }
    if (key->vkCode == VK_SHIFT || key->vkCode == VK_LSHIFT || key->vkCode == VK_RSHIFT || key->vkCode == VK_CAPITAL)
        return CallNextHookEx(keyboardHook, code, message, data);
    HWND foreground = GetForegroundWindow(); DWORD thread = GetWindowThreadProcessId(foreground, nullptr);
    GUITHREADINFO info{sizeof(info)};
    if (!thread || !GetGUIThreadInfo(thread, &info)) return pass();
    auto epoch = focusEpoch.load();
    if (lastForeground != foreground || lastFocus != info.hwndFocus || lastEpoch != epoch) {
        if (!composition.raw.empty()) ++counters.midWordResets;
        composition.reset();
    }
    lastForeground = foreground; lastFocus = info.hwndFocus; lastEpoch = epoch;
    bool reverseInline = false;
    if (!eligible(foreground, info.hwndFocus, epoch, reverseInline)) return pass();
    HKL layout = GetKeyboardLayout(thread);
    if (LOWORD(reinterpret_cast<ULONG_PTR>(layout)) != 0x0409) { ++counters.passLayout; return pass(); }
    if (info.flags & (GUI_INMENUMODE | GUI_INMOVESIZE | GUI_POPUPMENUMODE | GUI_SYSTEMMENUMODE)) { ++counters.passMenu; return pass(); }
    try {
        if (key->vkCode == VK_BACK) {
            if (!composition.undoAfter.empty()) {
                auto after = composition.undoBefore;
                auto before = composition.undoAfter;
                auto learned = composition.undoBefore.substr(0, composition.undoBefore.size() - 1);
                composition.rememberUndo(); composition.reset();
                ++counters.undos;
                // A failed replacement must not swallow the key: nothing was changed.
                if (!replace(before, after, foreground, reverseInline)) return pass();
                if (!foreignInjected) queueUndoLearning(learned);
            } else if (!composition.word.empty()) {
                auto before = composition.word;
                auto after = composition.backspace();
                if (!replace(before, after, foreground, reverseInline)) return pass();
            } else return pass();
        } else if ((key->vkCode == VK_RETURN || key->vkCode == VK_TAB) && !composition.raw.empty()) {
            auto before = composition.word;
            auto after = composition.finish();
            ++counters.boundaries;
            if (before == after || !replace(before, after, foreground, reverseInline))
                return CallNextHookEx(keyboardHook, code, message, data);
            // The held key could overtake the replacement, so resend it after.
            // Only key-down: the physical key-up still passes through and stays paired.
            INPUT event{}; event.type = INPUT_KEYBOARD;
            event.ki.wVk = WORD(key->vkCode); event.ki.wScan = WORD(key->scanCode);
            event.ki.dwFlags = (key->flags & LLKHF_EXTENDED) ? KEYEVENTF_EXTENDEDKEY : 0;
            event.ki.dwExtraInfo = InjectionTag;
            if (SendInput(1, &event, sizeof(INPUT)) != 1) {
                failInjection(); failInput(); return CallNextHookEx(keyboardHook, code, message, data);
            }
            return 1;
        } else {
            BYTE state[256]{};
            state[VK_SHIFT] = (GetAsyncKeyState(VK_SHIFT) & 0x8000) ? 0x80 : 0;
            state[VK_CAPITAL] = BYTE(GetKeyState(VK_CAPITAL) & 1);
            wchar_t chars[4]{};
            int count = ToUnicodeEx(key->vkCode, key->scanCode, state, chars, 4, 4, layout);
            if (count != 1 || chars[0] < 32 || chars[0] > 126) { ++counters.passNotText; return pass(); }
            wchar_t c = chars[0];
            composition.engine.shift = state[VK_SHIFT] != 0;
            composition.engine.caps = state[VK_CAPITAL] != 0;
            auto before = composition.word;
            bool boundary = c == L' ' || wcschr(L".,!?;:()[]{}\"'", c);
            auto after = boundary ? composition.boundary(c) : composition.key(c);
            ++counters.composed;
            if (boundary) ++counters.boundaries;
            if (!replace(before, after, foreground, reverseInline)) return pass();
            if (boundary && !composition.undoAfter.empty()) {
                ++counters.corrections;
                auto source = composition.undoBefore.substr(0, composition.undoBefore.size() - 1);
                auto target = composition.undoAfter.substr(0, composition.undoAfter.size() - 1);
                if (!foreignInjected) queueAutomaticPair(source, target);
            } else if (boundary && !composition.reviewSource.empty() && !foreignInjected) {
                if (composition.deferReview) deferSuspicion(composition.reviewSource, composition.reviewContext);
                else queueSuspicion(composition.reviewSource, composition.reviewSuggestion, composition.reviewContext);
            }
        }
        if (key->vkCode < 256) suppressed[key->vkCode] = true;
        return 1;
    } catch (const std::exception& error) {
        // Engine messages are fixed strings without user text. Logged after the callback returns.
        ++counters.hookExceptions;
        lstrcpynA(hookErrorText, error.what(), sizeof(hookErrorText));
        PostMessageW(hostWindow, LogEvent, LogHookException, 0);
        failInput(); return CallNextHookEx(keyboardHook, code, message, data);
    } catch (...) {
        ++counters.hookExceptions;
        lstrcpynA(hookErrorText, "unknown exception", sizeof(hookErrorText));
        PostMessageW(hostWindow, LogEvent, LogHookException, 0);
        failInput(); return CallNextHookEx(keyboardHook, code, message, data);
    }
}

LRESULT CALLBACK mouse(int code, WPARAM message, LPARAM data) {
    const DWORD hookTick = GetTickCount();
    lastHookTick.store(hookTick, std::memory_order_relaxed);
    lastMouseHookTick.store(hookTick, std::memory_order_relaxed);
    if (code == HC_ACTION && (message == WM_LBUTTONDOWN || message == WM_RBUTTONDOWN || message == WM_MBUTTONDOWN || message == WM_MOUSEWHEEL))
        composition.reset();
    return CallNextHookEx(mouseHook, code, message, data);
}

// Windows removes a slow low-level hook without telling anyone. The tray would still say
// "V" while typing stopped working, so input the hooks missed triggers a reinstall.
// `extra` carries watchdog metadata only (ages in ms, flags, opt-in executable name), never typed text.
void reinstallHooks(const char* reason, DWORD lagMs, const std::string& extra = {}) {
    // Both chains are only touched between messages, so no event can be handled twice.
    HHOOK newKeyboard = SetWindowsHookExW(WH_KEYBOARD_LL, keyboard, instance, 0);
    HHOOK newMouse = SetWindowsHookExW(WH_MOUSE_LL, mouse, instance, 0);
    const DWORD error = GetLastError();
    if (newKeyboard) { if (keyboardHook) UnhookWindowsHookEx(keyboardHook); keyboardHook = newKeyboard; }
    if (newMouse) { if (mouseHook) UnhookWindowsHookEx(mouseHook); mouseHook = newMouse; }
    composition.reset();
    lastHookTick.store(GetTickCount());
    const auto count = ++counters.hookReinstalls;
    const std::string detail = std::string(" reason=") + reason + " lag_ms=" + std::to_string(lagMs) +
                               " count=" + std::to_string(count) + extra;
    if (!newKeyboard || !newMouse) activityLog.write("ERROR", "hook.reinstall_failed error=" + std::to_string(error) + detail);
    // The cause of repeated reinstalls is still being measured (D-03). Reinstalls are at least
    // 30 s apart; after the first 50 keep one in 10 so the bounded log is not crowded out.
    else if (count <= 50 || count % 10 == 0) activityLog.write("INFO", "hook.reinstall" + detail);
}
}  // namespace
