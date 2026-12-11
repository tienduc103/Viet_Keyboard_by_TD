// SPDX-License-Identifier: GPL-2.0-or-later
// Resident host lifecycle: single instance, startup in a fixed order, message loop, shutdown.
// Part of the VietKeyboard.exe translation unit: include only from windows_host.cpp,
// directly or through another native/host header. See native/host/README.md.
#pragma once
#include "launch.hpp"
#include "host_window.hpp"
#include "accessibility_worker.hpp"
#include <optional>

namespace {
// Each step returns an exit code when the host must stop there, as the original
// single wWinMain did. Steps run on the UI thread that later owns the hooks.

std::optional<int> acquireHostMutex(const std::wstring& argument, HANDLE& mutex) {
    mutex = CreateMutexW(nullptr, TRUE, L"Local\\VietKeyboard.Windows.Input.0.2");
    const DWORD mutexError = GetLastError();
    if (!mutex && mutexError == ERROR_ACCESS_DENIED) {
        // A host started as administrator owns the mutex. Without this check the second
        // process ran on and failed later with a misleading "hotkey in use" message.
        constexpr wchar_t message[] = L"Viet Keyboard by TD đang chạy với quyền quản trị (thường do launcher XArena).\nThoát bản đó bằng Ctrl+Shift+F12 rồi mở lại nếu muốn chạy quyền thường.";
        if (argument.empty() || argument == L"--playground" || argument == L"--personal-dictionary")
            MessageBoxW(nullptr, message, L"Viet Keyboard by TD", MB_ICONINFORMATION);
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
    return std::nullopt;
}
std::optional<int> selectRunMode(const LaunchContext& launch) {
    const auto& argument = launch.argument;
    integrationLearningTest = argument == L"--integration-test-learning";
    integrationPersonalFocusTest = argument == L"--integration-test-personal-focus";
    integrationTest = argument == L"--integration-test" || integrationLearningTest;
    testOnly = argument == L"--test-only" || integrationTest || integrationPersonalFocusTest;
    if (integrationLearningTest || integrationPersonalFocusTest) {
        wchar_t absolute[32768]{}, cache[32768]{};
        GetFullPathNameW(personalPath.c_str(), 32768, absolute, nullptr);
        GetFullPathNameW((moduleDirectory() + L"\\..\\.cache\\").c_str(), 32768, cache, nullptr);
        if (!launch.personalOverride || lower(absolute).find(lower(cache)) != 0) { output("Personal harness requires a VIETKB_PERSONAL_FILE inside repo .cache\n"); return 31; }
        personalPath = absolute;
    }
    return std::nullopt;
}
LegacyImport prepareStateDirectory(const LaunchContext& launch) {
    CreateDirectoryW(stateDirectory.c_str(), nullptr);
    // Elevated: read the per-user state, never write it. The folder belongs to the normal-privilege
    // user, so a planted junction would redirect log rotation, .tmp files or settings anywhere.
    elevatedHost = hostIntegrity() >= SECURITY_MANDATORY_HIGH_RID;
    LegacyImport legacy;
    if (!testOnly && !launch.personalOverride && !elevatedHost) legacy = importLegacyState(personalPath);
    return legacy;
}
void startActivityLog(const LaunchContext& launch) {
    // Tests log only into a directory they own, so they cannot mix with the user's log.
    const bool loggingAllowed = !elevatedHost &&
        (testOnly ? !overrideValue(L"VIETKB_STATE_DIR").empty()
                  : settingInt(L"logging", 1) != 0);
    if (loggingAllowed) {
        activityLog.start(launch.logDirectory);
        installCrashLog(activityLog.path());
    }
}
void logHostStart(const LegacyImport& legacy) {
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
}
void loadPersonalStore() {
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
    learningRestartFixture = integrationLearningTest && personalData.protectedWords.count(L"tôii") && personalData.replacements.count(L"bizt");
}
std::optional<int> registerWindowClasses() {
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
    return std::nullopt;
}
std::optional<int> createHostWindow() {
    hostWindow = CreateWindowExW(WS_EX_TOOLWINDOW, HostClass, L"Viet Keyboard by TD", WS_POPUP, 0,0,0,0, nullptr,nullptr,instance,nullptr);
    if (!hostWindow) { output("CreateWindow failed: " + std::to_string(GetLastError()) + "\n"); return 13; }
    // UIPI otherwise blocks these for a host started as administrator: status and quit from a
    // normal-privilege CLI, and the taskbar's request to re-add the icon after Explorer restarts.
    for (UINT allowed : {StatusMessage, QuitRequest, RegisterWindowMessageW(L"TaskbarCreated")})
        ChangeWindowMessageFilterEx(hostWindow, allowed, MSGFLT_ALLOW, nullptr);
    return std::nullopt;
}
void createTrayIcon() {
    uiFont = CreateFontW(-18,0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,DEFAULT_QUALITY,DEFAULT_PITCH,L"Segoe UI");
    vietnameseIcon = makeIcon(L'V', RGB(239,108,0));
    englishIcon = makeIcon(L'E', RGB(46,125,50));
    tray.cbSize = sizeof(tray); tray.hWnd = hostWindow; tray.uID = 1;
    tray.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP; tray.uCallbackMessage = TrayMessage;
    tray.hIcon = vietnameseIcon; wcscpy_s(tray.szTip, L"Viet Keyboard by TD");
    Shell_NotifyIconW(NIM_ADD, &tray); updateTray();
}
void startPersonalWorker() {
    personalWorker.start(personalPath, hostWindow, PersonalUpdated, personalData, elevatedHost);
    if (personalError.empty()) personalWorker.submit({PersonalOp::Ensure});
    SetTimer(hostWindow, PersonalReloadTimer, 2000, nullptr);
}
std::optional<int> installHooks() {
    lastHookTick.store(GetTickCount());
    keyboardHook = SetWindowsHookExW(WH_KEYBOARD_LL, keyboard, instance, 0);
    mouseHook = SetWindowsHookExW(WH_MOUSE_LL, mouse, instance, 0);
    focusHook = SetWinEventHook(EVENT_OBJECT_FOCUS, EVENT_OBJECT_FOCUS, nullptr, focusChanged, 0,0,WINEVENT_OUTOFCONTEXT);
    foregroundHook = SetWinEventHook(EVENT_SYSTEM_FOREGROUND, EVENT_SYSTEM_FOREGROUND, nullptr, focusChanged, 0,0,WINEVENT_OUTOFCONTEXT);
    if (!keyboardHook || !mouseHook || !focusHook || !foregroundHook) {
        activityLog.write("ERROR", "hook.install_failed error=" + std::to_string(GetLastError()));
        activityLog.stop();
        Shell_NotifyIconW(NIM_DELETE, &tray);
        MessageBoxW(nullptr, L"Không khởi tạo được hook Windows. Viet Keyboard by TD sẽ thoát.", L"Viet Keyboard by TD", MB_ICONERROR); return 2;
    }
    return std::nullopt;
}
void registerHotkeys() {
    if (!RegisterHotKey(hostWindow, ToggleHotkey, MOD_CONTROL | MOD_SHIFT | MOD_NOREPEAT, VK_SPACE) ||
        !RegisterHotKey(hostWindow, QuitHotkey, MOD_CONTROL | MOD_SHIFT | MOD_NOREPEAT, VK_F12)) {
        // Typing still works and the tray menu still toggles, so this is not worth quitting for.
        activityLog.write("ERROR", "hotkey.register_failed error=" + std::to_string(GetLastError()));
        showTrayWarning(L"Viet Keyboard by TD: phím tắt đang bị chiếm",
                        L"Ứng dụng khác đang dùng phím tắt của Viet Keyboard by TD. Bộ gõ vẫn chạy; bật/tắt bằng menu ở khay hệ thống.");
    }
}
// Without it the worker simply keeps its idle poll while locked.
bool registerSessionNotification() {
    return WTSRegisterSessionNotification(hostWindow, NOTIFY_FOR_THIS_SESSION) != FALSE;
}
void startAccessibilityWorker() {
    workerWake = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    std::thread(accessibilityWorker).detach();
}
std::optional<int> openStartupWindows(const LaunchContext& launch) {
    const auto& argument = launch.argument;
    if (testOnly || argument == L"--playground") openPlayground();
    if (argument == L"--personal-dictionary" || integrationPersonalFocusTest) openPersonalWindow();
    if (testOnly && !integrationPersonalFocusTest && !testWindow) { output("Test CreateWindow failed: " + std::to_string(GetLastError()) + "\n"); return 14; }
    if (integrationPersonalFocusTest) SetTimer(hostWindow, PersonalFocusTimer, 100, nullptr);
    if (integrationTest && std::find(launch.arguments.begin(), launch.arguments.end(), L"--wait-start") == launch.arguments.end())
        SetTimer(hostWindow, IntegrationTimer, 500, nullptr);
    return std::nullopt;
}
WPARAM runMessageLoop() {
    MSG message;
    while (GetMessageW(&message, nullptr, 0, 0) > 0) {
        // Gives the manager window Tab/Shift+Tab between its controls.
        if (personalWindow && IsDialogMessageW(personalWindow, &message)) continue;
        TranslateMessage(&message); DispatchMessageW(&message);
    }
    return message.wParam;
}
void shutdownHost(HANDLE mutex, bool sessionNotify) {
    workerRunning.store(false);
    if (workerWake) SetEvent(workerWake);
    if (sessionNotify) WTSUnRegisterSessionNotification(hostWindow);
    UnhookWindowsHookEx(keyboardHook); UnhookWindowsHookEx(mouseHook);
    if (personalStoreEnabled()) {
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
}
int runHost(const LaunchContext& launch) {
    HANDLE mutex{};
    if (auto exit = acquireHostMutex(launch.argument, mutex)) return *exit;
    if (auto exit = selectRunMode(launch)) return *exit;
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    const LegacyImport legacy = prepareStateDirectory(launch);
    startActivityLog(launch);
    logHostStart(legacy);
    if (!testOnly) loadSettings();
    if (personalStoreEnabled()) loadPersonalStore();
    composition.engine.configure(method);
    composition.deferReview = true; // Candidate search runs after the hook callback returns.
    if (auto exit = registerWindowClasses()) return *exit;
    if (auto exit = createHostWindow()) return *exit;
    // Input stalls for the whole desktop if this thread is starved while it owns the hook.
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_ABOVE_NORMAL);
    createTrayIcon();
    if (personalStoreEnabled()) startPersonalWorker();
    if (auto exit = installHooks()) return *exit;
    registerHotkeys();
    logMode();
    SetTimer(hostWindow, WatchdogTimer, WatchdogMs, nullptr);
    const bool sessionNotify = registerSessionNotification();
    startAccessibilityWorker();
    if (auto exit = openStartupWindows(launch)) return *exit;
    const WPARAM exitCode = runMessageLoop();
    shutdownHost(mutex, sessionNotify);
    // UIA providers may be hung. Do not wait for a cross-process COM thread.
    ExitProcess(UINT(exitCode));
}
}  // namespace
