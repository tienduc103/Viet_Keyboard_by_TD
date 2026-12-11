// SPDX-License-Identifier: GPL-2.0-or-later
// Personal dictionary manager window.
// Part of the VietKeyboard.exe translation unit: include only from windows_host.cpp,
// directly or through another native/host header. See native/host/README.md.
#pragma once
#include "state.hpp"

namespace {
struct WindowPlacement { int x, y, width, height; };
int retainedListSelection(int previous, size_t rowCount) {
    if (!rowCount) return -1;
    return (std::min)((std::max)(previous, 0), int(rowCount - 1));
}
WindowPlacement centeredPlacement(const RECT& work, int requestedWidth, int requestedHeight) {
    const int workWidth = int(work.right - work.left), workHeight = int(work.bottom - work.top);
    const int width = (std::min)(requestedWidth, workWidth), height = (std::min)(requestedHeight, workHeight);
    // Use the middle of the requested 30%-70% vertical band. Keeping the
    // existing dialog size avoids clipping its fixed controls on smaller screens.
    const int centerX = work.left + workWidth / 2;
    const int centerY = work.top + workHeight / 2;
    return {centerX - width / 2, centerY - height / 2, width, height};
}
void centerPersonalWindow() {
    if (!personalWindow) return;
    POINT cursor{}; GetCursorPos(&cursor);
    HMONITOR monitor = MonitorFromPoint(cursor, MONITOR_DEFAULTTONEAREST);
    MONITORINFO info{sizeof(info)};
    if (!GetMonitorInfoW(monitor, &info)) SystemParametersInfoW(SPI_GETWORKAREA, 0, &info.rcWork, 0);
    auto placement = centeredPlacement(info.rcWork, 790, 690);
    SetWindowPos(personalWindow, nullptr, placement.x, placement.y, placement.width, placement.height,
                 SWP_NOACTIVATE | SWP_NOOWNERZORDER | SWP_NOZORDER);
}

void refreshPersonalWindow() {
    if (!personalWindow) return;
    SendMessageW(personalList, LB_RESETCONTENT, 0, 0); personalRows.clear();
    for (const auto& word : personalData.protectedWords) {
        auto label = L"Không tự sửa: " + word;
        SendMessageW(personalList, LB_ADDSTRING, 0, reinterpret_cast<LPARAM>(label.c_str())); personalRows.push_back(word);
    }
    for (const auto& entry : personalData.replacements) {
        auto label = entry.first + L" → " + entry.second;
        SendMessageW(personalList, LB_ADDSTRING, 0, reinterpret_cast<LPARAM>(label.c_str())); personalRows.push_back(entry.first);
    }
    SendMessageW(personalReviewList, LB_RESETCONTENT, 0, 0); personalReviewRows.clear();
    for (const auto& entry : personalData.reviews) {
        auto label = entry.first + L"  →  " + entry.second.suggestion + L"  |  " +
                     (entry.second.context.empty() ? L"(đầu câu)" : entry.second.context);
        SendMessageW(personalReviewList, LB_ADDSTRING, 0, reinterpret_cast<LPARAM>(label.c_str()));
        personalReviewRows.push_back(entry.first);
    }
    SendMessageW(personalDismissedList, LB_RESETCONTENT, 0, 0); personalDismissedRows.clear();
    for (const auto& entry : personalData.dismissedReviews) {
        auto label = entry.first + L"  →  " + entry.second;
        SendMessageW(personalDismissedList, LB_ADDSTRING, 0, reinterpret_cast<LPARAM>(label.c_str()));
        personalDismissedRows.push_back(entry);
    }
    SendMessageW(personalCheck, BM_SETCHECK, personalData.learning ? BST_CHECKED : BST_UNCHECKED, 0);
    std::wstring message = personalError.empty() ? L"Đã lưu local · " + std::to_wstring(personalRows.size()) +
        L" lựa chọn · " + std::to_wstring(personalReviewRows.size()) + L" chờ xem · " +
        std::to_wstring(personalDismissedRows.size()) + L" đã loại" : personalError;
    SetWindowTextW(personalMessage, message.c_str());
}
void restorePersonalFocus() {
    if (!personalWindow || personalFocusRequest.target == PersonalFocusTarget::None) return;
    HWND list = personalFocusRequest.target == PersonalFocusTarget::Review ? personalReviewList : personalList;
    const size_t rowCount = personalFocusRequest.target == PersonalFocusTarget::Review ? personalReviewRows.size() : personalRows.size();
    int selection = retainedListSelection(personalFocusRequest.selection, rowCount);
    if (selection >= 0) {
        SendMessageW(list, LB_SETCURSEL, selection, 0);
        if (personalFocusRequest.target == PersonalFocusTarget::Review) {
            const auto& source = personalReviewRows[size_t(selection)];
            const auto& review = personalData.reviews.at(source);
            SetWindowTextW(personalSource, source.c_str());
            SetWindowTextW(personalTarget, review.suggestion.c_str());
        }
    } else if (personalFocusRequest.target == PersonalFocusTarget::Review) {
        SetWindowTextW(personalSource, L"");
        SetWindowTextW(personalTarget, L"");
    }
    SetFocus(list);
    personalFocusRequest = {};
}
std::wstring personalField(HWND field) {
    int length = GetWindowTextLengthW(field);
    if (length < 1 || length > 32) throw std::runtime_error("Enter one word, 1-32 letters");
    std::wstring result(size_t(length) + 1, L'\0'); GetWindowTextW(field, result.data(), length + 1); result.resize(length); return result;
}
LRESULT CALLBACK personalProcedure(HWND window, UINT message, WPARAM wparam, LPARAM lparam) {
    if (message == WM_CREATE) {
        auto create = [&](const wchar_t* cls, const wchar_t* text, DWORD style, int x, int y, int width, int height, int id) {
            auto control = CreateWindowExW(wcscmp(cls, L"EDIT") == 0 ? WS_EX_CLIENTEDGE : 0, cls, text,
                WS_CHILD | WS_VISIBLE | style, x, y, width, height, window, reinterpret_cast<HMENU>(INT_PTR(id)), instance, nullptr);
            SendMessageW(control, WM_SETFONT, reinterpret_cast<WPARAM>(uiFont), TRUE); return control;
        };
        create(L"STATIC", L"Từ điển cá nhân · hàng chờ chỉ giữ từ nghi ngờ và tối đa 3 từ ngữ cảnh trái", 0, 20, 16, 720, 26, 0);
        personalCheck = create(L"BUTTON", L"Học và lưu hàng chờ xem xét (local)", BS_AUTOCHECKBOX | WS_TABSTOP, 20, 50, 690, 28, PersonalLearningId);
        create(L"STATIC", L"Các lựa chọn đã học / giữ nguyên", 0, 20, 86, 720, 22, 0);
        personalList = create(L"LISTBOX", L"", WS_BORDER | WS_VSCROLL | LBS_NOTIFY | WS_TABSTOP, 20, 110, 720, 100, PersonalLearnedListId);
        create(L"STATIC", L"Bảng từ nghi ngờ:  Từ gõ  →  Gợi ý  |  Ngữ cảnh trái", 0, 20, 222, 450, 22, 0);
        create(L"STATIC", L"Đã loại khỏi hàng chờ", 0, 485, 222, 255, 22, 0);
        personalReviewList = create(L"LISTBOX", L"", WS_BORDER | WS_VSCROLL | LBS_NOTIFY | WS_TABSTOP, 20, 246, 450, 125, PersonalReviewListId);
        personalDismissedList = create(L"LISTBOX", L"", WS_BORDER | WS_VSCROLL | LBS_NOTIFY | WS_TABSTOP, 485, 246, 255, 125, PersonalDismissedListId);
        create(L"STATIC", L"Từ sai / từ muốn giữ nguyên (Unicode):", 0, 20, 383, 350, 25, 0);
        personalSource = create(L"EDIT", L"", ES_AUTOHSCROLL | WS_TABSTOP, 20, 411, 340, 32, PersonalSourceId);
        create(L"STATIC", L"Từ đúng (Unicode):", 0, 390, 383, 350, 25, 0);
        personalTarget = create(L"EDIT", L"", ES_AUTOHSCROLL | WS_TABSTOP, 390, 411, 350, 32, PersonalTargetId);
        SendMessageW(personalSource, EM_SETLIMITTEXT, 32, 0); SendMessageW(personalTarget, EM_SETLIMITTEXT, 32, 0);
        create(L"BUTTON", L"Cho phép học cặp này", WS_TABSTOP, 20, 459, 205, 36, PersonalApproveId);
        create(L"BUTTON", L"Không tự sửa từ này", WS_TABSTOP, 235, 459, 225, 36, PersonalProtectId);
        create(L"BUTTON", L"Xóa lựa chọn đã học", WS_TABSTOP, 470, 459, 270, 36, PersonalForgetId);
        create(L"BUTTON", L"Bỏ khỏi hàng chờ", WS_TABSTOP, 470, 505, 130, 34, PersonalDismissId);
        create(L"BUTTON", L"Gợi ý lại", WS_TABSTOP, 610, 505, 130, 34, PersonalRestoreId);
        personalMessage = create(L"STATIC", L"", 0, 20, 511, 430, 30, PersonalMessageId);
        create(L"STATIC", L"File local (chọn/copy đường dẫn trong ô dưới):", 0, 20, 552, 720, 24, 0);
        create(L"EDIT", personalPath.c_str(), ES_READONLY | ES_AUTOHSCROLL | WS_TABSTOP, 20, 580, 720, 26, PersonalPathId);
        create(L"STATIC", L"Chọn một hàng nghi ngờ để điền sẵn; sửa gợi ý nếu cần rồi cho phép học.", 0, 20, 616, 720, 24, 0);
        return 0;
    }
    if (message == WM_COMMAND) {
        int command = LOWORD(wparam);
        try {
            if (command == PersonalReviewListId && HIWORD(wparam) == LBN_SELCHANGE) {
                auto selection = SendMessageW(personalReviewList, LB_GETCURSEL, 0, 0);
                if (selection != LB_ERR && size_t(selection) < personalReviewRows.size()) {
                    const auto& source = personalReviewRows[size_t(selection)];
                    const auto& review = personalData.reviews.at(source);
                    SetWindowTextW(personalSource, source.c_str()); SetWindowTextW(personalTarget, review.suggestion.c_str());
                }
                return 0;
            }
            PersonalMutation mutation{PersonalOp::Reload};
            PersonalFocusTarget focusTarget = PersonalFocusTarget::None;
            int focusSelection = -1;
            if (command == PersonalApproveId) {
                mutation = {PersonalOp::Replace, personalWord(personalField(personalSource)), personalWord(personalField(personalTarget), true)};
                if (composition.corrector.words.count(mutation.source) || composition.corrector.english.count(mutation.source))
                    throw std::runtime_error("Keep valid dictionary/English words unchanged");
                focusSelection = int(SendMessageW(personalReviewList, LB_GETCURSEL, 0, 0));
                if (focusSelection != LB_ERR && size_t(focusSelection) < personalReviewRows.size() &&
                    personalReviewRows[size_t(focusSelection)] == mutation.source)
                    focusTarget = PersonalFocusTarget::Review;
            } else if (command == PersonalProtectId) {
                mutation = {PersonalOp::Protect, personalWord(personalField(personalSource))};
                focusSelection = int(SendMessageW(personalReviewList, LB_GETCURSEL, 0, 0));
                if (focusSelection != LB_ERR && size_t(focusSelection) < personalReviewRows.size() &&
                    personalReviewRows[size_t(focusSelection)] == mutation.source)
                    focusTarget = PersonalFocusTarget::Review;
            }
            else if (command == PersonalForgetId) {
                auto selection = SendMessageW(personalList, LB_GETCURSEL, 0, 0);
                if (selection == LB_ERR || size_t(selection) >= personalRows.size()) return 0;
                mutation = {PersonalOp::Forget, personalRows[size_t(selection)]};
                focusTarget = PersonalFocusTarget::Learned; focusSelection = int(selection);
            } else if (command == PersonalLearningId) {
                mutation.kind = PersonalOp::Learning; mutation.learning = SendMessageW(personalCheck, BM_GETCHECK, 0, 0) == BST_CHECKED;
            } else if (command == PersonalDismissId) {
                auto selection = SendMessageW(personalReviewList, LB_GETCURSEL, 0, 0);
                if (selection == LB_ERR || size_t(selection) >= personalReviewRows.size()) return 0;
                mutation = {PersonalOp::DismissReview, personalReviewRows[size_t(selection)]};
            } else if (command == PersonalRestoreId) {
                auto selection = SendMessageW(personalDismissedList, LB_GETCURSEL, 0, 0);
                if (selection == LB_ERR || size_t(selection) >= personalDismissedRows.size()) return 0;
                mutation = {PersonalOp::RestoreReview, personalDismissedRows[size_t(selection)].first,
                            personalDismissedRows[size_t(selection)].second};
            } else return DefWindowProcW(window, message, wparam, lparam);
            auto focusSource = mutation.source;
            auto focusKind = mutation.kind;
            if (!personalWorker.submit(std::move(mutation))) throw std::runtime_error("Personal writer queue is busy");
            if (focusTarget != PersonalFocusTarget::None)
                personalFocusRequest = {focusTarget, focusKind, std::move(focusSource), focusSelection};
            SetWindowTextW(personalMessage, L"Đang lưu...");
        } catch (const std::exception& error) {
            auto text = utf8(error.what(), int(strlen(error.what()))); SetWindowTextW(personalMessage, text.c_str());
        }
        return 0;
    }
    if (message == WM_DESTROY) {
        personalWindow = personalList = personalReviewList = personalDismissedList = personalSource = personalTarget = personalCheck = personalMessage = nullptr;
        personalFocusRequest = {}; return 0;
    }
    return DefWindowProcW(window, message, wparam, lparam);
}
void openPersonalWindow() {
    if (!personalWindow) personalWindow = CreateWindowExW(0, PersonalClass, L"Viet Keyboard by TD — Từ điển cá nhân", WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX,
        0, 0, 790, 690, nullptr, nullptr, instance, nullptr);
    centerPersonalWindow();
    refreshPersonalWindow(); ShowWindow(personalWindow, SW_SHOW); ShowWindow(personalWindow, SW_RESTORE); SetForegroundWindow(personalWindow); SetFocus(personalSource);
}
}  // namespace
