// SPDX-License-Identifier: GPL-2.0-or-later
// Start Menu and Startup shortcuts.
// Part of the VietKeyboard.exe translation unit: include only from windows_host.cpp,
// directly or through another native/host header. See native/host/README.md.
#pragma once
#include "platform.hpp"

namespace {
std::wstring startupPath() {
    PWSTR folder{}; std::wstring result;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_Startup, 0, nullptr, &folder))) {
        result = std::wstring(folder) + L"\\Viet Keyboard by TD.lnk"; CoTaskMemFree(folder);
    }
    return result;
}
bool shortcut(REFKNOWNFOLDERID folderId, bool remove) {
    PWSTR folder{};
    if (FAILED(SHGetKnownFolderPath(folderId, 0, nullptr, &folder))) return false;
    std::wstring path = std::wstring(folder) + L"\\Viet Keyboard by TD.lnk";
    CoTaskMemFree(folder);
    IShellLinkW* link{};
    if (FAILED(CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER, IID_IShellLinkW, reinterpret_cast<void**>(&link)))) return false;
    IPersistFile* persist{};
    bool ok = false;
    wchar_t executable[32768]; GetModuleFileNameW(nullptr, executable, 32768);
    if (SUCCEEDED(link->QueryInterface(IID_IPersistFile, reinterpret_cast<void**>(&persist)))) {
        if (remove) {
            if (GetFileAttributesW(path.c_str()) == INVALID_FILE_ATTRIBUTES) ok = true;
            else if (SUCCEEDED(persist->Load(path.c_str(), STGM_READ))) {
                wchar_t target[32768]{};
                if (SUCCEEDED(link->GetPath(target, 32768, nullptr, SLGP_RAWPATH)) && _wcsicmp(target, executable) == 0)
                    ok = DeleteFileW(path.c_str()) != 0;
            }
        } else {
            link->SetPath(executable); link->SetWorkingDirectory(moduleDirectory().c_str());
            link->SetDescription(L"Viet Keyboard by TD — Telex/VNI local");
            link->SetIconLocation(executable, 0);
            ok = SUCCEEDED(persist->Save(path.c_str(), TRUE));
        }
        persist->Release();
    }
    link->Release(); return ok;
}
void toggleStartup() {
    auto path = startupPath(); if (path.empty()) return;
    if (GetFileAttributesW(path.c_str()) != INVALID_FILE_ATTRIBUTES) { DeleteFileW(path.c_str()); return; }
    IShellLinkW* link{};
    if (FAILED(CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER, IID_IShellLinkW, reinterpret_cast<void**>(&link)))) return;
    wchar_t executable[32768]; GetModuleFileNameW(nullptr, executable, 32768);
    link->SetPath(executable); link->SetWorkingDirectory(moduleDirectory().c_str());
    link->SetDescription(L"Viet Keyboard by TD — Telex/VNI local");
    IPersistFile* persist{};
    if (SUCCEEDED(link->QueryInterface(IID_IPersistFile, reinterpret_cast<void**>(&persist)))) {
        persist->Save(path.c_str(), TRUE); persist->Release();
    }
    link->Release();
}
}  // namespace
