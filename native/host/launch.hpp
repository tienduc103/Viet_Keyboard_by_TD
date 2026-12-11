// SPDX-License-Identifier: GPL-2.0-or-later
// Launch context: command-line arguments and the per-user paths every mode needs.
// Part of the VietKeyboard.exe translation unit: include only from windows_host.cpp,
// directly or through another native/host header. See native/host/README.md.
#pragma once
#include "storage.hpp"

namespace {
struct LaunchContext {
    std::vector<std::wstring> arguments;  // After the executable name.
    std::wstring argument;                // First argument; empty for a normal start.
    bool personalOverride = false;        // VIETKB_PERSONAL_FILE names the personal store.
    std::wstring logDirectory;
};
std::vector<std::wstring> commandLineArguments() {
    int argc{}; LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    std::vector<std::wstring> arguments;
    for (int i = 1; i < argc; ++i) arguments.emplace_back(argv[i]);
    LocalFree(argv);
    return arguments;
}
// Fills stateDirectory, settingsFile and personalPath. False when the override is too long.
bool resolveLaunchPaths(LaunchContext& launch) {
    wchar_t personalOverride[32768]{};
    // An elevated host ignores the override: its environment is writable from normal privilege.
    DWORD overrideSize = hostIntegrity() >= SECURITY_MANDATORY_HIGH_RID ? 0 :
        GetEnvironmentVariableW(L"VIETKB_PERSONAL_FILE", personalOverride, 32768);
    if (overrideSize >= 32768) return false;
    stateDirectory = resolveStateDirectory();
    settingsFile = stateDirectory + L"\\windows.ini";
    personalPath = overrideSize ? personalOverride : stateDirectory + L"\\personal.tsv";
    launch.personalOverride = overrideSize != 0;
    launch.logDirectory = stateDirectory + L"\\logs";
    return true;
}
}  // namespace
