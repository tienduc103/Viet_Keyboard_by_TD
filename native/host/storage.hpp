// SPDX-License-Identifier: GPL-2.0-or-later
// Per-user state directory, path overrides, one-time legacy import and settings persistence.
// Part of the VietGPT.exe translation unit: include only from windows_host.cpp,
// directly or through another native/host header. See native/host/README.md.
#pragma once
#include "state.hpp"
#include "platform.hpp"

namespace {
// Test/dev path overrides. An elevated host ignores them: its environment comes from
// HKCU\Environment, which a normal-privilege process can change.
std::wstring overrideValue(const wchar_t* name) {
    return hostIntegrity() >= SECURITY_MANDATORY_HIGH_RID ? std::wstring() : environmentValue(name);
}
// One per-user location: every copy of the exe and both privilege levels share one store.
std::wstring resolveStateDirectory() {
    auto configured = overrideValue(L"VIETGPT_STATE_DIR");
    if (!configured.empty()) return configured;
    PWSTR folder{}; std::wstring result;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &folder))) result = std::wstring(folder) + L"\\VietGPT";
    CoTaskMemFree(folder);
    return result.empty() ? moduleDirectory() + L"\\..\\state" : result;
}
struct LegacyImport { bool imported = false; PersonalAudit audit; std::string error; };
// First run after state moved out of the repo. The old files stay untouched as a backup.
LegacyImport importLegacyState(const std::wstring& personalFile) {
    LegacyImport result;
    CreateDirectoryW(stateDirectory.c_str(), nullptr);
    auto legacyDirectory = overrideValue(L"VIETGPT_LEGACY_STATE_DIR");
    if (legacyDirectory.empty()) legacyDirectory = moduleDirectory() + L"\\..\\state";
    const auto legacyPersonal = legacyDirectory + L"\\personal.tsv", legacySettings = legacyDirectory + L"\\windows.ini";
    if (!fileExists(settingsFile) && fileExists(legacySettings)) CopyFileW(legacySettings.c_str(), settingsFile.c_str(), TRUE);
    if (fileExists(personalFile) || !fileExists(legacyPersonal)) return result;
    try {
        auto imported = PersonalStore(legacyPersonal).load();
        result.audit = auditPersonal(imported);
        PersonalStore(personalFile).transact([&](PersonalData& data) { data = imported; });
        result.imported = true;
    } catch (const std::exception& error) { result.error = error.what(); }
    return result;
}
void saveSettings() {
    // %LOCALAPPDATA%\VietGPT is controlled by normal-privilege processes; a junction there
    // would turn an elevated write into a write anywhere. The elevated host keeps settings in RAM.
    if (elevatedHost) return;
    WritePrivateProfileStringW(L"VietGPT", L"enabled", enabled ? L"1" : L"0", settingsFile.c_str());
    WritePrivateProfileStringW(L"VietGPT", L"method", method ? L"vni" : L"telex", settingsFile.c_str());
    WritePrivateProfileStringW(L"VietGPT", L"autocorrect", composition.automatic ? L"1" : L"0", settingsFile.c_str());
}
// User settings. Harness runs keep the defaults and never read or write them.
void loadSettings() {
    logDetail = GetPrivateProfileIntW(L"VietGPT", L"log_detail", 0, settingsFile.c_str()) != 0;
    enabled = GetPrivateProfileIntW(L"VietGPT", L"enabled", 1, settingsFile.c_str()) != 0;
    composition.automatic = GetPrivateProfileIntW(L"VietGPT", L"autocorrect", 1, settingsFile.c_str()) != 0;
    wchar_t mode[20]{}; GetPrivateProfileStringW(L"VietGPT", L"method", L"telex", mode, 20, settingsFile.c_str());
    method = wcscmp(mode, L"vni") == 0;
}
}  // namespace
