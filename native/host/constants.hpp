// SPDX-License-Identifier: GPL-2.0-or-later
// Window classes, private messages, timing budgets and menu command IDs.
// Part of the VietKeyboard.exe translation unit: include only from windows_host.cpp,
// directly or through another native/host header. See native/host/README.md.
#pragma once
#include "prelude.hpp"

namespace {
constexpr wchar_t HostClass[] = L"VietKeyboard.Windows.Host";
constexpr wchar_t TestClass[] = L"VietKeyboard.Windows.TestInput";
constexpr wchar_t PersonalClass[] = L"VietKeyboard.Windows.Personal";
constexpr UINT TrayMessage = WM_APP + 1, StatusMessage = WM_APP + 2;
constexpr UINT PersonalFlush = WM_APP + 3, PersonalUpdated = WM_APP + 4, PersonalReload = WM_APP + 5;
constexpr UINT IntegrationStart = WM_APP + 6;
constexpr UINT PolicyStatus = WM_APP + 7;
// Allowed through UIPI: a normal-privilege CLI can reach a host started as administrator.
constexpr UINT QuitRequest = WM_APP + 8;
constexpr UINT LogEvent = WM_APP + 9;
// Rank review suggestions queued by the hook, after its callback returned.
constexpr UINT ReviewCompute = WM_APP + 10;
constexpr size_t ReviewQueueLimit = 16;
enum LogEventKind : WPARAM { LogInputFailed = 1, LogHookException = 2 };
constexpr char HostVersion[] = "0.3.0";
// The accessibility worker polls fast only while the user types. A permit stays valid
// across one idle poll; a focus change still revokes it at once through the epoch.
constexpr ULONGLONG PermitMaxAgeMs = 1200, ActiveWindowMs = 3000;
constexpr DWORD ActivePollMs = 35, IdlePollMs = 400;
constexpr UINT WatchdogTimer = 101;
constexpr DWORD WatchdogMs = 5000, HookLagMs = 3000;
constexpr ULONGLONG ReinstallGapMs = 30000, StatsEveryMs = 30 * 60 * 1000;
constexpr unsigned long long HookSlowMicros = 20000;
constexpr ULONG_PTR InjectionTag = 0x564745545054;
// UIA_IsReadOnlyAttributeId; the MinGW headers bundled with Zig 0.13 omit
// this constant. Microsoft documents the stable TextRange attribute as 40015.
constexpr TEXTATTRIBUTEID TextReadOnlyAttribute = 40015;
static_assert(LegacyGroupingRole == ROLE_SYSTEM_GROUPING && LegacyFocused == STATE_SYSTEM_FOCUSED &&
              LegacyFocusable == STATE_SYSTEM_FOCUSABLE &&
              LegacyRejectedStates == (STATE_SYSTEM_READONLY | STATE_SYSTEM_PROTECTED | STATE_SYSTEM_UNAVAILABLE |
                                       STATE_SYSTEM_INVISIBLE | STATE_SYSTEM_OFFSCREEN), "MSAA policy constants");
constexpr int Toggle = 1, Telex = 2, Vni = 3, AutoCorrect = 4, Playground = 5, Startup = 6, Quit = 7,
              PersonalManager = 8, LearningToggle = 9, OpenLog = 10;
// Global hotkeys registered on the host window.
constexpr int ToggleHotkey = 1, QuitHotkey = 2;
// Timers on the host window, besides WatchdogTimer.
constexpr UINT_PTR PersonalFocusTimer = 98, IntegrationTimer = 99, PersonalReloadTimer = 100;
// permitFlags bits: published by the accessibility worker, read by the hooks.
constexpr unsigned PermitAllowed = 1u, PermitReverseInline = 2u, PermitScintilla = 4u;
// PolicyStatus reply bits, printed by --inspect-focus as host-policy.
constexpr unsigned PolicyPermitted = 1u, PolicyFresh = 2u, PolicySameEpoch = 4u, PolicySameForeground = 8u,
                   PolicySameFocus = 16u;
// StatusMessage reply bits, decoded by --status and --enable/--disable.
constexpr int StatusEnabled = 1, StatusVni = 2, StatusAutoCorrect = 4, StatusHookReady = 8, StatusLearning = 16,
              StatusElevated = 32;
// Child control IDs. The harness drives the personal window through the same IDs.
constexpr int TestEditId = 101, TestPasswordId = 102;
constexpr int PersonalApproveId = 201, PersonalProtectId = 202, PersonalForgetId = 203, PersonalLearningId = 204,
              PersonalLearnedListId = 205, PersonalSourceId = 206, PersonalTargetId = 207, PersonalMessageId = 208,
              PersonalPathId = 209, PersonalReviewListId = 210, PersonalDismissId = 211, PersonalDismissedListId = 212,
              PersonalRestoreId = 213;
}  // namespace
