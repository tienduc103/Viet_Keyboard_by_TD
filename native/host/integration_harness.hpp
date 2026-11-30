// SPDX-License-Identifier: GPL-2.0-or-later
// Foreground harness flows driven by timers on the owned test windows.
// Part of the VietGPT.exe translation unit: include only from windows_host.cpp,
// directly or through another native/host header. See native/host/README.md.
#pragma once
#include "personal_window.hpp"
#include "playground_window.hpp"
#include "telemetry.hpp"
#include "platform.hpp"

namespace {
void personalFocusIntegrationTick() {
    auto require = [](bool condition, const char* label) {
        if (!condition) throw std::runtime_error(label);
    };
    auto fieldText = [](HWND field) {
        int length = GetWindowTextLengthW(field);
        std::wstring value(size_t(length) + 1, L'\0');
        GetWindowTextW(field, value.data(), length + 1); value.resize(length); return value;
    };
    auto chooseReview = [&](int command) {
        SendMessageW(personalReviewList, LB_SETCURSEL, 0, 0);
        SendMessageW(personalWindow, WM_COMMAND, MAKEWPARAM(PersonalReviewListId, LBN_SELCHANGE), reinterpret_cast<LPARAM>(personalReviewList));
        SetFocus(GetDlgItem(personalWindow, command));
        SendMessageW(personalWindow, WM_COMMAND, command, reinterpret_cast<LPARAM>(GetDlgItem(personalWindow, command)));
        require(personalFocusRequest.target == PersonalFocusTarget::Review, "review action did not schedule focus restoration");
    };
    auto waitFor = [&](bool ready) {
        if (ready) { integrationFocusWait = 0; return false; }
        if (++integrationFocusWait > 50) throw std::runtime_error("personal focus worker timed out");
        return true;
    };
    try {
        switch (++integrationStage) {
        case 1:
            require(personalReviewRows.size() == 3 && personalRows.size() == 3, "personal focus fixture was not loaded");
            chooseReview(PersonalApproveId); return;
        case 2:
            if (waitFor(personalFocusRequest.target == PersonalFocusTarget::None && personalReviewRows.size() == 2)) { --integrationStage; return; }
            require(GetFocus() == personalReviewList && SendMessageW(personalReviewList, LB_GETCURSEL, 0, 0) == 0,
                    "approve did not focus the next review");
            require(fieldText(personalSource) == personalReviewRows[0], "approve did not load the next review");
            integrationChecks += 2; chooseReview(PersonalProtectId); return;
        case 3:
            if (waitFor(personalFocusRequest.target == PersonalFocusTarget::None && personalReviewRows.size() == 1)) { --integrationStage; return; }
            require(GetFocus() == personalReviewList && SendMessageW(personalReviewList, LB_GETCURSEL, 0, 0) == 0,
                    "protect did not focus the next review");
            require(fieldText(personalSource) == personalReviewRows[0], "protect did not load the next review");
            integrationChecks += 2;
            {
                int last = int(personalRows.size()) - 1;
                require(last >= 0, "learned list is empty");
                SendMessageW(personalList, LB_SETCURSEL, last, 0); SetFocus(GetDlgItem(personalWindow, PersonalForgetId));
                SendMessageW(personalWindow, WM_COMMAND, PersonalForgetId, reinterpret_cast<LPARAM>(GetDlgItem(personalWindow, PersonalForgetId)));
                require(personalFocusRequest.target == PersonalFocusTarget::Learned, "forget did not schedule focus restoration");
            }
            return;
        case 4:
            if (waitFor(personalFocusRequest.target == PersonalFocusTarget::None && personalRows.size() == 4)) { --integrationStage; return; }
            require(GetFocus() == personalList, "forget did not return focus to learned choices");
            require(SendMessageW(personalList, LB_GETCURSEL, 0, 0) == int(personalRows.size()) - 1,
                    "forget did not select the previous row after removing the last row");
            integrationChecks += 2;
            output("Personal manager focus integration passed: " + std::to_string(integrationChecks) + " checks\n");
            KillTimer(hostWindow, PersonalFocusTimer); PostMessageW(hostWindow, WM_CLOSE, 0, 0); return;
        }
    } catch (const std::exception& error) {
        personalFocusTestFailed = true;
        output(std::string("Personal manager focus integration failed: ") + error.what() + "\n");
        KillTimer(hostWindow, PersonalFocusTimer); PostMessageW(hostWindow, WM_CLOSE, 0, 0);
    }
}

// This fixture runner owns both edit controls. It never reads or sets text
// in another process; the hook itself still receives real SendInput events.
void fixture(const std::wstring& keys, HWND control, bool clear = true) {
    if (GetForegroundWindow() != testWindow) throw std::runtime_error("Test window lost focus before typing");
    if (clear) { SetWindowTextW(control, L""); composition.reset(); }
    SetFocus(control);
    std::vector<INPUT> events;
    HKL layout = GetKeyboardLayout(0);
    for (wchar_t c : keys) {
        SHORT mapping = VkKeyScanExW(c, layout);
        if (mapping == -1) throw std::runtime_error("Unsupported fixture key");
        bool shift = (HIBYTE(mapping) & 1) != 0;
        auto add = [&](WORD vk, DWORD flags) { INPUT item{}; item.type = INPUT_KEYBOARD; item.ki.wVk = vk; item.ki.dwFlags = flags; events.push_back(item); };
        if (shift) add(VK_SHIFT, 0);
        add(LOBYTE(mapping), 0); add(LOBYTE(mapping), KEYEVENTF_KEYUP);
        if (shift) add(VK_SHIFT, KEYEVENTF_KEYUP);
    }
    if (GetForegroundWindow() != testWindow || GetFocus() != control ||
        SendInput(UINT(events.size()), events.data(), sizeof(INPUT)) != events.size())
        throw std::runtime_error("Cannot send owned fixture");
}

// Windows refuses the foreground to a window opened by a background process, which made
// harness runs fail before the first key. A null key press from this process lifts that
// restriction. Test flows only: the real host never takes focus from what the user is doing.
void claimTestForeground() {
    INPUT nudge[2]{};
    nudge[0].type = nudge[1].type = INPUT_KEYBOARD;
    nudge[0].ki.dwExtraInfo = nudge[1].ki.dwExtraInfo = InjectionTag;
    nudge[1].ki.dwFlags = KEYEVENTF_KEYUP;
    SendInput(2, nudge, sizeof(INPUT));
    SetForegroundWindow(testWindow);
    SetFocus(testEdit);
}
// Executable name only, so a failed run says what took the foreground.
std::string foregroundOwner() {
    DWORD pid{}; GetWindowThreadProcessId(GetForegroundWindow(), &pid);
    std::wstring name;
    return processAllowed(pid, &name) ? logUtf8(name) : "pid " + std::to_string(pid);
}
// Between stages no key is in flight, so the window can simply take the foreground back.
// A key sent while another app holds it is prevented by the check in fixture().
bool holdTestForeground() {
    if (GetForegroundWindow() == testWindow) return true;
    if (++integrationForegroundClaims > 40) throw std::runtime_error("Test window lost focus to " + foregroundOwner());
    claimTestForeground();
    return false;
}

void learningIntegrationTick() {
    try {
        auto replacementIs = [](const auto& replacements, const std::wstring& source, const std::wstring& target) {
            auto found = replacements.find(source);
            return found != replacements.end() && found->second == target;
        };
        if (!holdTestForeground()) return;
        if (!expectedTest.empty()) {
            std::wstring text(4096, L'\0'); int length = GetWindowTextW(testEdit, text.data(), int(text.size())); text.resize(length);
            if (text != expectedTest) throw std::runtime_error("Unexpected learning fixture output");
            ++integrationChecks; expectedTest.clear();
        }
        ++integrationStage;
        if (learningRestartFixture) {
            if (integrationStage == 1) {
                fixture(L"tooii bizt neesuu looixi suwa nguoif ", testEdit);
                expectedTest = L"t\u00f4ii bi\u1ebft n\u1ebfu l\u1ed7i s\u1eeda ng\u01b0\u1eddi "; return;
            }
            auto loaded = PersonalStore(personalPath).load();
            bool learnedSua = replacementIs(loaded.replacements, L"suwa", L"s\u1eeda") ||
                              replacementIs(loaded.replacements, L"s\u01b0a", L"s\u1eeda");
            if (!loaded.protectedWords.count(L"t\u00f4ii") || !replacementIs(loaded.replacements, L"bizt", L"bi\u1ebft") ||
                !replacementIs(loaded.replacements, L"neesuu", L"n\u1ebfu") ||
                !replacementIs(loaded.replacements, L"looixi", L"l\u1ed7i") ||
                !replacementIs(loaded.replacements, L"nguoif", L"ng\u01b0\u1eddi") ||
                !learnedSua || loaded.learning)
                throw std::runtime_error("Choices/toggle did not survive restart");
            output("Learning restart integration passed: 2 checks\n");
            KillTimer(hostWindow, IntegrationTimer); PostMessageW(hostWindow, WM_CLOSE, 0, 0); return;
        }
        auto wait = [&]() {
            --integrationStage;
            if (++integrationFocusWait > 60) throw std::runtime_error("Personal worker timed out");
        };
        switch (integrationStage) {
        case 1:
            fixture(L"tooii ", testEdit); expectedTest = L"t\u00f4i "; break;
        case 2:
            if (auto learned = personalData.replacements.find(L"t\u00f4ii");
                learned == personalData.replacements.end() || learned->second != L"t\u00f4i") { wait(); return; }
            ++integrationChecks;
            [[fallthrough]];
        case 13: {
            INPUT keys[2]{}; for (auto& key : keys) { key.type = INPUT_KEYBOARD; key.ki.wVk = VK_BACK; }
            keys[1].ki.dwFlags = KEYEVENTF_KEYUP; SendInput(2, keys, sizeof(INPUT));
            expectedTest = integrationStage == 2 ? L"t\u00f4ii " : L"khongg "; break;
        }
        case 3:
            if (!personalData.protectedWords.count(L"t\u00f4ii")) { wait(); return; }
            ++integrationChecks; composition.corrector.exceptions.clear();
            fixture(L"tooii ", testEdit); expectedTest = L"t\u00f4ii "; break;
        case 4:
            personalWorker.submit({PersonalOp::Replace, L"bizt", L"bi\u1ebft"}); break;
        case 5:
            if (!personalData.replacements.count(L"bizt")) { wait(); return; }
            ++integrationChecks; fixture(L"bizt ", testEdit); expectedTest = L"bi\u1ebft "; break;
        case 6:
            fixture(L"neesuu looixi suwa ", testEdit); expectedTest = L"n\u1ebfu l\u1ed7i s\u1eeda "; break;
        case 7: {
            bool learnedSua = replacementIs(personalData.replacements, L"suwa", L"s\u1eeda") ||
                              replacementIs(personalData.replacements, L"s\u01b0a", L"s\u1eeda");
            if (!replacementIs(personalData.replacements, L"neesuu", L"n\u1ebfu") ||
                !replacementIs(personalData.replacements, L"looixi", L"l\u1ed7i") || !learnedSua) {
                wait(); return;
            }
            ++integrationChecks; break;
        }
        case 8:
            fixture(L"tooi nguoif ", testEdit); expectedTest = L"t\u00f4i nguoif "; break;
        case 9:
            if (auto review = personalData.reviews.find(L"nguoif"); review == personalData.reviews.end() ||
                review->second.suggestion != L"ng\u01b0\u1eddi" || review->second.context != L"t\u00f4i") { wait(); return; }
            ++integrationChecks; personalWorker.submit({PersonalOp::Replace, L"nguoif", L"ng\u01b0\u1eddi"}); break;
        case 10:
            if (!replacementIs(personalData.replacements, L"nguoif", L"ng\u01b0\u1eddi") || personalData.reviews.count(L"nguoif")) { wait(); return; }
            ++integrationChecks; fixture(L"nguoif ", testEdit); expectedTest = L"ng\u01b0\u1eddi "; break;
        case 11:
            personalWorker.submit({PersonalOp::Learning, {}, {}, false}); break;
        case 12:
            if (personalData.learning) { wait(); return; }
            ++integrationChecks; fixture(L"khongg ", testEdit); expectedTest = L"kh\u00f4ng "; break;
        default:
            auto loaded = PersonalStore(personalPath).load();
            if (loaded.protectedWords.count(L"khongg") || loaded.replacements.count(L"khongg"))
                throw std::runtime_error("Learning-off wrote an automatic choice");
            ++integrationChecks; output("Learning integration passed: " + std::to_string(integrationChecks) + " checks\n");
            KillTimer(hostWindow, IntegrationTimer); PostMessageW(hostWindow, WM_CLOSE, 0, 0); return;
        }
    } catch (const std::exception& error) {
        output(std::string("Learning integration failed: ") + error.what() + "\n");
        KillTimer(hostWindow, IntegrationTimer); PostQuitMessage(10);
    }
}

void integrationTick() {
    try {
        if (!holdTestForeground()) return;
        if (!expectedTest.empty()) {
            HWND control = integrationStage == 7 ? testPassword : testEdit;
            std::wstring text(4096, L'\0');
            int length = GetWindowTextW(control, text.data(), int(text.size())); text.resize(length);
            if (text != expectedTest) {
                output("FAIL Windows input stage " + std::to_string(integrationStage) + "\n");
                int size = WideCharToMultiByte(CP_UTF8, 0, text.data(), int(text.size()), nullptr, 0, nullptr, nullptr);
                std::string actual(size, '\0');
                WideCharToMultiByte(CP_UTF8, 0, text.data(), int(text.size()), actual.data(), size, nullptr, nullptr);
                output("Owned fixture output: " + actual + "\n");
                throw std::runtime_error("Unexpected output");
            }
            ++integrationChecks; expectedTest.clear();
        }
        ++integrationStage;
        switch (integrationStage) {
        case 1:
            method = 0; composition.engine.configure(0); fixture(L"tooi dduowcj gox tieengs Vieetj ", testEdit);
            expectedTest = L"t\u00f4i \u0111\u01b0\u1ee3c g\u00f5 ti\u1ebfng Vi\u1ec7t "; break;
        case 2:
            method = 1; composition.engine.configure(1); fixture(L"to6i d9u7o7c5 ", testEdit);
            expectedTest = L"t\u00f4i \u0111\u01b0\u1ee3c "; break;
        case 3:
            method = 0; composition.engine.configure(0); fixture(L"tooii ", testEdit);
            expectedTest = L"t\u00f4i "; break;
        case 4: {
            INPUT keys[2]{}; for (auto& key : keys) { key.type = INPUT_KEYBOARD; key.ki.wVk = VK_BACK; }
            keys[1].ki.dwFlags = KEYEVENTF_KEYUP;
            SendInput(2, keys, sizeof(INPUT)); expectedTest = L"t\u00f4ii "; break;
        }
        case 5:
            fixture(L"hello FPT HPG VN30 DDI ", testEdit); expectedTest = L"hello FPT HPG VN30 ĐI "; break;
        case 6:
            enabled = false; fixture(L"as test ", testEdit); expectedTest = L"as test "; break;
        case 7:
            enabled = true; fixture(L"tooi dduowcj ", testPassword); expectedTest = L"tooi dduowcj "; break;
        case 8:
            fixture(L"tooi ", testEdit); expectedTest = L"t\u00f4i "; break;
        case 9:
            integrationInlineSelection = true;
            fixture(L"thu", testEdit); expectedTest = L"thu"; break;
        case 10:
            SetWindowTextW(testEdit, L"thuexample.test");
            SendMessageW(testEdit, EM_SETSEL, 15, 3);
            fixture(L"wr ", testEdit, false); expectedTest = L"th\u1eed "; break;
        case 11:
            composition.corrector.exceptions.clear();
            fixture(L"tooii ", testEdit); expectedTest = L"t\u00f4i "; break;
        case 12: {
            INPUT keys[2]{}; for (auto& key : keys) { key.type = INPUT_KEYBOARD; key.ki.wVk = VK_BACK; }
            keys[1].ki.dwFlags = KEYEVENTF_KEYUP;
            SendInput(2, keys, sizeof(INPUT)); expectedTest = L"t\u00f4ii "; break;
        }
        case 13:
            SetWindowTextW(testEdit, L"abc XYZ");
            SendMessageW(testEdit, EM_SETSEL, 4, 4); composition.reset();
            fixture(L"thuwr ", testEdit, false); expectedTest = L"abc th\u1eed XYZ"; break;
        case 14:
            integrationInlineSelection = false; composition.corrector.exceptions.clear();
            fixture(L"tooi khoogn bieets cacs chuwx...", testEdit);
            expectedTest = L"t\u00f4i kh\u00f4ng bi\u1ebft c\u00e1c ch\u1eef..."; break;
        case 15:
            fixture(L"tooi khoogn ", testEdit); expectedTest = L"t\u00f4i kh\u00f4ng "; break;
        case 16: {
            INPUT keys[2]{}; for (auto& key : keys) { key.type = INPUT_KEYBOARD; key.ki.wVk = VK_BACK; }
            keys[1].ki.dwFlags = KEYEVENTF_KEYUP; SendInput(2, keys, sizeof(INPUT));
            expectedTest = L"t\u00f4i kh\u00f4gn "; break;
        }
        case 17:
            fixture(L"tooi khoogn ", testEdit); expectedTest = L"t\u00f4i kh\u00f4gn "; break;
        case 18:
            composition.corrector.exceptions.clear();
            fixture(L"tooi hello khoogn ", testEdit); expectedTest = L"t\u00f4i hello khoogn "; break;
        case 19:
            fixture(L"khoogn ", testEdit); expectedTest = L"khoogn "; break;
        case 20:
            fixture(L"tooi. khoogn ", testEdit); expectedTest = L"t\u00f4i. khoogn "; break;
        case 21:
            fixture(L"tooi ", testEdit); expectedTest = L"t\u00f4i "; break;
        case 22: {
            INPUT keys[4]{};
            for (auto& key : keys) { key.type = INPUT_KEYBOARD; key.ki.dwFlags = KEYEVENTF_EXTENDEDKEY; }
            keys[0].ki.wVk = keys[1].ki.wVk = VK_LEFT; keys[1].ki.dwFlags |= KEYEVENTF_KEYUP;
            keys[2].ki.wVk = keys[3].ki.wVk = VK_END; keys[3].ki.dwFlags |= KEYEVENTF_KEYUP;
            SendInput(4, keys, sizeof(INPUT)); expectedTest = L"t\u00f4i "; break;
        }
        case 23:
            fixture(L"khoogn ", testEdit, false); expectedTest = L"t\u00f4i khoogn "; break;
        case 24:
            composition.automatic = false;
            fixture(L"tooi khoogn ", testEdit); expectedTest = L"t\u00f4i khoogn "; break;
        case 25:
            composition.automatic = true; composition.engine.configure(1);
            fixture(L"to6i khoogn bie6t1 ", testEdit); expectedTest = L"t\u00f4i kh\u00f4ng bi\u1ebft "; break;
        case 26:
            composition.engine.configure(0); integrationInlineSelection = true;
            fixture(L"tooi khoogn ", testEdit); expectedTest = L"t\u00f4i kh\u00f4ng "; break;
        case 27:
            integrationInlineSelection = false;
            fixture(L"neesuu looixi suwa ", testEdit);
            expectedTest = L"n\u1ebfu l\u1ed7i s\u1eeda "; break;
        case 28:
            fixture(L"BOOK\r", testEdit); expectedTest = L"BOOK\r\n"; break;
        case 29:
            fixture(L"TEST\t", testEdit); expectedTest = L"TEST\t"; break;
        case 30:
            fixture(L"tooii\r", testEdit); expectedTest = L"t\u00f4i\r\n"; break;
        case 31:
            fixture(L"tooi\rDDI\r", testEdit); expectedTest = L"t\u00f4i\r\n\u0110I\r\n"; break;
        case 32: {
            // Input the hooks missed must reinstall them, and each key must still count once.
            const auto reinstalls = counters.hookReinstalls.load();
            lastHookTick.store(GetTickCount() - 10000);
            watchdogTick();
            if (counters.hookReinstalls.load() != reinstalls + 1) throw std::runtime_error("Watchdog did not reinstall the hooks");
            fixture(L"tooi dduowcj ", testEdit); expectedTest = L"t\u00f4i \u0111\u01b0\u1ee3c "; break;
        }
        default:
            output("Windows input integration passed: " + std::to_string(integrationChecks) + " cases\n");
            KillTimer(hostWindow, IntegrationTimer); PostMessageW(hostWindow, WM_CLOSE, 0, 0); return;
        }
    } catch (const std::exception& error) {
        output(std::string("Windows input integration failed: ") + error.what() + "\n");
        KillTimer(hostWindow, IntegrationTimer); PostQuitMessage(10);
    }
}
}  // namespace
