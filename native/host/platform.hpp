// SPDX-License-Identifier: GPL-2.0-or-later
// Win32 helpers without host state: console output, paths, process trust, password fields.
// Part of the VietKeyboard.exe translation unit: include only from windows_host.cpp,
// directly or through another native/host header. See native/host/README.md.
#pragma once
#include "prelude.hpp"

namespace {
void output(const std::string& text) {
    DWORD written = 0;
    HANDLE handle = GetStdHandle(STD_OUTPUT_HANDLE);
    if (handle && handle != INVALID_HANDLE_VALUE) WriteFile(handle, text.data(), DWORD(text.size()), &written, nullptr);
}

std::wstring moduleDirectory() {
    wchar_t path[32768];
    DWORD length = GetModuleFileNameW(nullptr, path, 32768);
    std::wstring result(path, length);
    return result.substr(0, result.find_last_of(L"\\/"));
}
std::wstring environmentValue(const wchar_t* name) {
    wchar_t value[32768]{};
    DWORD size = GetEnvironmentVariableW(name, value, 32768);
    return size && size < 32768 ? std::wstring(value, size) : std::wstring();
}
bool fileExists(const std::wstring& path) { return GetFileAttributesW(path.c_str()) != INVALID_FILE_ATTRIBUTES; }

DWORD integrity(HANDLE process) {
    HANDLE token{};
    if (!OpenProcessToken(process, TOKEN_QUERY, &token)) return MAXDWORD;
    DWORD size = 0;
    GetTokenInformation(token, TokenIntegrityLevel, nullptr, 0, &size);
    std::vector<BYTE> data(size);
    DWORD result = MAXDWORD;
    if (size && GetTokenInformation(token, TokenIntegrityLevel, data.data(), size, &size)) {
        auto sid = reinterpret_cast<TOKEN_MANDATORY_LABEL*>(data.data())->Label.Sid;
        result = *GetSidSubAuthority(sid, *GetSidSubAuthorityCount(sid) - 1);
    }
    CloseHandle(token);
    return result;
}

// The host's own integrity level is fixed for its lifetime, but the UIA worker
// compares against it on every poll: read the token once (thread-safe static).
DWORD hostIntegrity() {
    static const DWORD value = integrity(GetCurrentProcess());
    return value;
}

bool processAllowed(DWORD pid, std::wstring* processName = nullptr) {
    HANDLE process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (!process) return false;
    wchar_t path[32768]; DWORD size = 32768;
    bool ok = QueryFullProcessImageNameW(process, 0, path, &size) && integrity(process) <= hostIntegrity();
    CloseHandle(process);
    if (!ok) return false;
    std::wstring name = lower(std::wstring(path, size));
    name = name.substr(name.find_last_of(L"\\/") + 1);
    if (processName) *processName = name;
    static const std::set<std::wstring> excluded{L"windowsterminal.exe", L"cmd.exe", L"powershell.exe", L"pwsh.exe",
        L"conhost.exe", L"openconsole.exe", L"wsl.exe", L"mstsc.exe", L"credentialuibroker.exe", L"logonui.exe",
        // Terminals: hidden password prompts (sudo, ssh) look like ordinary text input.
        L"mintty.exe", L"putty.exe", L"kitty.exe", L"alacritty.exe", L"wezterm-gui.exe"};
    return !excluded.count(name);
}

bool passwordStyle(HWND focus) {
    wchar_t name[100]{};
    GetClassNameW(focus, name, 100);
    auto cls = lower(name);
    bool edit = cls == L"edit" || cls.find(L"richedit") != std::wstring::npos;
    return edit && (GetWindowLongPtrW(focus, GWL_STYLE) & ES_PASSWORD);
}
}  // namespace
