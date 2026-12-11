// SPDX-License-Identifier: GPL-2.0-or-later
// Notification-area icon and tooltip.
// Part of the VietKeyboard.exe translation unit: include only from windows_host.cpp,
// directly or through another native/host header. See native/host/README.md.
#pragma once
#include "state.hpp"

namespace {
HICON makeIcon(wchar_t letter, COLORREF background) {
    HDC screen = GetDC(nullptr), dc = CreateCompatibleDC(screen);
    HBITMAP color = CreateCompatibleBitmap(screen, 32, 32);
    HBITMAP mask = CreateBitmap(32, 32, 1, 1, nullptr);
    auto old = SelectObject(dc, color);
    RECT rect{0, 0, 32, 32}; HBRUSH brush = CreateSolidBrush(background);
    FillRect(dc, &rect, brush); DeleteObject(brush);
    HFONT font = CreateFontW(-27, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                             OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, DEFAULT_QUALITY, DEFAULT_PITCH, L"Segoe UI");
    auto oldFont = SelectObject(dc, font);
    SetTextColor(dc, RGB(255,255,255)); SetBkMode(dc, TRANSPARENT);
    DrawTextW(dc, &letter, 1, &rect, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    SelectObject(dc, oldFont); DeleteObject(font); SelectObject(dc, old);
    auto maskOld = SelectObject(dc, mask); PatBlt(dc, 0,0,32,32, BLACKNESS); SelectObject(dc, maskOld);
    ICONINFO iconInfo{TRUE, 0, 0, mask, color};
    HICON icon = CreateIconIndirect(&iconInfo);
    DeleteObject(mask); DeleteObject(color); DeleteDC(dc); ReleaseDC(nullptr, screen);
    return icon;
}
void updateTray() {
    tray.hIcon = enabled ? vietnameseIcon : englishIcon;
    swprintf_s(tray.szTip, L"Viet Keyboard by TD | %s | %s | Ctrl+Shift+Space",
               enabled ? (method ? L"VNI" : L"Telex") : L"English", composition.automatic ? L"Sửa lỗi bật" : L"Sửa lỗi tắt");
    Shell_NotifyIconW(NIM_MODIFY, &tray);
}
// One balloon on top of the current icon and tooltip, which stay as they are.
void showTrayWarning(const wchar_t* title, const wchar_t* text) {
    tray.uFlags |= NIF_INFO;
    wcscpy_s(tray.szInfoTitle, title);
    wcscpy_s(tray.szInfo, text);
    tray.dwInfoFlags = NIIF_WARNING; Shell_NotifyIconW(NIM_MODIFY, &tray);
    tray.uFlags &= ~NIF_INFO;
}
}  // namespace
