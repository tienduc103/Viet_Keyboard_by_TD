// SPDX-License-Identifier: GPL-2.0-or-later
// Portable Windows input host. Bounded self-typed context stays only in RAM.
#include "host/prelude.hpp"
#include "host/constants.hpp"
#include "host/state.hpp"
#include "host/platform.hpp"
#include "host/storage.hpp"
#include "host/learning.hpp"
#include "host/focus_permit.hpp"
#include "host/uia_metadata.hpp"
#include "host/focus_inspector.hpp"
#include "host/accessibility_worker.hpp"
#include "host/tray.hpp"
#include "host/text_injection.hpp"
#include "host/keyboard_hook.hpp"
#include "host/telemetry.hpp"
#include "host/shell_shortcuts.hpp"
#include "host/playground_window.hpp"
#include "host/personal_window.hpp"
#include "host/integration_harness.hpp"
#include "host/host_window.hpp"
#include "host/self_test.hpp"

int WINAPI wWinMain(HINSTANCE app, HINSTANCE, PWSTR, int) {
    instance = app;
    QueryPerformanceFrequency(&qpcFrequency);
    int argc{}; LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    std::vector<std::wstring> arguments;
    for (int i = 1; i < argc; ++i) arguments.emplace_back(argv[i]);
    std::wstring argument = arguments.empty() ? L"" : arguments[0]; LocalFree(argv);
    wchar_t personalOverride[32768]{};
    DWORD overrideSize = hostIntegrity() >= SECURITY_MANDATORY_HIGH_RID ? 0 :
        GetEnvironmentVariableW(L"VIETGPT_PERSONAL_FILE", personalOverride, 32768);
    if (overrideSize >= 32768) { output("Personal path is too long\n"); return 30; }
    stateDirectory = resolveStateDirectory();
    settingsFile = stateDirectory + L"\\windows.ini";
    personalPath = overrideSize ? personalOverride : stateDirectory + L"\\personal.tsv";
    const std::wstring logDirectory = stateDirectory + L"\\logs";
    const auto hostStatusText = [] {
        HWND existing = FindWindowW(HostClass, nullptr);
        if (!existing) return std::string("not-running");
        DWORD_PTR value{};
        if (!SendMessageTimeoutW(existing, StatusMessage, 0, 0, SMTO_ABORTIFHUNG, 1000, &value)) return std::string("no-answer");
        return std::string("running ") + ((value & StatusEnabled) ? "enabled " : "english ") +
               ((value & StatusVni) ? "vni " : "telex ") + ((value & StatusAutoCorrect) ? "autocorrect " : "no-autocorrect ") +
               ((value & StatusHookReady) ? "hook-ready " : "hook-failed ") +
               ((value & StatusLearning) ? "learning-on" : "learning-off") + ((value & StatusElevated) ? " elevated" : "");
    };
    if (argument == L"--version") { output(std::string(HostVersion) + "\n"); return 0; }
    if (argument == L"--log-self-test") {
        // Exercises rotation and line sanitizing on a directory owned by the test.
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
    if (argument == L"--diagnostics") {
        wchar_t executable[32768]{}; GetModuleFileNameW(nullptr, executable, 32768);
        output("version " + std::string(HostVersion) + "\nexe " + logUtf8(executable) + "\nstate " + logUtf8(stateDirectory) +
               "\npersonal " + logUtf8(personalPath) + "\nlog " + logUtf8(logDirectory + L"\\vietgpt.log") +
               "\nsettings " + logUtf8(settingsFile) + "\nhost " + hostStatusText() + "\n");
        return 0;
    }
    const bool personalCommand = argument == L"--learn" || argument == L"--protect-word" || argument == L"--forget-word" ||
        argument == L"--list-learned" || argument == L"--learning-on" || argument == L"--learning-off" ||
        argument == L"--audit-learned" || argument == L"--merge-personal";
    if (personalCommand) {
        LegacyImport legacy;
        if (!overrideSize) legacy = importLegacyState(personalPath);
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
    if (argument == L"--self-test") return selfTest();
    if (argument == L"--benchmark-context") return benchmarkContext();
    if (argument == L"--inspect-focus") return inspectFocus();
    if (argument == L"--start-integration") {
        HWND existing = FindWindowW(HostClass, nullptr); DWORD_PTR started = 0;
        if (!existing || !SendMessageTimeoutW(existing, IntegrationStart, 0, 0, SMTO_ABORTIFHUNG, 1000, &started) || !started) return 31;
        output("Started owned integration fixture\n"); return 0;
    }
    if (argument == L"--install" || argument == L"--uninstall") {
        CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
        bool remove = argument == L"--uninstall";
        if (remove) {
            if (HWND existing = FindWindowW(HostClass, nullptr)) PostMessageW(existing, WM_CLOSE, 0, 0);
        }
        bool ok = shortcut(FOLDERID_Programs, remove);
        if (remove) ok = shortcut(FOLDERID_Startup, true) && ok;
        output(ok ? (remove ? "Removed VietGPT shortcuts\n" : "Installed VietGPT Start Menu shortcut\n") : "Shortcut operation failed\n");
        CoUninitialize(); return ok ? 0 : 20;
    }
    if (argument == L"--enable" || argument == L"--disable" || argument == L"--telex" || argument == L"--vni") {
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
    if (argument == L"--quit" || argument == L"--status") {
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
    HANDLE mutex = CreateMutexW(nullptr, TRUE, L"Local\\VietGPT.Windows.Input.0.2");
    const DWORD mutexError = GetLastError();
    if (!mutex && mutexError == ERROR_ACCESS_DENIED) {
        // A host started as administrator owns the mutex. Without this check the second
        // process ran on and failed later with a misleading "hotkey in use" message.
        constexpr wchar_t message[] = L"VietGPT đang chạy với quyền quản trị (thường do launcher XArena).\nThoát bản đó bằng Ctrl+Shift+F12 rồi mở lại nếu muốn chạy quyền thường.";
        if (argument.empty() || argument == L"--playground" || argument == L"--personal-dictionary")
            MessageBoxW(nullptr, message, L"Bàn phím VietGPT", MB_ICONINFORMATION);
        else output("already-running-elevated\n");
        return 4;
    }
    if (mutexError == ERROR_ALREADY_EXISTS) {
        HWND existing = FindWindowW(HostClass, nullptr);
        if (argument == L"--playground") PostMessageW(existing, WM_COMMAND, Playground, 0);
        if (argument == L"--personal-dictionary") PostMessageW(existing, WM_COMMAND, PersonalManager, 0);
        CloseHandle(mutex);
        // A harness that never ran must not look like one that passed.
        if (argument == L"--test-only" || argument.rfind(L"--integration-test", 0) == 0) { output("already-running\n"); return 5; }
        return 0;
    }
    integrationLearningTest = argument == L"--integration-test-learning";
    integrationPersonalFocusTest = argument == L"--integration-test-personal-focus";
    integrationTest = argument == L"--integration-test" || integrationLearningTest;
    testOnly = argument == L"--test-only" || integrationTest || integrationPersonalFocusTest;
    if (integrationLearningTest || integrationPersonalFocusTest) {
        wchar_t absolute[32768]{}, cache[32768]{};
        GetFullPathNameW(personalPath.c_str(), 32768, absolute, nullptr);
        GetFullPathNameW((moduleDirectory() + L"\\..\\.cache\\").c_str(), 32768, cache, nullptr);
        if (!overrideSize || lower(absolute).find(lower(cache)) != 0) { output("Personal harness requires a VIETGPT_PERSONAL_FILE inside repo .cache\n"); return 31; }
        personalPath = absolute;
    }
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    CreateDirectoryW(stateDirectory.c_str(), nullptr);
    // Elevated: read the per-user state, never write it. The folder belongs to the normal-privilege
    // user, so a planted junction would redirect log rotation, .tmp files or settings anywhere.
    elevatedHost = hostIntegrity() >= SECURITY_MANDATORY_HIGH_RID;
    LegacyImport legacy;
    if (!testOnly && !overrideSize && !elevatedHost) legacy = importLegacyState(personalPath);
    // Tests log only into a directory they own, so they cannot mix with the user's log.
    const bool loggingAllowed = !elevatedHost &&
        (testOnly ? !overrideValue(L"VIETGPT_STATE_DIR").empty()
                  : GetPrivateProfileIntW(L"VietGPT", L"logging", 1, settingsFile.c_str()) != 0);
    if (loggingAllowed) {
        activityLog.start(logDirectory);
        installCrashLog(activityLog.path());
    }
    {
        wchar_t executable[32768]{}; GetModuleFileNameW(nullptr, executable, 32768);
        WIN32_FILE_ATTRIBUTE_DATA info{};
        GetFileAttributesExW(executable, GetFileExInfoStandard, &info);
        activityLog.write("INFO", std::string("host.start version=") + HostVersion + " test=" + (testOnly ? "1" : "0") +
                                  " elevated=" + (elevatedHost ? "1" : "0") + " exe=\"" + logUtf8(executable) + "\" exe_size=" +
                                  std::to_string(info.nFileSizeLow) + " state=\"" + logUtf8(stateDirectory) + "\"");
    }
    if (legacy.imported)
        activityLog.write("INFO", "personal.imported demoted=" + std::to_string(legacy.audit.demoted.size()) +
                                  " dropped_reviews=" + std::to_string(legacy.audit.droppedReviews));
    if (!legacy.error.empty()) activityLog.write("ERROR", "personal.import_failed message=\"" + legacy.error + "\"");
    if (!testOnly) {
        logDetail = GetPrivateProfileIntW(L"VietGPT", L"log_detail", 0, settingsFile.c_str()) != 0;
        enabled = GetPrivateProfileIntW(L"VietGPT", L"enabled", 1, settingsFile.c_str()) != 0;
        composition.automatic = GetPrivateProfileIntW(L"VietGPT", L"autocorrect", 1, settingsFile.c_str()) != 0;
        wchar_t mode[20]{}; GetPrivateProfileStringW(L"VietGPT", L"method", L"telex", mode, 20, settingsFile.c_str());
        method = wcscmp(mode, L"vni") == 0;
    }
    if (!testOnly || integrationLearningTest || integrationPersonalFocusTest) {
        try {
            applyPersonal(PersonalStore(personalPath).load());
            activityLog.write("INFO", "personal.loaded protect=" + std::to_string(personalData.protectedWords.size()) +
                                      " replace=" + std::to_string(personalData.replacements.size()) +
                                      " review=" + std::to_string(personalData.reviews.size()) +
                                      " dismiss=" + std::to_string(personalData.dismissedReviews.size()));
        } catch (const std::exception& error) {
            personalData.learning = false; personalError = utf8(error.what(), int(strlen(error.what())));
            activityLog.write("ERROR", std::string("personal.load_failed message=\"") + error.what() + "\"");
        }
        learningRestartFixture = integrationLearningTest && personalData.protectedWords.count(L"t\u00f4ii") && personalData.replacements.count(L"bizt");
    }
    composition.engine.configure(method);
    WNDCLASSW host{}; host.lpfnWndProc = hostProcedure; host.hInstance = instance; host.lpszClassName = HostClass;
    if (!RegisterClassW(&host)) { output("RegisterClass failed: " + std::to_string(GetLastError()) + "\n"); return 11; }
    WNDCLASSW playground{}; playground.lpfnWndProc = testProcedure; playground.hInstance = instance;
    playground.lpszClassName = TestClass; playground.hCursor = LoadCursorW(nullptr, IDC_IBEAM);
    playground.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1);
    if (!RegisterClassW(&playground)) { output("Test RegisterClass failed: " + std::to_string(GetLastError()) + "\n"); return 12; }
    WNDCLASSW personalClass{}; personalClass.lpfnWndProc = personalProcedure; personalClass.hInstance = instance;
    personalClass.lpszClassName = PersonalClass; personalClass.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    personalClass.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1);
    if (!RegisterClassW(&personalClass)) { output("Personal window registration failed\n"); return 12; }
    hostWindow = CreateWindowExW(WS_EX_TOOLWINDOW, HostClass, L"Bàn phím VietGPT", WS_POPUP, 0,0,0,0, nullptr,nullptr,instance,nullptr);
    if (!hostWindow) { output("CreateWindow failed: " + std::to_string(GetLastError()) + "\n"); return 13; }
    // UIPI otherwise blocks these for a host started as administrator: status and quit from a
    // normal-privilege CLI, and the taskbar's request to re-add the icon after Explorer restarts.
    for (UINT allowed : {StatusMessage, QuitRequest, RegisterWindowMessageW(L"TaskbarCreated")})
        ChangeWindowMessageFilterEx(hostWindow, allowed, MSGFLT_ALLOW, nullptr);
    // Input stalls for the whole desktop if this thread is starved while it owns the hook.
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_ABOVE_NORMAL);
    uiFont = CreateFontW(-18,0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,DEFAULT_QUALITY,DEFAULT_PITCH,L"Segoe UI");
    vietnameseIcon = makeIcon(L'V', RGB(239,108,0));
    englishIcon = makeIcon(L'E', RGB(46,125,50));
    tray.cbSize = sizeof(tray); tray.hWnd = hostWindow; tray.uID = 1;
    tray.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP; tray.uCallbackMessage = TrayMessage;
    tray.hIcon = vietnameseIcon; wcscpy_s(tray.szTip, L"Bàn phím VietGPT");
    Shell_NotifyIconW(NIM_ADD, &tray); updateTray();
    if (!testOnly || integrationLearningTest || integrationPersonalFocusTest) {
        personalWorker.start(personalPath, hostWindow, PersonalUpdated, personalData, elevatedHost);
        if (personalError.empty()) personalWorker.submit({PersonalOp::Ensure});
        SetTimer(hostWindow, PersonalReloadTimer, 2000, nullptr);
    }
    lastHookTick.store(GetTickCount());
    keyboardHook = SetWindowsHookExW(WH_KEYBOARD_LL, keyboard, instance, 0);
    mouseHook = SetWindowsHookExW(WH_MOUSE_LL, mouse, instance, 0);
    focusHook = SetWinEventHook(EVENT_OBJECT_FOCUS, EVENT_OBJECT_FOCUS, nullptr, focusChanged, 0,0,WINEVENT_OUTOFCONTEXT);
    foregroundHook = SetWinEventHook(EVENT_SYSTEM_FOREGROUND, EVENT_SYSTEM_FOREGROUND, nullptr, focusChanged, 0,0,WINEVENT_OUTOFCONTEXT);
    if (!keyboardHook || !mouseHook || !focusHook || !foregroundHook) {
        activityLog.write("ERROR", "hook.install_failed error=" + std::to_string(GetLastError()));
        activityLog.stop();
        Shell_NotifyIconW(NIM_DELETE, &tray);
        MessageBoxW(nullptr, L"Không khởi tạo được hook Windows. VietGPT sẽ thoát.", L"Bàn phím VietGPT", MB_ICONERROR); return 2;
    }
    if (!RegisterHotKey(hostWindow, ToggleHotkey, MOD_CONTROL | MOD_SHIFT | MOD_NOREPEAT, VK_SPACE) ||
        !RegisterHotKey(hostWindow, QuitHotkey, MOD_CONTROL | MOD_SHIFT | MOD_NOREPEAT, VK_F12)) {
        // Typing still works and the tray menu still toggles, so this is not worth quitting for.
        activityLog.write("ERROR", "hotkey.register_failed error=" + std::to_string(GetLastError()));
        tray.uFlags |= NIF_INFO;
        wcscpy_s(tray.szInfoTitle, L"VietGPT: phím tắt đang bị chiếm");
        wcscpy_s(tray.szInfo, L"Ứng dụng khác đang dùng phím tắt của VietGPT. Bộ gõ vẫn chạy; bật/tắt bằng menu ở khay hệ thống.");
        tray.dwInfoFlags = NIIF_WARNING; Shell_NotifyIconW(NIM_MODIFY, &tray);
        tray.uFlags &= ~NIF_INFO;
    }
    logMode();
    SetTimer(hostWindow, WatchdogTimer, WatchdogMs, nullptr);
    // Without it the worker simply keeps its idle poll while locked.
    const bool sessionNotify = WTSRegisterSessionNotification(hostWindow, NOTIFY_FOR_THIS_SESSION) != FALSE;
    workerWake = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    std::thread(accessibilityWorker).detach();
    if (testOnly || argument == L"--playground") openPlayground();
    if (argument == L"--personal-dictionary" || integrationPersonalFocusTest) openPersonalWindow();
    if (testOnly && !integrationPersonalFocusTest && !testWindow) { output("Test CreateWindow failed: " + std::to_string(GetLastError()) + "\n"); return 14; }
    if (integrationPersonalFocusTest) SetTimer(hostWindow, PersonalFocusTimer, 100, nullptr);
    if (integrationTest && std::find(arguments.begin(), arguments.end(), L"--wait-start") == arguments.end()) SetTimer(hostWindow, IntegrationTimer, 500, nullptr);
    MSG message;
    while (GetMessageW(&message, nullptr, 0, 0) > 0) {
        // Gives the manager window Tab/Shift+Tab between its controls.
        if (personalWindow && IsDialogMessageW(personalWindow, &message)) continue;
        TranslateMessage(&message); DispatchMessageW(&message);
    }
    workerRunning.store(false);
    if (workerWake) SetEvent(workerWake);
    if (sessionNotify) WTSUnRegisterSessionNotification(hostWindow);
    UnhookWindowsHookEx(keyboardHook); UnhookWindowsHookEx(mouseHook);
    if (!testOnly || integrationLearningTest || integrationPersonalFocusTest) {
        while (!pendingLearning.empty()) { personalWorker.submit(std::move(pendingLearning.front())); pendingLearning.pop_front(); }
        personalWorker.stop(); // Flush choices outside the hook before exiting.
    }
    UnhookWinEvent(focusHook); UnhookWinEvent(foregroundHook);
    UnregisterHotKey(hostWindow, ToggleHotkey); UnregisterHotKey(hostWindow, QuitHotkey);
    Shell_NotifyIconW(NIM_DELETE, &tray);
    if (testWindow) DestroyWindow(testWindow);
    if (personalWindow) DestroyWindow(personalWindow);
    DestroyIcon(vietnameseIcon); DestroyIcon(englishIcon); DeleteObject(uiFont);
    composition.reset(); CloseHandle(mutex); CoUninitialize();
    logStats("exit");
    activityLog.write("INFO", "host.stop");
    activityLog.stop();
    // UIA providers may be hung. Do not wait for a cross-process COM thread.
    ExitProcess(UINT(message.wParam));
}
