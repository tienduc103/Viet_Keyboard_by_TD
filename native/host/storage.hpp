// SPDX-License-Identifier: GPL-2.0-or-later
// Per-user state directory, path overrides, one-time legacy import and settings persistence.
// Part of the VietKeyboard.exe translation unit: include only from windows_host.cpp,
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
    auto configured = overrideValue(L"VIETKB_STATE_DIR");
    if (!configured.empty()) return configured;
    PWSTR folder{}; std::wstring result;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &folder))) result = std::wstring(folder) + L"\\VietKeyboard";
    CoTaskMemFree(folder);
    return result.empty() ? moduleDirectory() + L"\\..\\state" : result;
}
// Store of the builds released as "VietGPT", before the rename to Viet Keyboard by TD.
// Only the real per-user location imports from it: a test state directory never does.
std::wstring renamedStateDirectory() {
    if (!overrideValue(L"VIETKB_STATE_DIR").empty()) return {};
    PWSTR folder{}; std::wstring result;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &folder))) result = std::wstring(folder) + L"\\VietGPT";
    CoTaskMemFree(folder);
    return result;
}
struct LegacyImport { bool imported = false; PersonalAudit audit; std::string error; };
// First run after state moved out of the repo. The old files stay untouched as a backup.
LegacyImport importLegacyState(const std::wstring& personalFile) {
    LegacyImport result;
    CreateDirectoryW(stateDirectory.c_str(), nullptr);
    auto legacyDirectory = overrideValue(L"VIETKB_LEGACY_STATE_DIR");
    if (legacyDirectory.empty()) {
        auto renamed = renamedStateDirectory();
        legacyDirectory = !renamed.empty() && (fileExists(renamed + L"\\personal.tsv") || fileExists(renamed + L"\\windows.ini"))
            ? renamed : moduleDirectory() + L"\\..\\state";
    }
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
    // %LOCALAPPDATA%\VietKeyboard is controlled by normal-privilege processes; a junction there
    // would turn an elevated write into a write anywhere. The elevated host keeps settings in RAM.
    if (elevatedHost) return;
    WritePrivateProfileStringW(L"VietKeyboard", L"enabled", enabled ? L"1" : L"0", settingsFile.c_str());
    WritePrivateProfileStringW(L"VietKeyboard", L"method", method ? L"vni" : L"telex", settingsFile.c_str());
    WritePrivateProfileStringW(L"VietKeyboard", L"autocorrect", composition.automatic ? L"1" : L"0", settingsFile.c_str());
}
// A setting from [VietKeyboard], else from the pre-rename [VietGPT] section of an imported file.
int settingInt(const wchar_t* key, int fallback) {
    return GetPrivateProfileIntW(L"VietKeyboard", key, GetPrivateProfileIntW(L"VietGPT", key, fallback, settingsFile.c_str()),
                                 settingsFile.c_str());
}
// User settings. Harness runs keep the defaults and never read or write them.
void loadSettings() {
    logDetail = settingInt(L"log_detail", 0) != 0;
    enabled = settingInt(L"enabled", 1) != 0;
    composition.automatic = settingInt(L"autocorrect", 1) != 0;
    wchar_t legacy[20]{}, mode[20]{};
    GetPrivateProfileStringW(L"VietGPT", L"method", L"telex", legacy, 20, settingsFile.c_str());
    GetPrivateProfileStringW(L"VietKeyboard", L"method", legacy, mode, 20, settingsFile.c_str());
    method = wcscmp(mode, L"vni") == 0;
}
}  // namespace
