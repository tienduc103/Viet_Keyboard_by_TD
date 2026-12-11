// SPDX-License-Identifier: GPL-2.0-or-later
// One-shot commands: each runs, prints to the console and exits without installing hooks.
// Part of the VietKeyboard.exe translation unit: include only from windows_host.cpp,
// directly or through another native/host header. See native/host/README.md.
#pragma once
#include "launch.hpp"
#include "self_test.hpp"
#include "focus_inspector.hpp"
#include "shell_shortcuts.hpp"
#include <optional>

namespace {
std::string hostStatusText() {
    HWND existing = FindWindowW(HostClass, nullptr);
    if (!existing) return std::string("not-running");
    DWORD_PTR value{};
    if (!SendMessageTimeoutW(existing, StatusMessage, 0, 0, SMTO_ABORTIFHUNG, 1000, &value)) return std::string("no-answer");
    return std::string("running ") + ((value & StatusEnabled) ? "enabled " : "english ") +
           ((value & StatusVni) ? "vni " : "telex ") + ((value & StatusAutoCorrect) ? "autocorrect " : "no-autocorrect ") +
           ((value & StatusHookReady) ? "hook-ready " : "hook-failed ") +
           ((value & StatusLearning) ? "learning-on" : "learning-off") + ((value & StatusElevated) ? " elevated" : "");
}
// Exercises rotation and line sanitizing on a directory owned by the test.
int runLogSelfTest(const LaunchContext& launch) {
    const auto& arguments = launch.arguments;
    if (arguments.size() != 2) { output("Usage: --log-self-test DIRECTORY\n"); return 30; }
    ActivityLog log;
    log.start(arguments[1]);
    const std::string filler(200, 'x');
    for (int line = 0; line < 12000; ++line) {
        log.write("INFO", "rotation-fixture line=" + std::to_string(line) + " " + filler);
        if (line % 200 == 0) Sleep(2);
    }
    log.write("INFO", "sanitize-fixture one\r\ntwo\tthree");
    log.stop();
    output("log-fixture-written\n"); return 0;
}
int printDiagnostics(const LaunchContext& launch) {
    wchar_t executable[32768]{}; GetModuleFileNameW(nullptr, executable, 32768);
    output("version " + std::string(HostVersion) + "\nexe " + logUtf8(executable) + "\nstate " + logUtf8(stateDirectory) +
           "\npersonal " + logUtf8(personalPath) + "\nlog " + logUtf8(launch.logDirectory + L"\\viet_keyboard.log") +
           "\nsettings " + logUtf8(settingsFile) + "\nhost " + hostStatusText() + "\n");
    return 0;
}
bool isPersonalCommand(const std::wstring& argument) {
    return argument == L"--learn" || argument == L"--protect-word" || argument == L"--forget-word" ||
        argument == L"--list-learned" || argument == L"--learning-on" || argument == L"--learning-off" ||
        argument == L"--audit-learned" || argument == L"--merge-personal";
}
// Edits the store directly under its file lock, then asks a running host to reload it.
int runPersonalCommand(const LaunchContext& launch) {
    const auto& argument = launch.argument;
    const auto& arguments = launch.arguments;
    LegacyImport legacy;
    if (!launch.personalOverride) legacy = importLegacyState(personalPath);
    if (!legacy.error.empty()) output("legacy-import-failed: " + legacy.error + "\n");
    try {
        PersonalStore store(personalPath);
        if (argument == L"--audit-learned") {
            // Without --apply this only reports. The words go to this console, never to the log.
            const bool apply = arguments.size() == 2 && arguments[1] == L"--apply";
            if (arguments.size() != 1 && !apply) throw std::runtime_error("Usage: --audit-learned [--apply]");
            PersonalAudit audit;
            std::string backup;
            if (apply) {
                if (fileExists(personalPath)) backup = logUtf8(store.backup());
                store.transact([&](PersonalData& data) { audit = auditPersonal(data); });
            } else { auto data = store.load(); audit = auditPersonal(data); }
            std::string report;
            for (const auto& pair : audit.demoted) report += "review\t" + personalUtf8(pair.first) + "\t" + personalUtf8(pair.second) + "\n";
            report += (apply ? "applied demoted=" : "would-demote=") + std::to_string(audit.demoted.size()) +
                      " dropped-reviews=" + std::to_string(audit.droppedReviews) + "\n";
            if (!backup.empty()) report += "backup " + backup + "\n";
            output(report);
            if (apply) if (HWND existing = FindWindowW(HostClass, nullptr)) PostMessageW(existing, PersonalReload, 0, 0);
            return 0;
        }
        if (argument == L"--merge-personal") {
            if (arguments.size() != 2) throw std::runtime_error("Usage: --merge-personal FILE");
            if (!fileExists(arguments[1])) throw std::runtime_error("File to merge was not found");
            const auto other = PersonalStore(arguments[1]).load();
            std::string backup;
            if (fileExists(personalPath)) backup = logUtf8(store.backup());
            auto merged = store.transact([&](PersonalData& data) { mergePersonal(data, other); });
            output("merged protect=" + std::to_string(merged.protectedWords.size()) + " replace=" + std::to_string(merged.replacements.size()) +
                   " review=" + std::to_string(merged.reviews.size()) + " dismiss=" + std::to_string(merged.dismissedReviews.size()) + "\n" +
                   (backup.empty() ? "" : "backup " + backup + "\n"));
            if (HWND existing = FindWindowW(HostClass, nullptr)) PostMessageW(existing, PersonalReload, 0, 0);
            return 0;
        }
        if (argument == L"--list-learned") {
            auto data = store.load(); output(encodePersonal(data)); return 0;
        }
        PersonalMutation mutation{PersonalOp::Learning};
        if (argument == L"--learn") {
            if (arguments.size() != 3) throw std::runtime_error("Usage: --learn SOURCE TARGET");
            mutation = {PersonalOp::Replace, personalWord(arguments[1]), personalWord(arguments[2], true)};
            if (composition.corrector.words.count(mutation.source) || composition.corrector.english.count(mutation.source))
                throw std::runtime_error("Keep valid dictionary/English words unchanged");
        } else if (argument == L"--protect-word" || argument == L"--forget-word") {
            if (arguments.size() != 2) throw std::runtime_error("Usage: --protect-word WORD / --forget-word WORD");
            mutation = {argument == L"--protect-word" ? PersonalOp::Protect : PersonalOp::Forget, personalWord(arguments[1])};
        } else mutation.learning = argument == L"--learning-on";
        store.update(mutation);
        if (HWND existing = FindWindowW(HostClass, nullptr)) PostMessageW(existing, PersonalReload, 0, 0);
        output("Saved personal dictionary locally\n"); return 0;
    } catch (const std::exception& error) { output(std::string("Personal dictionary: ") + error.what() + "\n"); return 30; }
}
int startIntegration() {
    HWND existing = FindWindowW(HostClass, nullptr); DWORD_PTR started = 0;
    if (!existing || !SendMessageTimeoutW(existing, IntegrationStart, 0, 0, SMTO_ABORTIFHUNG, 1000, &started) || !started) return 31;
    output("Started owned integration fixture\n"); return 0;
}
int runShortcutCommand(const std::wstring& argument) {
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    bool remove = argument == L"--uninstall";
    if (remove) {
        if (HWND existing = FindWindowW(HostClass, nullptr)) PostMessageW(existing, WM_CLOSE, 0, 0);
    }
    bool ok = shortcut(FOLDERID_Programs, remove);
    if (remove) ok = shortcut(FOLDERID_Startup, true) && ok;
    output(ok ? (remove ? "Removed Viet Keyboard by TD shortcuts\n" : "Installed Viet Keyboard by TD Start Menu shortcut\n") : "Shortcut operation failed\n");
    CoUninitialize(); return ok ? 0 : 20;
}
// --enable/--disable/--telex/--vni on the running host.
int changeRunningMode(const std::wstring& argument) {
    HWND existing = FindWindowW(HostClass, nullptr);
    if (!existing) { output("not-running\n"); return 1; }
    DWORD_PTR status{};
    if (!SendMessageTimeoutW(existing, StatusMessage, 0, 0, SMTO_ABORTIFHUNG, 1000, &status)) return 2;
    int command = argument == L"--telex" ? Telex : argument == L"--vni" ? Vni : Toggle;
    if ((command != Toggle || bool(status & StatusEnabled) != (argument == L"--enable")) && !PostMessageW(existing, WM_COMMAND, command, 0)) {
        output("cannot-change: host runs with higher privileges\n"); return 3;
    }
    return 0;
}
int quitOrStatus(const std::wstring& argument) {
    HWND existing = FindWindowW(HostClass, nullptr);
    if (!existing) { output("not-running\n"); return argument == L"--quit" ? 0 : 1; }
    if (argument == L"--quit") {
        // QuitRequest passes UIPI on this version; WM_CLOSE covers a host from an older build.
        const bool asked = PostMessageW(existing, QuitRequest, 0, 0) != 0;
        const bool closed = PostMessageW(existing, WM_CLOSE, 0, 0) != 0;
        if (asked || closed) return 0;
        output("cannot-quit: host runs with higher privileges; press Ctrl+Shift+F12\n"); return 3;
    }
    const auto status = hostStatusText();
    if (status == "no-answer") { output("no-answer: host runs with higher privileges or is not responding\n"); return 2; }
    output(status + "\n"); return 0;
}
// The exit code of a one-shot command, or nothing when the argument starts the host
// (no argument, --playground, --personal-dictionary, --test-only, --integration-test*).
std::optional<int> runCommand(const LaunchContext& launch) {
    const auto& argument = launch.argument;
    if (argument == L"--version") { output(std::string(HostVersion) + "\n"); return 0; }
    if (argument == L"--log-self-test") return runLogSelfTest(launch);
    if (argument == L"--diagnostics") return printDiagnostics(launch);
    if (isPersonalCommand(argument)) return runPersonalCommand(launch);
    if (argument == L"--self-test") return selfTest();
    if (argument == L"--benchmark-context") return benchmarkContext();
    if (argument == L"--benchmark-boundary") return benchmarkBoundary();
    if (argument == L"--inspect-focus") return inspectFocus();
    if (argument == L"--start-integration") return startIntegration();
    if (argument == L"--install" || argument == L"--uninstall") return runShortcutCommand(argument);
    if (argument == L"--enable" || argument == L"--disable" || argument == L"--telex" || argument == L"--vni")
        return changeRunningMode(argument);
    if (argument == L"--quit" || argument == L"--status") return quitOrStatus(argument);
    return std::nullopt;
}
}  // namespace
