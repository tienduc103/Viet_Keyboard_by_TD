// SPDX-License-Identifier: GPL-2.0-or-later
// Process-wide host state. Owned by the UI/hook thread unless the type is atomic.
// Part of the VietKeyboard.exe translation unit: include only from windows_host.cpp,
// directly or through another native/host header. See native/host/README.md.
//
// Definition order is kept exactly as in the pre-split host: globals are constructed
// in this order and destroyed in reverse on the early-return paths of wWinMain, and
// PersonalWorker/ActivityLog own threads. Reorder only with that in mind.
#pragma once
#include "constants.hpp"

namespace {
// Win32 handles: host_window/app (host), playground_window (test*), keyboard_hook, tray.
HINSTANCE instance;
HWND hostWindow{}, testWindow{}, testEdit{}, testPassword{};
HHOOK keyboardHook{}, mouseHook{};
HWINEVENTHOOK focusHook{}, foregroundHook{};
HICON vietnameseIcon{}, englishIcon{};
HFONT uiFont{};
NOTIFYICONDATAW tray{};
// Typing state: the word being composed, its engine and corrector (keyboard_hook).
Composition composition;
// Mode: enabled/method are user settings (storage); failed is set by text_injection.
bool enabled = true, failed = false, testOnly = false;
// Harness mode and progress (integration_harness). integrationTest and
// integrationInlineSelection are also read by keyboard_hook for the owned editor.
bool integrationTest = false;
bool integrationLearningTest = false;
bool integrationPersonalFocusTest = false;
bool personalFocusTestFailed = false;
bool learningRestartFixture = false;
bool integrationInlineSelection = false;
int integrationStage = 0, integrationChecks = 0;
int integrationFocusWait = 0;
int integrationForegroundClaims = 0;
std::wstring expectedTest;
int method = 0;
// Hook bookkeeping (keyboard_hook): swallowed key-ups and the last focus seen.
bool suppressed[256]{};
HWND lastForeground{}, lastFocus{};
unsigned long long lastEpoch = 0;
// Files, personal store, log and counters (storage, learning, telemetry).
// elevatedHost: an administrator host reads per-user state but never writes it.
std::wstring settingsFile;
std::wstring personalPath, personalError;
PersonalData personalData;
PersonalWorker personalWorker;
ActivityLog activityLog;
HostCounters counters;
bool logDetail = false;
bool elevatedHost = false;
std::wstring stateDirectory;
std::string lastPersonalLogError;
LARGE_INTEGER qpcFrequency{};
std::deque<PersonalMutation> pendingLearning; // Only hook/UI thread; never waits on a writer lock.
bool learningQueueOverflow = false;
// Personal dictionary window (personal_window).
HWND personalWindow{}, personalList{}, personalReviewList{}, personalDismissedList{}, personalSource{}, personalTarget{}, personalCheck{}, personalMessage{};
std::vector<std::wstring> personalRows, personalReviewRows;
std::vector<std::pair<std::wstring, std::wstring>> personalDismissedRows;
enum class PersonalFocusTarget { None, Learned, Review };
struct PersonalFocusRequest {
    PersonalFocusTarget target = PersonalFocusTarget::None;
    PersonalOp kind = PersonalOp::Reload;
    std::wstring source;
    int selection = -1;
};
PersonalFocusRequest personalFocusRequest;

// Shared with the accessibility worker thread (focus_permit, accessibility_worker).
std::atomic<unsigned long long> focusEpoch{1};
std::atomic<unsigned long long> permitEpoch{0}, permitTime{0};
std::atomic<HWND> permitForeground{}, permitFocus{};
// Publish permission and replacement strategy together, after its focus
// metadata. Refreshes of the same editor must not briefly revoke permission.
std::atomic<unsigned> permitFlags{0};
std::atomic<bool> workerRunning{true};
std::atomic<DWORD> lastHookTick{0};
std::atomic<ULONGLONG> lastKeyTick{0};
std::atomic<bool> workerIdle{false};
// While the session is locked nobody can type into an app, so the idle worker sleeps
// until unlock (or a focus change/key) wakes it instead of polling the foreground app.
std::atomic<bool> sessionLocked{false};
HANDLE workerWake{};
// Set in the hook, logged later from the host window (no user text: fixed engine messages).
char hookErrorText[96]{};
// Owned by learning.hpp: tokens the hook marked for review, ranked by ReviewCompute on
// the same thread after the callback returned. Bounded, RAM only, never logged.
struct PendingReview { std::wstring source, context; };
std::deque<PendingReview> pendingReviews;
}  // namespace
