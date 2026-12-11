// SPDX-License-Identifier: GPL-2.0-or-later
// Metadata-only activity log records, counters and the hook watchdog.
// Part of the VietKeyboard.exe translation unit: include only from windows_host.cpp,
// directly or through another native/host header. See native/host/README.md.
#pragma once
#include "keyboard_hook.hpp"
#include "platform.hpp"

namespace {
void logStats(const char* reason) {
    static unsigned long long loggedKeys = ~0ULL;
    const auto keys = counters.keys.load();
    if (keys == loggedKeys) return;
    loggedKeys = keys;
    const auto n = [](const HostCounters::Count& value) { return std::to_string(value.load()); };
    activityLog.write("INFO", std::string("stats reason=") + reason + " keys=" + n(counters.keys) + " composed=" + n(counters.composed) +
        " boundaries=" + n(counters.boundaries) + " corrections=" + n(counters.corrections) + " undos=" + n(counters.undos) +
        " pairs=" + n(counters.pairsQueued) + " reviews=" + n(counters.reviewsQueued) +
        " pass_disabled=" + n(counters.passDisabled) + " pass_modifier=" + n(counters.passModifier) + " pass_not_text=" + n(counters.passNotText) +
        " pass_layout=" + n(counters.passLayout) + " pass_menu=" + n(counters.passMenu) +
        " policy_denied=" + n(counters.policyDenied) + " policy_stale=" + n(counters.policyStale) + " policy_other_focus=" + n(counters.policyOtherFocus) +
        " mid_word_resets=" + n(counters.midWordResets) + " focus_ignored=" + n(counters.focusEventsIgnored) +
        " injected=" + n(counters.injected) + " inject_failed=" + n(counters.injectFailed) +
        " foreground_races=" + n(counters.foregroundRaces) + " hook_exceptions=" + n(counters.hookExceptions) +
        " hook_slow=" + n(counters.hookSlow) + " hook_max_us=" + n(counters.hookMaxMicros) + " hook_reinstalls=" + n(counters.hookReinstalls) +
        " uia_runs=" + n(counters.uiaRuns) + " uia_failures=" + n(counters.uiaFailures) +
        " reinstalls_skipped=" + n(counters.reinstallsSkipped) +
        " reinstalls_skipped_pass_through=" + n(counters.reinstallsSkippedPassThrough));
}
// A VM that holds keyboard and mouse (vmware.exe, measured in a6/D-03) consumes input before this
// hook sees it, so the watchdog lags although the hook is alive. When the policy has just denied
// composing in the foreground app, a missed hook costs nothing there: skip. A stale or missing
// classification keeps the old behaviour. The owned test editor composes without a permit.
bool foregroundPassThrough() {
    HWND foreground = GetForegroundWindow();
    if (!foreground) return false;
    wchar_t cls[100]{};
    if (GetClassNameW(foreground, cls, 100) && wcscmp(cls, TestClass) == 0) return false;
    return permitForeground.load() == foreground && permitEpoch.load() == focusEpoch.load() &&
           permitAge() < PermitMaxAgeMs && !(permitFlags.load() & PermitAllowed);
}
// Windows does not deliver input aimed at a higher-integrity window to this hook, so the
// watchdog's lag there is expected, not a removed hook. A token that cannot be read counts as higher.
bool foregroundAboveHost() {
    DWORD pid{}; GetWindowThreadProcessId(GetForegroundWindow(), &pid);
    if (!pid) return false;
    HANDLE process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (!process) return true;
    const bool above = integrity(process) > hostIntegrity();
    CloseHandle(process);
    return above;
}
// Metadata that tells the candidate causes of an input-lag reinstall apart (D-03):
// one quiet chain (keyboard vs mouse), input the hooks never see (touchpad/pen: both
// ages large, input recent), or this thread itself blocked (tick_gap_ms well above WatchdogMs).
std::string reinstallEvidence(DWORD inputTime, ULONGLONG tickGap) {
    const DWORD tick = GetTickCount();
    const auto age = [tick](DWORD last) { return last ? std::to_string(tick - last) : std::string("-1"); };
    std::string evidence = " keyboard_age_ms=" + age(lastKeyboardHookTick.load()) +
                           " mouse_age_ms=" + age(lastMouseHookTick.load()) +
                           " input_age_ms=" + std::to_string(tick - inputTime) +
                           " tick_gap_ms=" + std::to_string(tickGap);
    // Executable name only with the opt-in support detail, as for the policy records.
    if (logDetail) {
        DWORD pid{}; GetWindowThreadProcessId(GetForegroundWindow(), &pid);
        std::wstring processName;
        evidence += " process=" + (pid && processAllowed(pid, &processName) ? logUtf8(processName) : std::string("-"));
    }
    return evidence;
}
void watchdogTick() {
    static ULONGLONG lastReinstall = 0, lastStats = GetTickCount64(), lastTick = 0;
    const ULONGLONG now = GetTickCount64();
    // A tick far later than WatchdogMs means this thread was blocked, and the hooks with it.
    const ULONGLONG tickGap = lastTick ? now - lastTick : 0;
    lastTick = now;
    LASTINPUTINFO input{sizeof(input)};
    if (GetLastInputInfo(&input)) {
        const DWORD lag = input.dwTime - lastHookTick.load();
        // Signed compare: input older than the last hook call wraps to a huge DWORD.
        if (static_cast<LONG>(lag) > static_cast<LONG>(HookLagMs) && now - lastReinstall >= ReinstallGapMs) {
            // Checked again every tick, so a hook that really died is reinstalled once that window leaves.
            if (foregroundAboveHost()) ++counters.reinstallsSkipped;
            else if (foregroundPassThrough()) ++counters.reinstallsSkippedPassThrough;
            else { lastReinstall = now; reinstallHooks("input-lag", lag, reinstallEvidence(input.dwTime, tickGap)); }
        }
    }
    if (now - lastStats >= StatsEveryMs) { lastStats = now; logStats("periodic"); }
}
void logMode() {
    activityLog.write("INFO", std::string("mode enabled=") + (enabled ? "1" : "0") + " method=" + (method ? "vni" : "telex") +
                              " autocorrect=" + (composition.automatic ? "1" : "0") + " learning=" + (personalData.learning ? "1" : "0"));
}
void openActivityLog() {
    // ShellExecute from an elevated host would run the HKCU file handler as administrator.
    if (elevatedHost) {
        MessageBoxW(hostWindow, L"Viet Keyboard by TD đang chạy với quyền quản trị nên không ghi nhật ký.\n"
                                L"Chạy Viet Keyboard by TD bằng quyền thường để có nhật ký hoạt động.",
                    L"Viet Keyboard by TD", MB_ICONINFORMATION);
        return;
    }
    const auto& file = activityLog.path();
    if (file.empty()) return;
    const auto target = fileExists(file) ? file : file.substr(0, file.find_last_of(L"\\/"));
    ShellExecuteW(nullptr, L"open", target.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
}
}  // namespace
