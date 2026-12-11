// SPDX-License-Identifier: GPL-2.0-or-later
// Owned test editor (playground) used by users and by the harness.
// Part of the VietKeyboard.exe translation unit: include only from windows_host.cpp,
// directly or through another native/host header. See native/host/README.md.
#pragma once
#include "state.hpp"

namespace {
LRESULT CALLBACK testProcedure(HWND window, UINT message, WPARAM wparam, LPARAM lparam) {
    if (message == WM_CREATE) {
        HWND title = CreateWindowW(L"STATIC", L"Thử bộ gõ Windows: gõ tooi dduowcj gox tieengs Vieetj rồi Space.", WS_CHILD | WS_VISIBLE,
                                   20, 18, 740, 34, window, nullptr, instance, nullptr);
        testEdit = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"", WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_MULTILINE | ES_AUTOVSCROLL | WS_VSCROLL,
                                   20, 60, 740, 225, window, reinterpret_cast<HMENU>(INT_PTR(TestEditId)), instance, nullptr);
        HWND label = CreateWindowW(L"STATIC", L"Ô kiểm tra bảo vệ mật khẩu (chỉ nhập chuỗi thử, không nhập mật khẩu thật):", WS_CHILD | WS_VISIBLE,
                                    20, 300, 740, 25, window, nullptr, instance, nullptr);
        testPassword = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"", WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_PASSWORD | ES_AUTOHSCROLL,
                                      20, 332, 740, 34, window, reinterpret_cast<HMENU>(INT_PTR(TestPasswordId)), instance, nullptr);
        HWND hint = CreateWindowW(L"STATIC", L"Ctrl+Shift+Space: Việt/English · Ctrl+Shift+F12: thoát bộ gõ\nBackspace ngay sau lần tự sửa: hoàn tác · Chuột phải biểu tượng V để chọn Telex/VNI.",
                                  WS_CHILD | WS_VISIBLE, 20, 388, 740, 65, window, nullptr, instance, nullptr);
        for (HWND control : {title, testEdit, label, testPassword, hint}) SendMessageW(control, WM_SETFONT, reinterpret_cast<WPARAM>(uiFont), TRUE);
        return 0;
    }
    if (message == WM_SETFOCUS) { SetFocus(testEdit); return 0; }
    if (message == WM_DESTROY) { testWindow = testEdit = testPassword = nullptr; composition.reset(); return 0; }
    return DefWindowProcW(window, message, wparam, lparam);
}
void openPlayground() {
    if (!testWindow) testWindow = CreateWindowExW(0, TestClass, L"Viet Keyboard by TD — Thử gõ Windows", WS_OVERLAPPEDWINDOW,
                                                   CW_USEDEFAULT, CW_USEDEFAULT, 800, 510, nullptr, nullptr, instance, nullptr);
    ShowWindow(testWindow, SW_SHOW);
    // The first ShowWindow may obey a launcher's SW_HIDE startup setting.
    // This is an explicitly requested interactive editor, so make it visible.
    ShowWindow(testWindow, SW_RESTORE); SetForegroundWindow(testWindow); SetFocus(testEdit);
}
}  // namespace
