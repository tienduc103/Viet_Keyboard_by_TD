// SPDX-License-Identifier: GPL-2.0-or-later
// Hidden host window: tray menu, commands, personal worker results, timers, session events.
// Part of the VietKeyboard.exe translation unit: include only from windows_host.cpp,
// directly or through another native/host header. See native/host/README.md.
#pragma once
#include "integration_harness.hpp"
#include "personal_window.hpp"
#include "playground_window.hpp"
#include "shell_shortcuts.hpp"
#include "telemetry.hpp"
#include "learning.hpp"
#include "storage.hpp"
#include "focus_permit.hpp"
#include "tray.hpp"

namespace {
void menu() {
    HMENU popup = CreatePopupMenu();
    AppendMenuW(popup, MF_STRING | (enabled ? MF_CHECKED : 0), Toggle, L"Bật tiếng Việt\tCtrl+Shift+Space");
    AppendMenuW(popup, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(popup, MF_STRING | (!method ? MF_CHECKED : 0), Telex, L"Telex");
    AppendMenuW(popup, MF_STRING | (method ? MF_CHECKED : 0), Vni, L"VNI");
    AppendMenuW(popup, MF_STRING | (composition.automatic ? MF_CHECKED : 0), AutoCorrect, L"Tự sửa lỗi đã xác nhận");
    AppendMenuW(popup, MF_STRING | (personalData.learning ? MF_CHECKED : 0), LearningToggle, L"Học và lưu hàng chờ xem xét (local)");
    AppendMenuW(popup, MF_STRING, PersonalManager, L"Từ điển cá nhân...");
    AppendMenuW(popup, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(popup, MF_STRING, Playground, L"Mở ô thử gõ Windows");
    auto path = startupPath(); bool autostart = !path.empty() && GetFileAttributesW(path.c_str()) != INVALID_FILE_ATTRIBUTES;
    AppendMenuW(popup, MF_STRING | (autostart ? MF_CHECKED : 0), Startup, L"Khởi động cùng Windows");
    AppendMenuW(popup, MF_STRING | (activityLog.path().empty() ? MF_GRAYED : 0), OpenLog, L"Mở nhật ký hoạt động");
    AppendMenuW(popup, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(popup, MF_STRING, Quit, L"Thoát\tCtrl+Shift+F12");
    POINT point; GetCursorPos(&point); SetForegroundWindow(hostWindow);
    int item = TrackPopupMenu(popup, TPM_RETURNCMD | TPM_RIGHTBUTTON, point.x, point.y, 0, hostWindow, nullptr);
    DestroyMenu(popup); PostMessageW(hostWindow, WM_NULL, 0, 0);
    if (item) PostMessageW(hostWindow, WM_COMMAND, item, 0);
}

LRESULT CALLBACK hostProcedure(HWND window, UINT message, WPARAM wparam, LPARAM lparam) {
    if (message == PolicyStatus) {
        DWORD thread = GetWindowThreadProcessId(GetForegroundWindow(), nullptr);
        GUITHREADINFO info{sizeof(info)};
        return (permitFlags.load() & PermitAllowed) | (permitAge() < PermitMaxAgeMs ? PolicyFresh : 0u) |
            (permitEpoch.load() == focusEpoch.load() ? PolicySameEpoch : 0u) |
            (permitForeground.load() == GetForegroundWindow() ? PolicySameForeground : 0u) |
            (thread && GetGUIThreadInfo(thread, &info) && permitFocus.load() == info.hwndFocus ? PolicySameFocus : 0u);
    }
    if (message == QuitRequest) { DestroyWindow(window); return 0; }
    if (message == LogEvent) {
        if (wparam == LogInputFailed) activityLog.write("ERROR", "input.send_failed error=" + std::to_string(lparam));
        else if (wparam == LogHookException) activityLog.write("ERROR", std::string("hook.exception message=\"") + hookErrorText + "\"");
        return 0;
    }
    if (message == WM_POWERBROADCAST) {
        // A hook often does not survive sleep; nothing would report that.
        if (wparam == PBT_APMRESUMEAUTOMATIC || wparam == PBT_APMRESUMESUSPEND) {
            activityLog.write("INFO", "power.resume");
            reinstallHooks("resume", 0); invalidate();
        }
        return TRUE;
    }
    if (message == WM_WTSSESSION_CHANGE) {
        // invalidate() revokes the permit and wakes the worker, so typing after unlock gets a fresh one.
        if (wparam == WTS_SESSION_LOCK) { sessionLocked.store(true); invalidate(); }
        else if (wparam == WTS_SESSION_UNLOCK) { sessionLocked.store(false); invalidate(); }
        return 0;
    }
    if (message == WM_TIMER && wparam == WatchdogTimer) { watchdogTick(); return 0; }
    if (message == IntegrationStart) {
        if (!integrationTest || integrationStage != 0) return 0;
        return SetTimer(hostWindow, IntegrationTimer, 500, nullptr) != 0;
    }
    if (message == ReviewCompute) { computePendingReviews(); return 0; }
    if (message == PersonalFlush) {
        while (!pendingLearning.empty()) {
            if (!personalWorker.submit(std::move(pendingLearning.front()))) {
                learningQueueOverflow = true;
            }
            pendingLearning.pop_front();
        }
        if (learningQueueOverflow) {
            personalError = L"Chưa lưu được một lựa chọn: hàng đợi đang bận. Lựa chọn chỉ giữ trong phiên.";
            refreshPersonalWindow(); learningQueueOverflow = false;
        }
        return 0;
    }
    if (message == PersonalReload || (message == WM_TIMER && wparam == PersonalReloadTimer)) {
        if (!testOnly || integrationLearningTest) personalWorker.submit({PersonalOp::Reload}); return 0;
    }
    if (message == PersonalUpdated) {
        bool restoreFocus = false;
        for (const auto& result : personalWorker.takeResults()) {
            if (personalFocusRequest.target != PersonalFocusTarget::None && result.kind == personalFocusRequest.kind &&
                result.source == personalFocusRequest.source)
                restoreFocus = true;
            if (result.error.empty()) {
                applyPersonal(result.data); personalError.clear(); lastPersonalLogError.clear();
                // Explicit replace/forget may override a session exception. An automatic
                // pair must never erase a newer undo while worker results are in flight.
                if (result.kind == PersonalOp::Forget || result.kind == PersonalOp::Replace)
                    composition.corrector.exceptions.erase(lower(result.source));
            } else {
                personalError = L"Không lưu/nạp được từ cá nhân. " + utf8(result.error.data(), int(result.error.size()));
                // Store messages are fixed strings without words. Repeats would flood the log.
                if (result.error != lastPersonalLogError) {
                    lastPersonalLogError = result.error;
                    activityLog.write("ERROR", "personal.error message=\"" + result.error + "\"");
                }
                tray.uFlags = NIF_INFO; wcscpy_s(tray.szInfoTitle, L"Từ điển cá nhân Viet Keyboard by TD");
                wcscpy_s(tray.szInfo, L"Lựa chọn chưa được lưu. Mở Từ điển cá nhân để xem lỗi; file cũ được giữ.");
                tray.dwInfoFlags = NIIF_WARNING; Shell_NotifyIconW(NIM_MODIFY, &tray); tray.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
            }
        }
        refreshPersonalWindow();
        if (restoreFocus) restorePersonalFocus();
        return 0;
    }
    if (message == WM_TIMER && wparam == IntegrationTimer && integrationTest) {
        if (integrationLearningTest) learningIntegrationTick(); else integrationTick(); return 0;
    }
    if (message == WM_TIMER && wparam == PersonalFocusTimer && integrationPersonalFocusTest) {
        personalFocusIntegrationTick(); return 0;
    }
    if (message == TrayMessage) {
        if (LOWORD(lparam) == WM_RBUTTONUP || LOWORD(lparam) == WM_CONTEXTMENU) menu();
        if (LOWORD(lparam) == WM_LBUTTONUP) PostMessageW(window, WM_COMMAND, Toggle, 0);
        return 0;
    }
    if (message == StatusMessage) return (enabled ? StatusEnabled : 0) | (method ? StatusVni : 0) | (composition.automatic ? StatusAutoCorrect : 0) |
        (keyboardHook ? StatusHookReady : 0) | (personalData.learning && !elevatedHost ? StatusLearning : 0) | (elevatedHost ? StatusElevated : 0);
    if (message == WM_HOTKEY) {
        PostMessageW(window, WM_COMMAND, wparam == ToggleHotkey ? Toggle : Quit, 0); return 0;
    }
    if (message == WM_COMMAND) {
        int item = LOWORD(wparam);
        if (item == Toggle) { enabled = !enabled; failed = false; }
        else if (item == Telex || item == Vni) { method = item == Vni; composition.engine.configure(method); }
        else if (item == AutoCorrect) composition.automatic = !composition.automatic;
        else if (item == Playground) { openPlayground(); return 0; }
        else if (item == PersonalManager) { openPersonalWindow(); return 0; }
        else if (item == LearningToggle) { personalWorker.submit({PersonalOp::Learning, {}, {}, !personalData.learning}); return 0; }
        else if (item == Startup) { toggleStartup(); return 0; }
        else if (item == OpenLog) { openActivityLog(); return 0; }
        else if (item == Quit) { DestroyWindow(window); return 0; }
        composition.reset(); updateTray(); if (!testOnly) saveSettings(); logMode(); return 0;
    }
    if (message == WM_CLOSE) { DestroyWindow(window); return 0; }
    if (message == WM_DESTROY) { PostQuitMessage(personalFocusTestFailed ? 1 : 0); return 0; }
    static UINT taskbarCreated = RegisterWindowMessageW(L"TaskbarCreated");
    if (message == taskbarCreated) { Shell_NotifyIconW(NIM_ADD, &tray); updateTray(); return 0; }
    return DefWindowProcW(window, message, wparam, lparam);
}
}  // namespace
