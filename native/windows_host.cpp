// SPDX-License-Identifier: GPL-2.0-or-later
// Portable Windows input host. Bounded self-typed context stays only in RAM.
#define UNICODE
#define _UNICODE
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include "windows_core.hpp"
#include "input_policy.hpp"
#include "personal_store.hpp"
#include "diagnostics.hpp"
#include <shellapi.h>
#include <shlobj.h>
#include <uiautomation.h>
#include <oleacc.h>
#include <wtsapi32.h>
#include <atomic>
#include <thread>
#include <chrono>
#include <cstdio>
#include <sstream>

using namespace vietgpt;
namespace {
constexpr wchar_t HostClass[] = L"VietGPT.Windows.Host";
constexpr wchar_t TestClass[] = L"VietGPT.Windows.TestInput";
constexpr wchar_t PersonalClass[] = L"VietGPT.Windows.Personal";
constexpr UINT TrayMessage = WM_APP + 1, StatusMessage = WM_APP + 2;
constexpr UINT PersonalFlush = WM_APP + 3, PersonalUpdated = WM_APP + 4, PersonalReload = WM_APP + 5;
constexpr UINT IntegrationStart = WM_APP + 6;
constexpr UINT PolicyStatus = WM_APP + 7;
// Allowed through UIPI: a normal-privilege CLI can reach a host started as administrator.
constexpr UINT QuitRequest = WM_APP + 8;
constexpr UINT LogEvent = WM_APP + 9;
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
HINSTANCE instance;
HWND hostWindow{}, testWindow{}, testEdit{}, testPassword{};
HHOOK keyboardHook{}, mouseHook{};
HWINEVENTHOOK focusHook{}, foregroundHook{};
HICON vietnameseIcon{}, englishIcon{};
HFONT uiFont{};
NOTIFYICONDATAW tray{};
Composition composition;
bool enabled = true, failed = false, testOnly = false;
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
bool suppressed[256]{};
HWND lastForeground{}, lastFocus{};
unsigned long long lastEpoch = 0;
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
void refreshPersonalWindow();
void openPersonalWindow();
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
void applyPersonal(const PersonalData& data) {
    for (const auto& word : personalData.protectedWords)
        if (!data.protectedWords.count(word)) composition.corrector.exceptions.erase(word);
    personalData = data;
    composition.corrector.personalProtected = data.protectedWords;
    composition.corrector.personalRules = data.replacements;
    composition.corrector.dismissedReviews = data.dismissedReviews;
    composition.corrector.novelInference = data.learning;
    composition.corrector.personalWords.clear();
    for (const auto& entry : data.replacements) composition.corrector.personalWords.insert(lower(entry.second));
    // Saves happen while typing continues: only evidence the new choices invalidate is dropped.
    const auto& left = composition.leftContext;
    if (std::any_of(left.begin(), left.end(), [](const std::wstring& word) { return composition.corrector.excludedWord(word); }))
        composition.leftContext.clear();
}
void queueUndoLearning(const std::wstring& word) {
    if ((testOnly && !integrationLearningTest) || elevatedHost || !personalData.learning || word.empty() || word.size() > 32) return;
    if (pendingLearning.size() >= 64) { learningQueueOverflow = true; PostMessageW(hostWindow, PersonalFlush, 0, 0); return; }
    pendingLearning.push_back({PersonalOp::Undo, normalize(word)});
    PostMessageW(hostWindow, PersonalFlush, 0, 0);
}
void queueAutomaticPair(const std::wstring& source, const std::wstring& target) {
    if ((testOnly && !integrationLearningTest) || elevatedHost || !personalData.learning) return;
    try {
        auto normalizedSource = personalWord(source), normalizedTarget = personalWord(target, true);
        if (normalizedSource == normalizedTarget) return;
        auto existing = personalData.replacements.find(normalizedSource);
        if (existing != personalData.replacements.end() && existing->second == normalizedTarget) return;
        // A context-only correction must not become an unconditional personal rule.
        if (composition.corrector.correct(normalizedSource) != normalizedTarget) return;
        if (pendingLearning.size() >= 64) {
            learningQueueOverflow = true; PostMessageW(hostWindow, PersonalFlush, 0, 0); return;
        }
        pendingLearning.push_back({PersonalOp::AutoReplace, normalizedSource, normalizedTarget});
        ++counters.pairsQueued;
        PostMessageW(hostWindow, PersonalFlush, 0, 0);
    } catch (...) {
        // Tokens outside the personal-word contract are intentionally not recorded.
    }
}
void queueSuspicion(const std::wstring& source, const std::wstring& suggestion, const std::wstring& context) {
    if ((testOnly && !integrationLearningTest) || elevatedHost || !personalData.learning || source.empty() || suggestion.empty()) return;
    if (pendingLearning.size() >= 64) { learningQueueOverflow = true; PostMessageW(hostWindow, PersonalFlush, 0, 0); return; }
    try {
        PersonalMutation mutation{PersonalOp::Review, personalWord(source), personalWord(suggestion, true)};
        if (personalData.dismissedReviews.count({mutation.source, mutation.target})) return;
        mutation.context = personalContext(context);
        pendingLearning.push_back(std::move(mutation));
        ++counters.reviewsQueued;
        PostMessageW(hostWindow, PersonalFlush, 0, 0);
    } catch (...) {
        // Only validated, bounded tokens/context may enter the review queue.
    }
}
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
char hookErrorText[96]{};
ULONGLONG permitAge() {
    const ULONGLONG now = GetTickCount64(), published = permitTime.load();
    return now > published ? now - published : 0;
}
void wakeWorker() {
    if (workerIdle.load(std::memory_order_relaxed) && workerWake) SetEvent(workerWake);
}

void output(const std::string& text) {
    DWORD written = 0;
    HANDLE handle = GetStdHandle(STD_OUTPUT_HANDLE);
    if (handle && handle != INVALID_HANDLE_VALUE) WriteFile(handle, text.data(), DWORD(text.size()), &written, nullptr);
}
void invalidate() { permitFlags.store(0); focusEpoch.fetch_add(1); wakeWorker(); }
bool scintillaSuggestionWindow(HWND hwnd, HWND focus, DWORD thread) {
    if (!hwnd || !focus || !thread || GetWindowThreadProcessId(hwnd, nullptr) != thread) return false;
    HWND popup = GetParent(hwnd);
    wchar_t listClass[100]{}, popupClass[100]{};
    return GetClassNameW(hwnd, listClass, 100) && wcscmp(listClass, L"ListBox") == 0 &&
        GetClassNameW(popup, popupClass, 100) && wcscmp(popupClass, L"ListBoxX") == 0 &&
        // Win32 promotes a popup's child-window owner to its top-level frame.
        GetWindow(popup, GW_OWNER) == GetAncestor(focus, GA_ROOT);
}
void CALLBACK focusChanged(HWINEVENTHOOK, DWORD event, HWND hwnd, LONG object, LONG child, DWORD, DWORD) {
    if (event == EVENT_OBJECT_FOCUS && hwnd) {
        HWND foreground = GetForegroundWindow();
        DWORD foregroundProcess{}, eventProcess{};
        GetWindowThreadProcessId(foreground, &foregroundProcess);
        GetWindowThreadProcessId(hwnd, &eventProcess);
        if (!focusEventConcernsForeground(foreground != nullptr, eventProcess, foregroundProcess,
                                          GetAncestor(hwnd, GA_ROOT) == foreground)) {
            ++counters.focusEventsIgnored;
            return;
        }
    }
    // Scintilla's autocomplete ListBox reports focus on its selected item,
    // while native keyboard focus remains in the editor. Keep composition only
    // for this identified popup owned by the recently classified editor.
    if (event == EVENT_OBJECT_FOCUS && object == OBJID_CLIENT && child > 0 &&
        (permitFlags.load() & 4u) && permitEpoch.load() == focusEpoch.load() &&
        permitAge() < PermitMaxAgeMs && permitForeground.load() == GetForegroundWindow()) {
        HWND focus = permitFocus.load();
        DWORD thread = GetWindowThreadProcessId(GetForegroundWindow(), nullptr);
        GUITHREADINFO info{sizeof(info)};
        if (thread && GetGUIThreadInfo(thread, &info) && info.hwndFocus == focus &&
            scintillaSuggestionWindow(hwnd, focus, thread)) return;
    }
    invalidate();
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
DWORD hostIntegrity();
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

// Reads only the read-only attribute of the whole document range, never its text.
// `known`/`readOnly` stay untouched when the document range is unavailable.
void documentReadOnly(IUIAutomationTextPattern* pattern, bool& known, bool& readOnly) {
    IUIAutomationTextRange* range{};
    if (FAILED(pattern->get_DocumentRange(&range)) || !range) { if (range) range->Release(); return; }
    VARIANT attribute; VariantInit(&attribute);
    known = SUCCEEDED(range->GetAttributeValue(TextReadOnlyAttribute, &attribute)) && attribute.vt == VT_BOOL;
    if (known) readOnly = attribute.boolVal != VARIANT_FALSE;
    VariantClear(&attribute); range->Release();
}

InputMetadata inputMetadata(IUIAutomation* automation, IUIAutomationElement* element, DWORD pid, const std::wstring& processName,
                            HWND focus, std::wstring* diagnosticId = nullptr) {
    InputMetadata m;
    BOOL password = TRUE, focused = FALSE, active = FALSE;
    int type = 0, elementPid = 0;
    m.known = SUCCEEDED(element->get_CurrentIsPassword(&password)) &&
              SUCCEEDED(element->get_CurrentHasKeyboardFocus(&focused)) &&
              SUCCEEDED(element->get_CurrentIsEnabled(&active)) &&
              SUCCEEDED(element->get_CurrentProcessId(&elementPid)) &&
              SUCCEEDED(element->get_CurrentControlType(&type));
    m.password = password; m.focused = focused; m.enabled = active;
    m.controlType = type;
    m.sameProcess = DWORD(elementPid) == pid;
    m.standardTextControl = type == UIA_EditControlTypeId || type == UIA_DocumentControlTypeId;
    m.comboBoxControl = type == UIA_ComboBoxControlTypeId;
    m.groupControl = type == UIA_GroupControlTypeId;
    m.paneControl = type == UIA_PaneControlTypeId;
    m.zaloProcess = processName == L"zalo.exe";
    m.chromeProcess = processName == L"chrome.exe";
    m.wordProcess = processName == L"winword.exe";
    m.notepadPlusProcess = processName == L"notepad++.exe";
    if (!m.known || m.password || !m.focused || !m.enabled || !m.sameProcess) return m;
    if (m.wordProcess) {
        wchar_t focusClass[100]{};
        m.wordFocusClass = focus && GetClassNameW(focus, focusClass, 100) && wcscmp(focusClass, L"_WwG") == 0;
        IUIAutomationTreeWalker* walker{};
        IUIAutomationElement* current = element; current->AddRef();
        if (m.wordFocusClass && automation && SUCCEEDED(automation->get_ControlViewWalker(&walker)) && walker) {
            for (int depth = 0; current && depth < 12; ++depth) {
                CONTROLTYPEID currentType{}; int currentPid{};
                if (SUCCEEDED(current->get_CurrentControlType(&currentType)) &&
                    SUCCEEDED(current->get_CurrentProcessId(&currentPid)) && DWORD(currentPid) == pid &&
                    currentType == UIA_DocumentControlTypeId) {
                    m.wordDocument = true;
                    IUIAutomationTextPattern* textPattern{};
                    if (SUCCEEDED(current->GetCurrentPatternAs(UIA_TextPatternId, IID_IUIAutomationTextPattern,
                                                               reinterpret_cast<void**>(&textPattern))) && textPattern) {
                        m.textPattern = true;
                        documentReadOnly(textPattern, m.textReadOnlyKnown, m.textReadOnly);
                        textPattern->Release();
                    }
                    break;
                }
                IUIAutomationElement* parent{};
                if (FAILED(walker->GetParentElement(current, &parent))) parent = nullptr;
                current->Release(); current = parent;
            }
        }
        if (current) current->Release();
        if (walker) walker->Release();
    }
    if (m.paneControl && m.notepadPlusProcess) {
        UIA_HWND nativeHandle{};
        wchar_t className[100]{}; DWORD focusPid{};
        GetWindowThreadProcessId(focus, &focusPid);
        m.scintillaControl = focus && focusPid == pid && IsWindowEnabled(focus) &&
            GetClassNameW(focus, className, 100) && wcscmp(className, L"Scintilla") == 0 &&
            SUCCEEDED(element->get_CurrentNativeWindowHandle(&nativeHandle)) &&
            reinterpret_cast<HWND>(nativeHandle) == focus;
        if (!m.scintillaControl) return m;
        // Scintilla's documented scalar GET messages only. Never read document
        // text or send pointers across processes. This runs on the worker (or
        // explicit diagnostic), never in the low-level keyboard callback.
        // https://www.scintilla.org/ScintillaDoc.html
        constexpr UINT GetReadOnly = 2140, GetSelections = 2570;
        constexpr UINT GetSelectionMode = 2423, GetOvertype = 2187;
        auto query = [&](UINT message, DWORD_PTR& result) {
            return SendMessageTimeoutW(focus, message, 0, 0,
                SMTO_ABORTIFHUNG | SMTO_BLOCK | SMTO_ERRORONEXIT, 40, &result) != 0;
        };
        DWORD_PTR readOnly{}, selections{}, selectionMode{}, overtype{};
        m.scintillaStateKnown = query(GetReadOnly, readOnly) && query(GetSelections, selections) &&
                              query(GetSelectionMode, selectionMode) && query(GetOvertype, overtype) &&
                              readOnly <= 1 && overtype <= 1 && selectionMode <= 3 && selections >= 1;
        if (m.scintillaStateKnown) {
            m.scintillaReadOnly = readOnly != 0;
            m.scintillaSingleSelection = selections == 1;
            m.scintillaStreamSelection = selectionMode == 0;
            m.scintillaInsertMode = overtype == 0;
        }
        return m;
    }
    if ((m.groupControl && m.zaloProcess) || ((m.standardTextControl || m.comboBoxControl) && m.chromeProcess) || diagnosticId) {
        BSTR framework{}, id{};
        m.chromiumFramework = SUCCEEDED(element->get_CurrentFrameworkId(&framework)) &&
                              framework && wcscmp(framework, L"Chrome") == 0;
        bool idKnown = SUCCEEDED(element->get_CurrentAutomationId(&id)) && id;
        m.zaloRichInput = m.zaloProcess && idKnown && wcscmp(id, L"richInput") == 0;
        if (m.chromeProcess && type == UIA_EditControlTypeId && m.chromiumFramework &&
            idKnown && wcscmp(id, L"view_1012") == 0) {
            BSTR className{};
            m.chromeOmniboxControl = SUCCEEDED(element->get_CurrentClassName(&className)) &&
                                    className && wcscmp(className, L"OmniboxViewViews") == 0;
            SysFreeString(className);
        }
        if (diagnosticId && id) diagnosticId->assign(id, SysStringLen(id));
        SysFreeString(framework); SysFreeString(id);
    }
    if (!m.standardTextControl && !m.comboBoxControl && !(m.groupControl && m.zaloProcess && m.chromiumFramework && m.zaloRichInput) &&
        !(diagnosticId && m.groupControl && m.zaloProcess && m.chromiumFramework))
        return m;
    IUIAutomationValuePattern* pattern{};
    HRESULT hr = element->GetCurrentPatternAs(UIA_ValuePatternId, IID_IUIAutomationValuePattern,
                                              reinterpret_cast<void**>(&pattern));
    if (SUCCEEDED(hr) && pattern) {
        m.valuePattern = true;
        BOOL readOnly = TRUE;
        m.readOnlyKnown = SUCCEEDED(pattern->get_CurrentIsReadOnly(&readOnly));
        m.readOnly = readOnly;
    }
    if (m.comboBoxControl || (!m.valuePattern && (m.standardTextControl || diagnosticId))) {
        VARIANT available; VariantInit(&available);
        m.textEditPattern = SUCCEEDED(element->GetCurrentPropertyValue(UIA_IsTextEditPatternAvailablePropertyId, &available)) &&
                            available.vt == VT_BOOL && available.boolVal == VARIANT_TRUE;
        VariantClear(&available);
    }
    if (pattern) pattern->Release();
    if (!m.valuePattern && m.standardTextControl && m.textEditPattern) {
        IUIAutomationTextPattern* textPattern{};
        if (SUCCEEDED(element->GetCurrentPatternAs(UIA_TextPatternId, IID_IUIAutomationTextPattern,
                                                   reinterpret_cast<void**>(&textPattern))) && textPattern) {
            documentReadOnly(textPattern, m.textReadOnlyKnown, m.textReadOnly);
            textPattern->Release();
        }
    }
    if (!m.valuePattern && m.groupControl && m.zaloProcess && m.chromiumFramework &&
        (m.zaloRichInput || diagnosticId)) {
        VARIANT available; VariantInit(&available);
        m.valuePatternUnavailableKnown = SUCCEEDED(element->GetCurrentPropertyValue(UIA_IsValuePatternAvailablePropertyId, &available)) &&
                                         available.vt == VT_BOOL && available.boolVal == VARIANT_FALSE;
        VariantClear(&available);
        IUIAutomationLegacyIAccessiblePattern* legacy{};
        if (SUCCEEDED(element->GetCurrentPatternAs(UIA_LegacyIAccessiblePatternId, IID_IUIAutomationLegacyIAccessiblePattern,
                                                  reinterpret_cast<void**>(&legacy))) && legacy) {
            DWORD role{}, state{};
            m.legacyKnown = SUCCEEDED(legacy->get_CurrentRole(&role)) && SUCCEEDED(legacy->get_CurrentState(&state));
            m.legacyRole = role; m.legacyState = state;
        }
        if (legacy) legacy->Release();
    }
    return m;
}

// A user-invoked diagnostic. Only flags and an ASCII control identifier,
// without the control's value/name/text or clipboard data.
int inspectFocus() {
    CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    IUIAutomation* automation{};
    CoCreateInstance(CLSID_CUIAutomation, nullptr, CLSCTX_INPROC_SERVER, IID_IUIAutomation,
                     reinterpret_cast<void**>(&automation));
    HWND foreground = GetForegroundWindow();
    DWORD pid{}, thread = GetWindowThreadProcessId(foreground, &pid);
    GUITHREADINFO info{sizeof(info)};
    std::wstring processName;
    bool safeWindow = foreground && thread && GetGUIThreadInfo(thread, &info) && info.hwndFocus &&
                      !passwordStyle(info.hwndFocus) && processAllowed(pid, &processName);
    InputMetadata m;
    std::wstring automationId;
    IUIAutomationElement* element{};
    if (safeWindow && automation && SUCCEEDED(automation->GetFocusedElement(&element)) && element)
        m = inputMetadata(automation, element, pid, processName, info.hwndFocus, &automationId);
    bool textPattern = false, textReadOnlyKnown = false, textReadOnly = true;
    if (element && m.known && !m.password && m.focused && m.enabled && m.sameProcess && m.zaloProcess) {
        IUIAutomationTextPattern* pattern{};
        if (SUCCEEDED(element->GetCurrentPatternAs(UIA_TextPatternId, IID_IUIAutomationTextPattern,
                                                 reinterpret_cast<void**>(&pattern))) && pattern) {
            textPattern = true;
            documentReadOnly(pattern, textReadOnlyKnown, textReadOnly);
        }
        if (pattern) pattern->Release();
    }
    bool stable = foreground == GetForegroundWindow();
    GUITHREADINFO current{sizeof(current)};
    stable = stable && GetGUIThreadInfo(thread, &current) && current.hwndFocus == info.hwndFocus;
    std::ostringstream report;
    auto asciiMetadata = [](BSTR value) {
        std::string result;
        if (!value || SysStringLen(value) > 128) return std::string("<omitted>");
        for (UINT i = 0; i < SysStringLen(value); ++i) {
            wchar_t c = value[i];
            if (!((c >= L'a' && c <= L'z') || (c >= L'A' && c <= L'Z') ||
                  (c >= L'0' && c <= L'9') || c == L'_' || c == L'-' || c == L'.'))
                return std::string("<omitted>");
            result += char(c);
        }
        return result.empty() ? std::string("<empty>") : result;
    };
    std::string identifier;
    if (automationId.size() <= 128) {
        for (wchar_t c : automationId) {
            if (!((c >= L'a' && c <= L'z') || (c >= L'A' && c <= L'Z') ||
                  (c >= L'0' && c <= L'9') || c == L'_' || c == L'-' || c == L'.' || c == L':')) {
                identifier = "<omitted>"; break;
            }
            identifier += char(c);
        }
    } else identifier = "<omitted>";
    if (identifier.empty()) identifier = "<empty>";
    wchar_t focusClass[100]{};
    GetClassNameW(info.hwndFocus, focusClass, 100);
    std::string focusClassAscii;
    for (wchar_t c : std::wstring(focusClass))
        focusClassAscii += c <= 0x7f ? char(c) : '?';
    DWORD_PTR hostPolicy{};
    if (HWND host = FindWindowW(HostClass, nullptr))
    {
        SendMessageTimeoutW(host, PolicyStatus, 0, 0, SMTO_ABORTIFHUNG, 200, &hostPolicy);
    }
    report << "focus-metadata safe-window=" << safeWindow << " stable=" << stable
           << " known=" << m.known << " password=" << m.password << " focused=" << m.focused
           << " enabled=" << m.enabled << " same-process=" << m.sameProcess
           << " control-type=" << m.controlType
           << " standard-text=" << m.standardTextControl << " group=" << m.groupControl
           << " combo-box=" << m.comboBoxControl
           << " pane=" << m.paneControl << " notepad-plus=" << m.notepadPlusProcess
           << " scintilla=" << m.scintillaControl << " scintilla-state-known=" << m.scintillaStateKnown
           << " scintilla-readonly=" << m.scintillaReadOnly
           << " scintilla-single-selection=" << m.scintillaSingleSelection
           << " scintilla-stream-selection=" << m.scintillaStreamSelection
           << " scintilla-insert-mode=" << m.scintillaInsertMode
           << " zalo=" << m.zaloProcess << " chrome=" << m.chromiumFramework << " rich-input=" << m.zaloRichInput
           << " chrome-process=" << m.chromeProcess << " chrome-omnibox=" << m.chromeOmniboxControl
           << " word-process=" << m.wordProcess << " word-focus-class=" << m.wordFocusClass
           << " word-document=" << m.wordDocument
           << " automation-id=" << identifier
           << " value-pattern=" << m.valuePattern << " readonly-known=" << m.readOnlyKnown
           << " readonly=" << m.readOnly << " text-edit=" << m.textEditPattern
           << " text-edit-readonly-known=" << m.textReadOnlyKnown
           << " text-edit-readonly=" << m.textReadOnly
           << " generic-text-pattern=" << m.textPattern
           << " text-pattern=" << textPattern << " text-readonly-known=" << textReadOnlyKnown
           << " text-readonly=" << textReadOnly
           << " value-unavailable-known=" << m.valuePatternUnavailableKnown
           << " legacy-known=" << m.legacyKnown << " legacy-role=" << m.legacyRole << " legacy-state=" << m.legacyState
           << " permitted=" << (safeWindow && stable && editableInput(m))
           << " host-policy=" << hostPolicy << " focus-class=" << focusClassAscii;
    if (element && automation) {
        IUIAutomationTreeWalker* walker{};
        if (SUCCEEDED(automation->get_ControlViewWalker(&walker)) && walker) {
            IUIAutomationElement* current = element; current->AddRef();
            report << " ancestors=";
            for (int depth = 0; current && depth < 8; ++depth) {
                CONTROLTYPEID currentType{}; BSTR currentClass{}, framework{}; UIA_HWND native{};
                current->get_CurrentControlType(&currentType);
                current->get_CurrentClassName(&currentClass);
                current->get_CurrentFrameworkId(&framework);
                current->get_CurrentNativeWindowHandle(&native);
                report << (depth ? "," : "") << currentType << ":" << asciiMetadata(currentClass)
                       << ":" << asciiMetadata(framework) << ":" << (reinterpret_cast<HWND>(native) == info.hwndFocus);
                SysFreeString(currentClass); SysFreeString(framework);
                IUIAutomationElement* parent{};
                if (FAILED(walker->GetParentElement(current, &parent))) parent = nullptr;
                current->Release(); current = parent;
            }
            if (current) current->Release();
            walker->Release();
        }
    }
    report << '\n';
    output(report.str());
    if (element) element->Release();
    if (automation) automation->Release();
    CoUninitialize();
    return 0;
}

// All cross-process COM calls run off the hook thread. No value/text property
// is read. A stale or failed classification means pass-through.
void accessibilityWorker() {
    CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    IUIAutomation* automation{};
    HRESULT created = CoCreateInstance(CLSID_CUIAutomation, nullptr, CLSCTX_INPROC_SERVER, IID_IUIAutomation,
                                       reinterpret_cast<void**>(&automation));
    if (FAILED(created) || !automation) {
        char text[64]{};
        snprintf(text, sizeof(text), "uia.unavailable hr=0x%08lX", static_cast<unsigned long>(created));
        activityLog.write("ERROR", text);
    }
    std::wstring detailProcess; bool detailAllowed = false;
    while (workerRunning.load()) {
        ++counters.uiaRuns;
        auto epoch = focusEpoch.load();
        HWND foreground = GetForegroundWindow();
        DWORD pid{}, thread = GetWindowThreadProcessId(foreground, &pid);
        GUITHREADINFO info{sizeof(info)};
        std::wstring processName;
        bool allowed = foreground && thread && GetGUIThreadInfo(thread, &info) && info.hwndFocus &&
                       !passwordStyle(info.hwndFocus) && processAllowed(pid, &processName);
        bool reverseInline = false;
        bool scintilla = false;
        if (allowed && automation) {
            IUIAutomationElement* element{};
            allowed = SUCCEEDED(automation->GetFocusedElement(&element)) && element;
            if (!allowed) ++counters.uiaFailures;
            if (allowed) {
                auto metadata = inputMetadata(automation, element, pid, processName, info.hwndFocus);
                allowed = editableInput(metadata);
                reverseInline = reverseInlineReplacement(metadata);
                scintilla = allowed && metadata.paneControl && metadata.notepadPlusProcess && metadata.scintillaControl;
                element->Release();
            }
        } else allowed = false;
        GUITHREADINFO current{sizeof(current)};
        if (epoch == focusEpoch.load() && foreground == GetForegroundWindow() &&
            GetGUIThreadInfo(thread, &current) && current.hwndFocus == info.hwndFocus) {
            permitForeground.store(foreground); permitFocus.store(info.hwndFocus);
            permitEpoch.store(epoch); permitTime.store(GetTickCount64());
            permitFlags.store(allowed ? (1u | (reverseInline ? 2u : 0u) | (scintilla ? 4u : 0u)) : 0u);
        }
        // Opt-in support detail: executable name and decision, never titles or field contents.
        if (logDetail && (processName != detailProcess || allowed != detailAllowed)) {
            detailProcess = processName; detailAllowed = allowed;
            activityLog.write("DEBUG", "policy process=" + logUtf8(processName) + " allowed=" + (allowed ? "1" : "0"));
        }
        const ULONGLONG lastKey = lastKeyTick.load(std::memory_order_relaxed), now = GetTickCount64();
        if (now > lastKey && now - lastKey > ActiveWindowMs && epoch == focusEpoch.load()) {
            // Nobody is typing: stop waking the focused app 28 times a second. The flag goes
            // up before the epoch is read again, so a focus event either sees it or is seen.
            workerIdle.store(true);
            if (epoch == focusEpoch.load()) WaitForSingleObject(workerWake, sessionLocked.load() ? INFINITE : IdlePollMs);
            workerIdle.store(false);
        } else std::this_thread::sleep_for(std::chrono::milliseconds(ActivePollMs));
    }
    if (automation) automation->Release();
    CoUninitialize();
}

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
    swprintf_s(tray.szTip, L"VietGPT | %s | %s | Ctrl+Shift+Space",
               enabled ? (method ? L"VNI" : L"Telex") : L"English", composition.automatic ? L"Sửa lỗi bật" : L"Sửa lỗi tắt");
    Shell_NotifyIconW(NIM_MODIFY, &tray);
}
void failInjection() {
    PostMessageW(hostWindow, LogEvent, LogInputFailed, GetLastError());
    ++counters.injectFailed;
}
void failInput() {
    enabled = false; failed = true; composition.reset(); updateTray();
    tray.uFlags |= NIF_INFO;
    wcscpy_s(tray.szInfoTitle, L"VietGPT đã tạm tắt");
    wcscpy_s(tray.szInfo, L"Windows không nhận đủ phím thay thế. Bật lại bằng Ctrl+Shift+Space nếu ô nhập hỗ trợ.");
    tray.dwInfoFlags = NIIF_WARNING; Shell_NotifyIconW(NIM_MODIFY, &tray);
    tray.uFlags &= ~NIF_INFO;
}

bool replace(const std::wstring& before, const std::wstring& after, HWND foreground, bool reverseInline = false) {
    if (GetForegroundWindow() != foreground) { composition.reset(); ++counters.foregroundRaces; return false; }
    auto delta = difference(before, after);
    std::vector<INPUT> events;
    auto virtualKey = [&](WORD key, DWORD flags) {
        INPUT event{}; event.type = INPUT_KEYBOARD; event.ki.wVk = key;
        event.ki.dwFlags = flags; event.ki.dwExtraInfo = InjectionTag; events.push_back(event);
    };
    if (reverseInline && delta.backspaces) {
        // Backspace alone would only remove Chrome's selected suggestion,
        // leaving the old vowel behind. Extend its reverse selection over
        // our suffix, then delete once. With no suggestion this selects only
        // our suffix, including when text remains to the right of the caret.
        bool shiftHeld = (GetAsyncKeyState(VK_SHIFT) & 0x8000) != 0;
        if (!shiftHeld) virtualKey(VK_LSHIFT, 0);
        for (size_t i = 0; i < delta.backspaces; ++i) {
            virtualKey(VK_LEFT, KEYEVENTF_EXTENDEDKEY);
            virtualKey(VK_LEFT, KEYEVENTF_EXTENDEDKEY | KEYEVENTF_KEYUP);
        }
        if (!shiftHeld) virtualKey(VK_LSHIFT, KEYEVENTF_KEYUP);
        virtualKey(VK_BACK, 0); virtualKey(VK_BACK, KEYEVENTF_KEYUP);
    } else {
        for (size_t i = 0; i < delta.backspaces; ++i) { virtualKey(VK_BACK, 0); virtualKey(VK_BACK, KEYEVENTF_KEYUP); }
    }
    for (wchar_t c : delta.append) {
        INPUT event{}; event.type = INPUT_KEYBOARD; event.ki.wScan = c;
        event.ki.dwFlags = KEYEVENTF_UNICODE; event.ki.dwExtraInfo = InjectionTag; events.push_back(event);
        event.ki.dwFlags |= KEYEVENTF_KEYUP; events.push_back(event);
    }
    if (events.empty()) return true;
    if (SendInput(UINT(events.size()), events.data(), sizeof(INPUT)) != events.size()) { failInjection(); failInput(); return false; }
    ++counters.injected;
    return true;
}

bool eligible(HWND foreground, HWND focus, unsigned long long epoch, bool& reverseInline) {
    if (!focus || passwordStyle(focus)) { ++counters.policyDenied; return false; }
    wchar_t cls[100]{}; GetClassNameW(foreground, cls, 100);
    // Manager fields are explicit Unicode/literal data, never corrected by the global hook.
    if (wcscmp(cls, PersonalClass) == 0) return false;
    // The owned test editor is a known Win32 Edit, without COM warmup.
    if (wcscmp(cls, TestClass) == 0) {
        reverseInline = integrationTest && integrationInlineSelection;
        return focus == testEdit;
    }
    if (testOnly) return false;
    auto flags = permitFlags.load();
    if (permitEpoch.load() != epoch || permitForeground.load() != foreground || permitFocus.load() != focus) {
        ++counters.policyOtherFocus; return false;
    }
    if (permitAge() >= PermitMaxAgeMs) { ++counters.policyStale; return false; }
    if (!(flags & 1u)) { ++counters.policyDenied; return false; }
    reverseInline = (flags & 2u) != 0;
    return true;
}

// Windows silently removes a low-level hook that stays too slow, so its time is tracked.
struct HookTimer {
    LARGE_INTEGER start{};
    HookTimer() { QueryPerformanceCounter(&start); }
    ~HookTimer() {
        LARGE_INTEGER end{}; QueryPerformanceCounter(&end);
        if (!qpcFrequency.QuadPart) return;
        const auto micros = static_cast<unsigned long long>(end.QuadPart - start.QuadPart) * 1000000ULL /
                            static_cast<unsigned long long>(qpcFrequency.QuadPart);
        if (micros > counters.hookMaxMicros.load(std::memory_order_relaxed))
            counters.hookMaxMicros.store(micros, std::memory_order_relaxed);
        if (micros > HookSlowMicros) ++counters.hookSlow;
    }
};

LRESULT CALLBACK keyboard(int code, WPARAM message, LPARAM data) {
    if (code != HC_ACTION) return CallNextHookEx(keyboardHook, code, message, data);
    lastHookTick.store(GetTickCount(), std::memory_order_relaxed);
    HookTimer timer;
    auto key = reinterpret_cast<KBDLLHOOKSTRUCT*>(data);
    if (key->dwExtraInfo == InjectionTag) return CallNextHookEx(keyboardHook, code, message, data);
    // Keys sent by another program (password manager auto-type, remote tools) are still
    // composed, but never learned: they may be a password typed into an unrecognised field.
    // The integration harness drives typing with SendInput and must keep exercising learning.
    const bool foreignInjected = (key->flags & LLKHF_INJECTED) != 0 && !integrationTest;
    bool up = message == WM_KEYUP || message == WM_SYSKEYUP;
    if (key->vkCode < 256 && up && suppressed[key->vkCode]) { suppressed[key->vkCode] = false; return 1; }
    if (up) return CallNextHookEx(keyboardHook, code, message, data);
    ++counters.keys;
    lastKeyTick.store(GetTickCount64(), std::memory_order_relaxed);
    wakeWorker();
    auto pass = [&]() {
        composition.reset();
        // This key-down reaches the app, so its key-up must too or the key stays held down.
        if (key->vkCode < 256) suppressed[key->vkCode] = false;
        return CallNextHookEx(keyboardHook, code, message, data);
    };
    if (!enabled || key->vkCode == VK_PACKET || (key->flags & LLKHF_LOWER_IL_INJECTED)) { ++counters.passDisabled; return pass(); }
    bool control = (GetAsyncKeyState(VK_CONTROL) & 0x8000) != 0;
    bool alt = (GetAsyncKeyState(VK_MENU) & 0x8000) != 0;
    if (control || alt || (GetAsyncKeyState(VK_LWIN) & 0x8000) || (GetAsyncKeyState(VK_RWIN) & 0x8000)) { ++counters.passModifier; return pass(); }
    if (key->vkCode == VK_SHIFT || key->vkCode == VK_LSHIFT || key->vkCode == VK_RSHIFT || key->vkCode == VK_CAPITAL)
        return CallNextHookEx(keyboardHook, code, message, data);
    HWND foreground = GetForegroundWindow(); DWORD thread = GetWindowThreadProcessId(foreground, nullptr);
    GUITHREADINFO info{sizeof(info)};
    if (!thread || !GetGUIThreadInfo(thread, &info)) return pass();
    auto epoch = focusEpoch.load();
    if (lastForeground != foreground || lastFocus != info.hwndFocus || lastEpoch != epoch) {
        if (!composition.raw.empty()) ++counters.midWordResets;
        composition.reset();
    }
    lastForeground = foreground; lastFocus = info.hwndFocus; lastEpoch = epoch;
    bool reverseInline = false;
    if (!eligible(foreground, info.hwndFocus, epoch, reverseInline)) return pass();
    HKL layout = GetKeyboardLayout(thread);
    if (LOWORD(reinterpret_cast<ULONG_PTR>(layout)) != 0x0409) { ++counters.passLayout; return pass(); }
    if (info.flags & (GUI_INMENUMODE | GUI_INMOVESIZE | GUI_POPUPMENUMODE | GUI_SYSTEMMENUMODE)) { ++counters.passMenu; return pass(); }
    try {
        if (key->vkCode == VK_BACK) {
            if (!composition.undoAfter.empty()) {
                auto after = composition.undoBefore;
                auto before = composition.undoAfter;
                auto learned = composition.undoBefore.substr(0, composition.undoBefore.size() - 1);
                composition.rememberUndo(); composition.reset();
                ++counters.undos;
                // A failed replacement must not swallow the key: nothing was changed.
                if (!replace(before, after, foreground, reverseInline)) return pass();
                if (!foreignInjected) queueUndoLearning(learned);
            } else if (!composition.word.empty()) {
                auto before = composition.word;
                auto after = composition.backspace();
                if (!replace(before, after, foreground, reverseInline)) return pass();
            } else return pass();
        } else if ((key->vkCode == VK_RETURN || key->vkCode == VK_TAB) && !composition.raw.empty()) {
            auto before = composition.word;
            auto after = composition.finish();
            ++counters.boundaries;
            if (before == after || !replace(before, after, foreground, reverseInline))
                return CallNextHookEx(keyboardHook, code, message, data);
            // The held key could overtake the replacement, so resend it after.
            // Only key-down: the physical key-up still passes through and stays paired.
            INPUT event{}; event.type = INPUT_KEYBOARD;
            event.ki.wVk = WORD(key->vkCode); event.ki.wScan = WORD(key->scanCode);
            event.ki.dwFlags = (key->flags & LLKHF_EXTENDED) ? KEYEVENTF_EXTENDEDKEY : 0;
            event.ki.dwExtraInfo = InjectionTag;
            if (SendInput(1, &event, sizeof(INPUT)) != 1) {
                failInjection(); failInput(); return CallNextHookEx(keyboardHook, code, message, data);
            }
            return 1;
        } else {
            BYTE state[256]{};
            state[VK_SHIFT] = (GetAsyncKeyState(VK_SHIFT) & 0x8000) ? 0x80 : 0;
            state[VK_CAPITAL] = BYTE(GetKeyState(VK_CAPITAL) & 1);
            wchar_t chars[4]{};
            int count = ToUnicodeEx(key->vkCode, key->scanCode, state, chars, 4, 4, layout);
            if (count != 1 || chars[0] < 32 || chars[0] > 126) { ++counters.passNotText; return pass(); }
            wchar_t c = chars[0];
            composition.engine.shift = state[VK_SHIFT] != 0;
            composition.engine.caps = state[VK_CAPITAL] != 0;
            auto before = composition.word;
            bool boundary = c == L' ' || wcschr(L".,!?;:()[]{}\"'", c);
            auto after = boundary ? composition.boundary(c) : composition.key(c);
            ++counters.composed;
            if (boundary) ++counters.boundaries;
            if (!replace(before, after, foreground, reverseInline)) return pass();
            if (boundary && !composition.undoAfter.empty()) {
                ++counters.corrections;
                auto source = composition.undoBefore.substr(0, composition.undoBefore.size() - 1);
                auto target = composition.undoAfter.substr(0, composition.undoAfter.size() - 1);
                if (!foreignInjected) queueAutomaticPair(source, target);
            } else if (boundary && !composition.reviewSource.empty() && !foreignInjected) {
                queueSuspicion(composition.reviewSource, composition.reviewSuggestion, composition.reviewContext);
            }
        }
        if (key->vkCode < 256) suppressed[key->vkCode] = true;
        return 1;
    } catch (const std::exception& error) {
        // Engine messages are fixed strings without user text. Logged after the callback returns.
        ++counters.hookExceptions;
        lstrcpynA(hookErrorText, error.what(), sizeof(hookErrorText));
        PostMessageW(hostWindow, LogEvent, LogHookException, 0);
        failInput(); return CallNextHookEx(keyboardHook, code, message, data);
    } catch (...) {
        ++counters.hookExceptions;
        lstrcpynA(hookErrorText, "unknown exception", sizeof(hookErrorText));
        PostMessageW(hostWindow, LogEvent, LogHookException, 0);
        failInput(); return CallNextHookEx(keyboardHook, code, message, data);
    }
}

LRESULT CALLBACK mouse(int code, WPARAM message, LPARAM data) {
    lastHookTick.store(GetTickCount(), std::memory_order_relaxed);
    if (code == HC_ACTION && (message == WM_LBUTTONDOWN || message == WM_RBUTTONDOWN || message == WM_MBUTTONDOWN || message == WM_MOUSEWHEEL))
        composition.reset();
    return CallNextHookEx(mouseHook, code, message, data);
}

// Windows removes a slow low-level hook without telling anyone. The tray would still say
// "V" while typing stopped working, so input the hooks missed triggers a reinstall.
void reinstallHooks(const char* reason, DWORD lagMs) {
    // Both chains are only touched between messages, so no event can be handled twice.
    HHOOK newKeyboard = SetWindowsHookExW(WH_KEYBOARD_LL, keyboard, instance, 0);
    HHOOK newMouse = SetWindowsHookExW(WH_MOUSE_LL, mouse, instance, 0);
    const DWORD error = GetLastError();
    if (newKeyboard) { if (keyboardHook) UnhookWindowsHookEx(keyboardHook); keyboardHook = newKeyboard; }
    if (newMouse) { if (mouseHook) UnhookWindowsHookEx(mouseHook); mouseHook = newMouse; }
    composition.reset();
    lastHookTick.store(GetTickCount());
    const auto count = ++counters.hookReinstalls;
    const std::string detail = std::string(" reason=") + reason + " lag_ms=" + std::to_string(lagMs) + " count=" + std::to_string(count);
    if (!newKeyboard || !newMouse) activityLog.write("ERROR", "hook.reinstall_failed error=" + std::to_string(error) + detail);
    // A host below an elevated foreground app legitimately misses its input: keep this quiet.
    else if (count <= 3) activityLog.write("INFO", "hook.reinstall" + detail);
}
void logStats(const char* reason) {
    static unsigned long long loggedKeys = ~0ULL;
    const auto keys = counters.keys.load();
    if (keys == loggedKeys) return;
    loggedKeys = keys;
    const auto n = [](const HostCounters::Count& value) { return std::to_string(value.load()); };
    activityLog.write("INFO", std::string("stats reason=") + reason + " keys=" + n(counters.keys) + " composed=" + n(counters.composed) +
        " boundaries=" + n(counters.boundaries) + " corrections=" + n(counters.corrections) + " undos=" + n(counters.undos) +
        " pairs=" + n(counters.pairsQueued) + " reviews=" + n(counters.reviewsQueued) +
        " pass_disabled=" + n(counters.passDisabled) + " pass_modifier=" + n(counters.passModifier) + " pass_not_text=" + n(counters.passNotText) +
        " pass_layout=" + n(counters.passLayout) + " pass_menu=" + n(counters.passMenu) +
        " policy_denied=" + n(counters.policyDenied) + " policy_stale=" + n(counters.policyStale) + " policy_other_focus=" + n(counters.policyOtherFocus) +
        " mid_word_resets=" + n(counters.midWordResets) + " focus_ignored=" + n(counters.focusEventsIgnored) +
        " injected=" + n(counters.injected) + " inject_failed=" + n(counters.injectFailed) +
        " foreground_races=" + n(counters.foregroundRaces) + " hook_exceptions=" + n(counters.hookExceptions) +
        " hook_slow=" + n(counters.hookSlow) + " hook_max_us=" + n(counters.hookMaxMicros) + " hook_reinstalls=" + n(counters.hookReinstalls) +
        " uia_runs=" + n(counters.uiaRuns) + " uia_failures=" + n(counters.uiaFailures) +
        " reinstalls_skipped=" + n(counters.reinstallsSkipped));
}
// Windows does not deliver input aimed at a higher-integrity window to this hook, so the
// watchdog's lag there is expected, not a removed hook. A token that cannot be read counts as higher.
bool foregroundAboveHost() {
    DWORD pid{}; GetWindowThreadProcessId(GetForegroundWindow(), &pid);
    if (!pid) return false;
    HANDLE process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (!process) return true;
    const bool above = integrity(process) > hostIntegrity();
    CloseHandle(process);
    return above;
}
void watchdogTick() {
    static ULONGLONG lastReinstall = 0, lastStats = GetTickCount64();
    const ULONGLONG now = GetTickCount64();
    LASTINPUTINFO input{sizeof(input)};
    if (GetLastInputInfo(&input)) {
        const DWORD lag = input.dwTime - lastHookTick.load();
        // Signed compare: input older than the last hook call wraps to a huge DWORD.
        if (static_cast<LONG>(lag) > static_cast<LONG>(HookLagMs) && now - lastReinstall >= ReinstallGapMs) {
            // Checked again every tick, so a hook that really died is reinstalled once that window leaves.
            if (foregroundAboveHost()) ++counters.reinstallsSkipped;
            else { lastReinstall = now; reinstallHooks("input-lag", lag); }
        }
    }
    if (now - lastStats >= StatsEveryMs) { lastStats = now; logStats("periodic"); }
}
void logMode() {
    activityLog.write("INFO", std::string("mode enabled=") + (enabled ? "1" : "0") + " method=" + (method ? "vni" : "telex") +
                              " autocorrect=" + (composition.automatic ? "1" : "0") + " learning=" + (personalData.learning ? "1" : "0"));
}
void openActivityLog() {
    // ShellExecute from an elevated host would run the HKCU file handler as administrator.
    if (elevatedHost) {
        MessageBoxW(hostWindow, L"VietGPT đang chạy với quyền quản trị nên không ghi nhật ký.\n"
                                L"Chạy VietGPT bằng quyền thường để có nhật ký hoạt động.",
                    L"Bàn phím VietGPT", MB_ICONINFORMATION);
        return;
    }
    const auto& file = activityLog.path();
    if (file.empty()) return;
    const auto target = fileExists(file) ? file : file.substr(0, file.find_last_of(L"\\/"));
    ShellExecuteW(nullptr, L"open", target.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
}

std::wstring startupPath() {
    PWSTR folder{}; std::wstring result;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_Startup, 0, nullptr, &folder))) {
        result = std::wstring(folder) + L"\\Ban phim VietGPT.lnk"; CoTaskMemFree(folder);
    }
    return result;
}
bool shortcut(REFKNOWNFOLDERID folderId, bool remove) {
    PWSTR folder{};
    if (FAILED(SHGetKnownFolderPath(folderId, 0, nullptr, &folder))) return false;
    std::wstring path = std::wstring(folder) + L"\\Ban phim VietGPT.lnk";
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
            link->SetDescription(L"Bàn phím VietGPT — Telex/VNI local");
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
    link->SetDescription(L"Bàn phím VietGPT — Telex/VNI local");
    IPersistFile* persist{};
    if (SUCCEEDED(link->QueryInterface(IID_IPersistFile, reinterpret_cast<void**>(&persist)))) {
        persist->Save(path.c_str(), TRUE); persist->Release();
    }
    link->Release();
}

LRESULT CALLBACK testProcedure(HWND window, UINT message, WPARAM wparam, LPARAM lparam) {
    if (message == WM_CREATE) {
        HWND title = CreateWindowW(L"STATIC", L"Thử bộ gõ Windows: gõ tooi dduowcj gox tieengs Vieetj rồi Space.", WS_CHILD | WS_VISIBLE,
                                   20, 18, 740, 34, window, nullptr, instance, nullptr);
        testEdit = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"", WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_MULTILINE | ES_AUTOVSCROLL | WS_VSCROLL,
                                   20, 60, 740, 225, window, reinterpret_cast<HMENU>(101), instance, nullptr);
        HWND label = CreateWindowW(L"STATIC", L"Ô kiểm tra bảo vệ mật khẩu (chỉ nhập chuỗi thử, không nhập mật khẩu thật):", WS_CHILD | WS_VISIBLE,
                                    20, 300, 740, 25, window, nullptr, instance, nullptr);
        testPassword = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"", WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_PASSWORD | ES_AUTOHSCROLL,
                                      20, 332, 740, 34, window, reinterpret_cast<HMENU>(102), instance, nullptr);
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
    if (!testWindow) testWindow = CreateWindowExW(0, TestClass, L"VietGPT — Thử gõ Windows", WS_OVERLAPPEDWINDOW,
                                                   CW_USEDEFAULT, CW_USEDEFAULT, 800, 510, nullptr, nullptr, instance, nullptr);
    ShowWindow(testWindow, SW_SHOW);
    // The first ShowWindow may obey a launcher's SW_HIDE startup setting.
    // This is an explicitly requested interactive editor, so make it visible.
    ShowWindow(testWindow, SW_RESTORE); SetForegroundWindow(testWindow); SetFocus(testEdit);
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
        personalCheck = create(L"BUTTON", L"Học và lưu hàng chờ xem xét (local)", BS_AUTOCHECKBOX | WS_TABSTOP, 20, 50, 690, 28, 204);
        create(L"STATIC", L"Các lựa chọn đã học / giữ nguyên", 0, 20, 86, 720, 22, 0);
        personalList = create(L"LISTBOX", L"", WS_BORDER | WS_VSCROLL | LBS_NOTIFY | WS_TABSTOP, 20, 110, 720, 100, 205);
        create(L"STATIC", L"Bảng từ nghi ngờ:  Từ gõ  →  Gợi ý  |  Ngữ cảnh trái", 0, 20, 222, 450, 22, 0);
        create(L"STATIC", L"Đã loại khỏi hàng chờ", 0, 485, 222, 255, 22, 0);
        personalReviewList = create(L"LISTBOX", L"", WS_BORDER | WS_VSCROLL | LBS_NOTIFY | WS_TABSTOP, 20, 246, 450, 125, 210);
        personalDismissedList = create(L"LISTBOX", L"", WS_BORDER | WS_VSCROLL | LBS_NOTIFY | WS_TABSTOP, 485, 246, 255, 125, 212);
        create(L"STATIC", L"Từ sai / từ muốn giữ nguyên (Unicode):", 0, 20, 383, 350, 25, 0);
        personalSource = create(L"EDIT", L"", ES_AUTOHSCROLL | WS_TABSTOP, 20, 411, 340, 32, 206);
        create(L"STATIC", L"Từ đúng (Unicode):", 0, 390, 383, 350, 25, 0);
        personalTarget = create(L"EDIT", L"", ES_AUTOHSCROLL | WS_TABSTOP, 390, 411, 350, 32, 207);
        SendMessageW(personalSource, EM_SETLIMITTEXT, 32, 0); SendMessageW(personalTarget, EM_SETLIMITTEXT, 32, 0);
        create(L"BUTTON", L"Cho phép học cặp này", WS_TABSTOP, 20, 459, 205, 36, 201);
        create(L"BUTTON", L"Không tự sửa từ này", WS_TABSTOP, 235, 459, 225, 36, 202);
        create(L"BUTTON", L"Xóa lựa chọn đã học", WS_TABSTOP, 470, 459, 270, 36, 203);
        create(L"BUTTON", L"Bỏ khỏi hàng chờ", WS_TABSTOP, 470, 505, 130, 34, 211);
        create(L"BUTTON", L"Gợi ý lại", WS_TABSTOP, 610, 505, 130, 34, 213);
        personalMessage = create(L"STATIC", L"", 0, 20, 511, 430, 30, 208);
        create(L"STATIC", L"File local (chọn/copy đường dẫn trong ô dưới):", 0, 20, 552, 720, 24, 0);
        create(L"EDIT", personalPath.c_str(), ES_READONLY | ES_AUTOHSCROLL | WS_TABSTOP, 20, 580, 720, 26, 209);
        create(L"STATIC", L"Chọn một hàng nghi ngờ để điền sẵn; sửa gợi ý nếu cần rồi cho phép học.", 0, 20, 616, 720, 24, 0);
        return 0;
    }
    if (message == WM_COMMAND) {
        int command = LOWORD(wparam);
        try {
            if (command == 210 && HIWORD(wparam) == LBN_SELCHANGE) {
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
            if (command == 201) {
                mutation = {PersonalOp::Replace, personalWord(personalField(personalSource)), personalWord(personalField(personalTarget), true)};
                if (composition.corrector.words.count(mutation.source) || composition.corrector.english.count(mutation.source))
                    throw std::runtime_error("Keep valid dictionary/English words unchanged");
                focusSelection = int(SendMessageW(personalReviewList, LB_GETCURSEL, 0, 0));
                if (focusSelection != LB_ERR && size_t(focusSelection) < personalReviewRows.size() &&
                    personalReviewRows[size_t(focusSelection)] == mutation.source)
                    focusTarget = PersonalFocusTarget::Review;
            } else if (command == 202) {
                mutation = {PersonalOp::Protect, personalWord(personalField(personalSource))};
                focusSelection = int(SendMessageW(personalReviewList, LB_GETCURSEL, 0, 0));
                if (focusSelection != LB_ERR && size_t(focusSelection) < personalReviewRows.size() &&
                    personalReviewRows[size_t(focusSelection)] == mutation.source)
                    focusTarget = PersonalFocusTarget::Review;
            }
            else if (command == 203) {
                auto selection = SendMessageW(personalList, LB_GETCURSEL, 0, 0);
                if (selection == LB_ERR || size_t(selection) >= personalRows.size()) return 0;
                mutation = {PersonalOp::Forget, personalRows[size_t(selection)]};
                focusTarget = PersonalFocusTarget::Learned; focusSelection = int(selection);
            } else if (command == 204) {
                mutation.kind = PersonalOp::Learning; mutation.learning = SendMessageW(personalCheck, BM_GETCHECK, 0, 0) == BST_CHECKED;
            } else if (command == 211) {
                auto selection = SendMessageW(personalReviewList, LB_GETCURSEL, 0, 0);
                if (selection == LB_ERR || size_t(selection) >= personalReviewRows.size()) return 0;
                mutation = {PersonalOp::DismissReview, personalReviewRows[size_t(selection)]};
            } else if (command == 213) {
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
    if (!personalWindow) personalWindow = CreateWindowExW(0, PersonalClass, L"VietGPT — Từ điển cá nhân", WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX,
        0, 0, 790, 690, nullptr, nullptr, instance, nullptr);
    centerPersonalWindow();
    refreshPersonalWindow(); ShowWindow(personalWindow, SW_SHOW); ShowWindow(personalWindow, SW_RESTORE); SetForegroundWindow(personalWindow); SetFocus(personalSource);
}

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
        SendMessageW(personalWindow, WM_COMMAND, MAKEWPARAM(210, LBN_SELCHANGE), reinterpret_cast<LPARAM>(personalReviewList));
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
            chooseReview(201); return;
        case 2:
            if (waitFor(personalFocusRequest.target == PersonalFocusTarget::None && personalReviewRows.size() == 2)) { --integrationStage; return; }
            require(GetFocus() == personalReviewList && SendMessageW(personalReviewList, LB_GETCURSEL, 0, 0) == 0,
                    "approve did not focus the next review");
            require(fieldText(personalSource) == personalReviewRows[0], "approve did not load the next review");
            integrationChecks += 2; chooseReview(202); return;
        case 3:
            if (waitFor(personalFocusRequest.target == PersonalFocusTarget::None && personalReviewRows.size() == 1)) { --integrationStage; return; }
            require(GetFocus() == personalReviewList && SendMessageW(personalReviewList, LB_GETCURSEL, 0, 0) == 0,
                    "protect did not focus the next review");
            require(fieldText(personalSource) == personalReviewRows[0], "protect did not load the next review");
            integrationChecks += 2;
            {
                int last = int(personalRows.size()) - 1;
                require(last >= 0, "learned list is empty");
                SendMessageW(personalList, LB_SETCURSEL, last, 0); SetFocus(GetDlgItem(personalWindow, 203));
                SendMessageW(personalWindow, WM_COMMAND, 203, reinterpret_cast<LPARAM>(GetDlgItem(personalWindow, 203)));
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
            KillTimer(hostWindow, 98); PostMessageW(hostWindow, WM_CLOSE, 0, 0); return;
        }
    } catch (const std::exception& error) {
        personalFocusTestFailed = true;
        output(std::string("Personal manager focus integration failed: ") + error.what() + "\n");
        KillTimer(hostWindow, 98); PostMessageW(hostWindow, WM_CLOSE, 0, 0);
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
            KillTimer(hostWindow, 99); PostMessageW(hostWindow, WM_CLOSE, 0, 0); return;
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
            KillTimer(hostWindow, 99); PostMessageW(hostWindow, WM_CLOSE, 0, 0); return;
        }
    } catch (const std::exception& error) {
        output(std::string("Learning integration failed: ") + error.what() + "\n");
        KillTimer(hostWindow, 99); PostQuitMessage(10);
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
            KillTimer(hostWindow, 99); PostMessageW(hostWindow, WM_CLOSE, 0, 0); return;
        }
    } catch (const std::exception& error) {
        output(std::string("Windows input integration failed: ") + error.what() + "\n");
        KillTimer(hostWindow, 99); PostQuitMessage(10);
    }
}

void menu() {
    HMENU popup = CreatePopupMenu();
    AppendMenuW(popup, MF_STRING | (enabled ? MF_CHECKED : 0), Toggle, L"Bật tiếng Việt\tCtrl+Shift+Space");
    AppendMenuW(popup, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(popup, MF_STRING | (!method ? MF_CHECKED : 0), Telex, L"Telex");
    AppendMenuW(popup, MF_STRING | (method ? MF_CHECKED : 0), Vni, L"VNI");
    AppendMenuW(popup, MF_STRING | (composition.automatic ? MF_CHECKED : 0), AutoCorrect, L"Tự sửa lỗi đã xác nhận");
    AppendMenuW(popup, MF_STRING | (personalData.learning ? MF_CHECKED : 0), LearningToggle, L"Học và lưu hàng chờ xem xét (local)");
    AppendMenuW(popup, MF_STRING, PersonalManager, L"Từ điển cá nhân...");
    AppendMenuW(popup, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(popup, MF_STRING, Playground, L"Mở ô thử gõ Windows");
    auto path = startupPath(); bool autostart = !path.empty() && GetFileAttributesW(path.c_str()) != INVALID_FILE_ATTRIBUTES;
    AppendMenuW(popup, MF_STRING | (autostart ? MF_CHECKED : 0), Startup, L"Khởi động cùng Windows");
    AppendMenuW(popup, MF_STRING | (activityLog.path().empty() ? MF_GRAYED : 0), OpenLog, L"Mở nhật ký hoạt động");
    AppendMenuW(popup, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(popup, MF_STRING, Quit, L"Thoát\tCtrl+Shift+F12");
    POINT point; GetCursorPos(&point); SetForegroundWindow(hostWindow);
    int item = TrackPopupMenu(popup, TPM_RETURNCMD | TPM_RIGHTBUTTON, point.x, point.y, 0, hostWindow, nullptr);
    DestroyMenu(popup); PostMessageW(hostWindow, WM_NULL, 0, 0);
    if (item) PostMessageW(hostWindow, WM_COMMAND, item, 0);
}

LRESULT CALLBACK hostProcedure(HWND window, UINT message, WPARAM wparam, LPARAM lparam) {
    if (message == PolicyStatus) {
        DWORD thread = GetWindowThreadProcessId(GetForegroundWindow(), nullptr);
        GUITHREADINFO info{sizeof(info)};
        return (permitFlags.load() & 1u) | (permitAge() < PermitMaxAgeMs ? 2u : 0u) |
            (permitEpoch.load() == focusEpoch.load() ? 4u : 0u) |
            (permitForeground.load() == GetForegroundWindow() ? 8u : 0u) |
            (thread && GetGUIThreadInfo(thread, &info) && permitFocus.load() == info.hwndFocus ? 16u : 0u);
    }
    if (message == QuitRequest) { DestroyWindow(window); return 0; }
    if (message == LogEvent) {
        if (wparam == LogInputFailed) activityLog.write("ERROR", "input.send_failed error=" + std::to_string(lparam));
        else if (wparam == LogHookException) activityLog.write("ERROR", std::string("hook.exception message=\"") + hookErrorText + "\"");
        return 0;
    }
    if (message == WM_POWERBROADCAST) {
        // A hook often does not survive sleep; nothing would report that.
        if (wparam == PBT_APMRESUMEAUTOMATIC || wparam == PBT_APMRESUMESUSPEND) {
            activityLog.write("INFO", "power.resume");
            reinstallHooks("resume", 0); invalidate();
        }
        return TRUE;
    }
    if (message == WM_WTSSESSION_CHANGE) {
        // invalidate() revokes the permit and wakes the worker, so typing after unlock gets a fresh one.
        if (wparam == WTS_SESSION_LOCK) { sessionLocked.store(true); invalidate(); }
        else if (wparam == WTS_SESSION_UNLOCK) { sessionLocked.store(false); invalidate(); }
        return 0;
    }
    if (message == WM_TIMER && wparam == WatchdogTimer) { watchdogTick(); return 0; }
    if (message == IntegrationStart) {
        if (!integrationTest || integrationStage != 0) return 0;
        return SetTimer(hostWindow, 99, 500, nullptr) != 0;
    }
    if (message == PersonalFlush) {
        while (!pendingLearning.empty()) {
            if (!personalWorker.submit(std::move(pendingLearning.front()))) {
                learningQueueOverflow = true;
            }
            pendingLearning.pop_front();
        }
        if (learningQueueOverflow) {
            personalError = L"Chưa lưu được một lựa chọn: hàng đợi đang bận. Lựa chọn chỉ giữ trong phiên.";
            refreshPersonalWindow(); learningQueueOverflow = false;
        }
        return 0;
    }
    if (message == PersonalReload || (message == WM_TIMER && wparam == 100)) {
        if (!testOnly || integrationLearningTest) personalWorker.submit({PersonalOp::Reload}); return 0;
    }
    if (message == PersonalUpdated) {
        bool restoreFocus = false;
        for (const auto& result : personalWorker.takeResults()) {
            if (personalFocusRequest.target != PersonalFocusTarget::None && result.kind == personalFocusRequest.kind &&
                result.source == personalFocusRequest.source)
                restoreFocus = true;
            if (result.error.empty()) {
                applyPersonal(result.data); personalError.clear(); lastPersonalLogError.clear();
                // Explicit replace/forget may override a session exception. An automatic
                // pair must never erase a newer undo while worker results are in flight.
                if (result.kind == PersonalOp::Forget || result.kind == PersonalOp::Replace)
                    composition.corrector.exceptions.erase(lower(result.source));
            } else {
                personalError = L"Không lưu/nạp được từ cá nhân. " + utf8(result.error.data(), int(result.error.size()));
                // Store messages are fixed strings without words. Repeats would flood the log.
                if (result.error != lastPersonalLogError) {
                    lastPersonalLogError = result.error;
                    activityLog.write("ERROR", "personal.error message=\"" + result.error + "\"");
                }
                tray.uFlags = NIF_INFO; wcscpy_s(tray.szInfoTitle, L"Từ điển cá nhân VietGPT");
                wcscpy_s(tray.szInfo, L"Lựa chọn chưa được lưu. Mở Từ điển cá nhân để xem lỗi; file cũ được giữ.");
                tray.dwInfoFlags = NIIF_WARNING; Shell_NotifyIconW(NIM_MODIFY, &tray); tray.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
            }
        }
        refreshPersonalWindow();
        if (restoreFocus) restorePersonalFocus();
        return 0;
    }
    if (message == WM_TIMER && wparam == 99 && integrationTest) {
        if (integrationLearningTest) learningIntegrationTick(); else integrationTick(); return 0;
    }
    if (message == WM_TIMER && wparam == 98 && integrationPersonalFocusTest) {
        personalFocusIntegrationTick(); return 0;
    }
    if (message == TrayMessage) {
        if (LOWORD(lparam) == WM_RBUTTONUP || LOWORD(lparam) == WM_CONTEXTMENU) menu();
        if (LOWORD(lparam) == WM_LBUTTONUP) PostMessageW(window, WM_COMMAND, Toggle, 0);
        return 0;
    }
    if (message == StatusMessage) return (enabled ? 1 : 0) | (method ? 2 : 0) | (composition.automatic ? 4 : 0) | (keyboardHook ? 8 : 0) | (personalData.learning && !elevatedHost ? 16 : 0) | (elevatedHost ? 32 : 0);
    if (message == WM_HOTKEY) {
        PostMessageW(window, WM_COMMAND, wparam == 1 ? Toggle : Quit, 0); return 0;
    }
    if (message == WM_COMMAND) {
        int item = LOWORD(wparam);
        if (item == Toggle) { enabled = !enabled; failed = false; }
        else if (item == Telex || item == Vni) { method = item == Vni; composition.engine.configure(method); }
        else if (item == AutoCorrect) composition.automatic = !composition.automatic;
        else if (item == Playground) { openPlayground(); return 0; }
        else if (item == PersonalManager) { openPersonalWindow(); return 0; }
        else if (item == LearningToggle) { personalWorker.submit({PersonalOp::Learning, {}, {}, !personalData.learning}); return 0; }
        else if (item == Startup) { toggleStartup(); return 0; }
        else if (item == OpenLog) { openActivityLog(); return 0; }
        else if (item == Quit) { DestroyWindow(window); return 0; }
        composition.reset(); updateTray(); if (!testOnly) saveSettings(); logMode(); return 0;
    }
    if (message == WM_CLOSE) { DestroyWindow(window); return 0; }
    if (message == WM_DESTROY) { PostQuitMessage(personalFocusTestFailed ? 1 : 0); return 0; }
    static UINT taskbarCreated = RegisterWindowMessageW(L"TaskbarCreated");
    if (message == taskbarCreated) { Shell_NotifyIconW(NIM_ADD, &tray); updateTray(); return 0; }
    return DefWindowProcW(window, message, wparam, lparam);
}

int selfTest() {
    int checks = 0;
    auto require = [&](bool ok, const char* label) {
        ++checks; if (!ok) { output(std::string("FAIL ") + label + "\n"); throw std::runtime_error(label); }
    };
    try {
        RECT placementWork{100, 200, 1700, 1200};
        auto centered = centeredPlacement(placementWork, 790, 690);
        require(centered.x == 505 && centered.y == 355 && centered.width == 790 && centered.height == 690,
                "personal window centered in monitor work area");
        auto constrained = centeredPlacement(RECT{0, 0, 640, 480}, 790, 690);
        require(constrained.x == 0 && constrained.y == 0 && constrained.width == 640 && constrained.height == 480,
                "personal window constrained to small monitor work area");
        require(retainedListSelection(1, 3) == 1, "personal list keeps the next row after a middle removal");
        require(retainedListSelection(2, 2) == 1, "personal list moves to the previous row after a last removal");
        require(retainedListSelection(0, 0) == -1, "personal list permits an empty result after removal");
        InputMetadata editor;
        editor.known = editor.focused = editor.enabled = editor.sameProcess = true;
        editor.password = false;
        editor.valuePattern = editor.readOnlyKnown = true; editor.readOnly = false;
        editor.standardTextControl = true;
        require(editableInput(editor), "writable standard editor");
        InputMetadata scintilla;
        scintilla.known = scintilla.focused = scintilla.enabled = scintilla.sameProcess = true;
        scintilla.password = false;
        scintilla.paneControl = scintilla.notepadPlusProcess = scintilla.scintillaControl = true;
        scintilla.scintillaStateKnown = scintilla.scintillaSingleSelection = true;
        scintilla.scintillaStreamSelection = scintilla.scintillaInsertMode = true;
        scintilla.scintillaReadOnly = false;
        require(editableInput(scintilla), "Notepad++ writable Scintilla pane");
        require(!reverseInlineReplacement(scintilla), "Scintilla uses ordinary Unicode replacement");
        InputMetadata word;
        word.known = word.focused = word.enabled = word.sameProcess = true;
        word.password = false;
        word.wordProcess = word.wordFocusClass = word.wordDocument = true;
        word.textPattern = word.textReadOnlyKnown = true; word.textReadOnly = false;
        require(editableInput(word), "writable Word document");
        require(!reverseInlineReplacement(word), "Word uses ordinary Unicode replacement");
        for (auto field : {&InputMetadata::known, &InputMetadata::focused, &InputMetadata::enabled,
                           &InputMetadata::sameProcess, &InputMetadata::wordProcess,
                           &InputMetadata::wordFocusClass, &InputMetadata::wordDocument,
                           &InputMetadata::textPattern, &InputMetadata::textReadOnlyKnown}) {
            auto rejected = word; rejected.*field = false;
            require(!editableInput(rejected), "Word missing identity/safety/write evidence");
        }
        for (auto field : {&InputMetadata::password, &InputMetadata::textReadOnly}) {
            auto rejected = word; rejected.*field = true;
            require(!editableInput(rejected), "Word password/readonly rejected");
        }
        auto wordWrongControl = word; wordWrongControl.standardTextControl = true;
        require(editableInput(wordWrongControl), "Word document identity is not weakened by generic control metadata");
        for (auto field : {&InputMetadata::known, &InputMetadata::focused, &InputMetadata::enabled,
                           &InputMetadata::sameProcess, &InputMetadata::paneControl,
                           &InputMetadata::notepadPlusProcess, &InputMetadata::scintillaControl,
                           &InputMetadata::scintillaStateKnown, &InputMetadata::scintillaSingleSelection,
                           &InputMetadata::scintillaStreamSelection, &InputMetadata::scintillaInsertMode}) {
            auto rejected = scintilla; rejected.*field = false;
            require(!editableInput(rejected), "Scintilla missing identity/safety or unsupported editing mode");
        }
        for (auto field : {&InputMetadata::password, &InputMetadata::scintillaReadOnly}) {
            auto rejected = scintilla; rejected.*field = true;
            require(!editableInput(rejected), "Scintilla password/readonly rejected");
        }
        auto contradictoryScintilla = scintilla;
        contradictoryScintilla.valuePattern = contradictoryScintilla.readOnlyKnown = true;
        contradictoryScintilla.readOnly = false; contradictoryScintilla.scintillaReadOnly = true;
        require(!editableInput(contradictoryScintilla), "ValuePattern does not override Scintilla readonly");
        // Hidden owned windows check real Win32 popup-owner promotion and the
        // negative boundaries of the autocomplete focus-event exception.
        WNDCLASSW popupFixture{}; popupFixture.lpfnWndProc = DefWindowProcW;
        popupFixture.hInstance = GetModuleHandleW(nullptr); popupFixture.lpszClassName = L"ListBoxX";
        require(RegisterClassW(&popupFixture) != 0, "register hidden suggestion fixture");
        HWND frame = CreateWindowW(L"STATIC", L"", WS_OVERLAPPED, 0,0,10,10, nullptr,nullptr,popupFixture.hInstance,nullptr);
        HWND otherFrame = CreateWindowW(L"STATIC", L"", WS_OVERLAPPED, 0,0,10,10, nullptr,nullptr,popupFixture.hInstance,nullptr);
        HWND childEditor = CreateWindowW(L"STATIC", L"", WS_CHILD, 0,0,10,10, frame,nullptr,popupFixture.hInstance,nullptr);
        HWND popup = CreateWindowW(L"ListBoxX", L"", WS_POPUP, 0,0,10,10, childEditor,nullptr,popupFixture.hInstance,nullptr);
        HWND list = CreateWindowW(L"LISTBOX", L"", WS_CHILD, 0,0,10,10, popup,nullptr,popupFixture.hInstance,nullptr);
        HWND otherList = CreateWindowW(L"LISTBOX", L"", WS_CHILD, 0,0,10,10, frame,nullptr,popupFixture.hInstance,nullptr);
        require(frame && otherFrame && childEditor && popup && list && otherList, "hidden focus fixture windows");
        require(scintillaSuggestionWindow(list, childEditor, GetCurrentThreadId()), "known suggestion popup owned by editor frame");
        require(!scintillaSuggestionWindow(list, otherFrame, GetCurrentThreadId()), "suggestion from another frame rejected");
        require(!scintillaSuggestionWindow(otherList, childEditor, GetCurrentThreadId()), "ordinary listbox rejected");
        require(!scintillaSuggestionWindow(childEditor, childEditor, GetCurrentThreadId()), "editor focus event is not a suggestion");
        require(!scintillaSuggestionWindow(list, childEditor, GetCurrentThreadId() + 1), "other UI thread rejected");
        require(!scintillaSuggestionWindow(nullptr, childEditor, GetCurrentThreadId()), "missing event window rejected");
        require(!scintillaSuggestionWindow(list, nullptr, GetCurrentThreadId()), "missing editor rejected");
        DestroyWindow(popup); DestroyWindow(frame); DestroyWindow(otherFrame);
        UnregisterClassW(L"ListBoxX", popupFixture.hInstance);
        auto combo = editor; combo.standardTextControl = false; combo.comboBoxControl = true;
        combo.textEditPattern = true;
        require(editableInput(combo), "writable editable combobox");
        for (auto field : {&InputMetadata::known, &InputMetadata::focused, &InputMetadata::enabled,
                           &InputMetadata::sameProcess, &InputMetadata::comboBoxControl, &InputMetadata::textEditPattern,
                           &InputMetadata::valuePattern, &InputMetadata::readOnlyKnown}) {
            auto rejected = combo; rejected.*field = false;
            require(!editableInput(rejected), "combobox missing safety/write evidence");
        }
        for (auto field : {&InputMetadata::password, &InputMetadata::readOnly}) {
            auto rejected = combo; rejected.*field = true;
            require(!editableInput(rejected), "combobox password/readonly rejected");
        }
        auto textOnlyCombo = combo; textOnlyCombo.valuePattern = false;
        textOnlyCombo.textEditPattern = textOnlyCombo.textReadOnlyKnown = true;
        textOnlyCombo.textReadOnly = false;
        require(!editableInput(textOnlyCombo), "combobox TextEdit does not substitute Value write evidence");
        combo.chromeProcess = combo.chromiumFramework = combo.chromeOmniboxControl = true;
        require(!reverseInlineReplacement(combo), "HTML combobox does not use native omnibox selection strategy");
        auto textEdit = editor; textEdit.valuePattern = false; textEdit.textEditPattern = true;
        textEdit.textReadOnlyKnown = true; textEdit.textReadOnly = false;
        require(editableInput(textEdit), "standard TextEdit fallback");
        auto textEditUnknown = textEdit; textEditUnknown.textReadOnlyKnown = false;
        require(!editableInput(textEditUnknown), "TextEdit missing readonly evidence");
        auto textEditReadonly = textEdit; textEditReadonly.textReadOnly = true;
        require(!editableInput(textEditReadonly), "TextEdit readonly");
        auto missingPattern = editor; missingPattern.valuePattern = false;
        require(!editableInput(missingPattern), "standard editor missing write evidence");
        auto omnibox = editor;
        omnibox.chromeProcess = omnibox.chromiumFramework = omnibox.chromeOmniboxControl = true;
        require(reverseInlineReplacement(omnibox), "known writable Chrome omnibox");
        require(!reverseInlineReplacement(editor), "ordinary editor keeps Backspace strategy");
        for (auto field : {&InputMetadata::known, &InputMetadata::focused, &InputMetadata::enabled,
                           &InputMetadata::sameProcess, &InputMetadata::standardTextControl,
                           &InputMetadata::chromeProcess, &InputMetadata::chromiumFramework,
                           &InputMetadata::chromeOmniboxControl, &InputMetadata::readOnlyKnown}) {
            auto rejected = omnibox; rejected.*field = false;
            require(!reverseInlineReplacement(rejected), "omnibox incomplete identity/safety metadata");
        }
        for (auto field : {&InputMetadata::password, &InputMetadata::readOnly}) {
            auto rejected = omnibox; rejected.*field = true;
            require(!reverseInlineReplacement(rejected), "omnibox password/readonly rejected");
        }
        auto zalo = editor; zalo.standardTextControl = false;
        zalo.groupControl = zalo.zaloProcess = zalo.chromiumFramework = zalo.zaloRichInput = true;
        require(editableInput(zalo), "Zalo writable richInput group");
        auto share = zalo; share.valuePattern = false; share.readOnlyKnown = false; share.readOnly = true;
        share.valuePatternUnavailableKnown = share.legacyKnown = true;
        share.legacyRole = LegacyGroupingRole; share.legacyState = LegacyFocused | LegacyFocusable;
        require(editableInput(share), "Zalo share composer with known MSAA write state");
        for (auto field : {&InputMetadata::known, &InputMetadata::focused, &InputMetadata::enabled,
                           &InputMetadata::sameProcess, &InputMetadata::groupControl, &InputMetadata::zaloProcess,
                           &InputMetadata::chromiumFramework, &InputMetadata::zaloRichInput,
                           &InputMetadata::valuePatternUnavailableKnown, &InputMetadata::legacyKnown}) {
            auto rejected = share; rejected.*field = false;
            require(!editableInput(rejected), "share incomplete safety metadata");
        }
        auto sharePassword = share; sharePassword.password = true;
        require(!editableInput(sharePassword), "share UIA password");
        for (unsigned long state : {STATE_SYSTEM_READONLY, STATE_SYSTEM_PROTECTED, STATE_SYSTEM_UNAVAILABLE,
                                    STATE_SYSTEM_INVISIBLE, STATE_SYSTEM_OFFSCREEN}) {
            auto rejected = share; rejected.legacyState |= state;
            require(!editableInput(rejected), "share readonly/password/unavailable/hidden");
        }
        for (unsigned long required : {LegacyFocused, LegacyFocusable}) {
            auto rejected = share; rejected.legacyState &= ~required;
            require(!editableInput(rejected), "share missing MSAA focus/focusable");
        }
        auto otherRole = share; otherRole.legacyRole = ROLE_SYSTEM_STATICTEXT;
        require(!editableInput(otherRole), "share unexpected MSAA role");
        auto contradictoryValue = share; contradictoryValue.valuePattern = true;
        require(!editableInput(contradictoryValue), "MSAA does not override unknown Value readonly");
        contradictoryValue.readOnlyKnown = true;
        require(!editableInput(contradictoryValue), "MSAA does not override Value readonly true");
        for (auto field : {&InputMetadata::known, &InputMetadata::focused, &InputMetadata::enabled,
                           &InputMetadata::sameProcess, &InputMetadata::readOnlyKnown}) {
            auto rejected = editor; rejected.*field = false;
            require(!editableInput(rejected), "standard editor incomplete safety metadata");
            rejected = zalo; rejected.*field = false;
            require(!editableInput(rejected), "Zalo incomplete safety metadata");
        }
        for (auto field : {&InputMetadata::password, &InputMetadata::readOnly}) {
            auto rejected = editor; rejected.*field = true;
            require(!editableInput(rejected), "standard password/readonly");
            rejected = zalo; rejected.*field = true;
            require(!editableInput(rejected), "Zalo password/readonly");
        }
        for (auto field : {&InputMetadata::groupControl, &InputMetadata::zaloProcess,
                           &InputMetadata::chromiumFramework, &InputMetadata::zaloRichInput,
                           &InputMetadata::valuePattern}) {
            auto rejected = zalo; rejected.*field = false; rejected.textEditPattern = true;
            require(!editableInput(rejected), "unidentified group/TextEdit alone rejected");
        }
        Engine engine; engine.configure(0, false, false);
        for (const auto& entry : vgdata::fixtures) require(engine.compose(entry.first) == entry.second, "upstream Telex");
        engine.configure(1);
        require(engine.compose(L"to6i d9u7o7c5") == L"t\u00f4i \u0111\u01b0\u1ee3c", "VNI");
        Corrector corrector;
        require(focusEventConcernsForeground(true, 7, 7, false), "focus event in the foreground process counts");
        require(focusEventConcernsForeground(true, 9, 7, true), "focus event in an embedded child window counts");
        require(focusEventConcernsForeground(false, 9, 7, false), "focus event with no foreground window counts");
        require(!focusEventConcernsForeground(true, 9, 7, false), "focus event in a background app is ignored");
        for (const auto& word : vgdata::syllableValidCases) {
            require(vietnameseSyllable(word), "valid syllable fixture");
            require(corrector.rules.count(word) || corrector.correct(word) == word, "valid syllable is never rewritten");
            require(corrector.reviewSuggestion(word).empty() || asciiWord(word), "valid marked syllable is not a suspect");
        }
        for (const auto& word : vgdata::syllableInvalidCases) require(!vietnameseSyllable(word), "invalid syllable fixture");
        for (const auto& word : vgdata::words) require(vietnameseSyllable(word), "dictionary word is a syllable");
        for (const auto& entry : vgdata::rules) {
            require(vietnameseSyllable(entry.second), "rule target is a syllable");
            require(!vietnameseSyllable(entry.first) || entry.first == L"s\u01b0a", "rule source is not a word");
        }
        require(vietnameseSyllable(L"nam") && vietnameseSyllable(L"c\u00f4") && vietnameseSyllable(L"\u0111\u1eebng"), "real words stay valid");
        for (auto word : {L"tool", L"took", L"tools", L"hook", L"needs", L"nam", L"cam", L"cua", L"voi", L"thi", L"on", L"go", L"can"})
            require(corrector.correct(word) == word, "English or plain word near Telex keys is kept");
        for (auto word : {L"c\u00f4", L"b\u00e0i", L"c\u1eeda", L"tool", L"chat", L"pro", L"git", L"view", L"load", L"a", L"ok", L"pc", L"\u0111c"})
            require(corrector.reviewSuggestion(word).empty(), "noise stays out of the review queue");
        const std::pair<const wchar_t*, const wchar_t*> suspects[] = {
            {L"nguoif", L"ng\u01b0\u1eddi"}, {L"biet", L"bi\u1ebft"}, {L"khong", L"kh\u00f4ng"}, {L"nesu", L"n\u1ebfu"},
            {L"nafyu", L"n\u00e0y"}, {L"bnafn", L"b\u00e0n"}, {L"chwua", L"ch\u01b0a"}, {L"nhuwngh", L"nh\u01b0ng"},
            {L"\u0111\u0103gn", L"\u0111ang"}};
        for (const auto& suspect : suspects) require(corrector.reviewSuggestion(suspect.first) == suspect.second, "real suspect stays in the review queue");
        require(corrector.correct(L"cxhuwa") == L"ch\u01b0a" && corrector.correct(L"mowius") == L"m\u1edbi" &&
                corrector.correct(L"tieesngg") == L"ti\u1ebfng" && corrector.correct(L"vi\u1eb9c") == L"vi\u1ec7c", "real typos are still fixed");
        Composition literalState;
        literalState.key(L'@'); literalState.backspace();
        for (wchar_t key : std::wstring(L"tooi")) literalState.key(key);
        require(literalState.word == L"t\u00f4i", "next word composes after deleting a literal symbol");
        literalState.reset();
        for (wchar_t key : std::wstring(L"tooi@")) literalState.key(key);
        require(literalState.word == L"tooi@" && literalState.backspace() == L"t\u00f4i", "deleting a literal symbol restores the word");
        require(literalState.key(L's') == L"t\u1ed1i", "typing continues after a restored word");
        // After a plain Backspace `raw` holds composed text; leaving literal/code mode again must
        // resume the engine, never replay \u00e2/\u0111 as keys (wrong letters, then "Invalid UTF-8").
        // Invariant: a symbol or digit typed and deleted at once changes nothing. '<' = Backspace.
        auto play = [](const std::wstring& script) {
            Composition state; std::wstring shown;
            for (wchar_t key : script) {
                state.engine.shift = key >= L'A' && key <= L'Z';
                shown = key == L'<' ? state.backspace() : state.key(key);
            }
            state.engine.shift = false;
            return shown + L'|' + state.boundary(L' ');
        };
        require(play(L"aac<@<oo") == play(L"aac<oo") && play(L"aa1<") == play(L"aa"), "symbol after Backspace resumes typing");
        for (const auto* word : {L"aac", L"dduowcj", L"tieengs", L"TOOIS", L"VIEETJ", L"nguoif"}) {
            const std::wstring text(word);
            for (size_t cut = 1; cut <= text.size(); ++cut) {
                const auto base = text.substr(0, cut) + L"<" + text.substr(cut);
                const auto expected = play(base);
                for (size_t at = 1; at <= base.size(); ++at)
                    for (wchar_t symbol : std::wstring(L"@/\\_=<>`1")) {
                        if (symbol == L'<') continue;
                        require(play(base.substr(0, at) + symbol + L"<" + base.substr(at)) == expected,
                                "typing and deleting a symbol changes nothing");
                    }
            }
        }
        PersonalData polluted;
        polluted.replacements = {{L"c\u00f4", L"c\u00f3"}, {L"tool", L"t\u00f4i"}, {L"nam", L"n\u0103m"}, {L"m\u1eddi", L"m\u1edbi"},
                                 {L"t\u00f4ii", L"t\u00f4i"}, {L"mowius", L"m\u1edbi"}};
        polluted.reviews = {{L"b\u00e0i", {L"b\u00e0n", L""}}, {L"chat", {L"c\u1ee7a", L""}}, {L"nguoif", {L"ng\u01b0\u1eddi", L"t\u00f4i"}}};
        polluted.dismissedReviews.insert({L"m\u1eddi", L"m\u1edbi"});
        polluted.protectedWords.insert(L"l\u1ea1");
        auto audit = auditPersonal(polluted);
        require(audit.demoted.size() == 4 && audit.droppedReviews == 2, "audit counts");
        require(polluted.replacements.size() == 2 && polluted.replacements.count(L"t\u00f4ii") && polluted.replacements.count(L"mowius"), "audit keeps real typos");
        require(polluted.reviews.at(L"c\u00f4").suggestion == L"c\u00f3" && polluted.reviews.at(L"nam").suggestion == L"n\u0103m" &&
                polluted.reviews.count(L"tool") && polluted.reviews.count(L"nguoif") && !polluted.reviews.count(L"b\u00e0i"), "audit moves valid-word pairs to review");
        require(!polluted.reviews.count(L"m\u1eddi"), "audit keeps a dismissed pair out of review");
        require(polluted.protectedWords.count(L"l\u1ea1") && polluted.dismissedReviews.size() == 1, "audit keeps user decisions");
        require(decodePersonal(encodePersonal(polluted)) == polluted, "audit result is a valid store");
        PersonalData mergedInto, mergedFrom;
        mergedInto.replacements = {{L"t\u1ed1i", L"t\u00f4i"}, {L"keep", L"gi\u1eef"}};
        mergedInto.reviews = {{L"x\u1ea5u", {L"x\u1ea5", L""}}};
        mergedFrom.protectedWords = {L"t\u1ed1i"};
        mergedFrom.replacements = {{L"keep", L"other"}, {L"bizt", L"bi\u1ebft"}};
        mergedFrom.reviews = {{L"bizt", {L"other", L""}}, {L"nguoif", {L"ng\u01b0\u1eddi", L""}}};
        mergedFrom.dismissedReviews = {{L"x\u1ea5u", L"x\u1ea5"}};
        mergePersonal(mergedInto, mergedFrom);
        require(mergedInto.protectedWords.count(L"t\u1ed1i") && !mergedInto.replacements.count(L"t\u1ed1i"), "merge lets protect beat a pair");
        require(mergedInto.replacements.at(L"keep") == L"gi\u1eef" && mergedInto.replacements.at(L"bizt") == L"bi\u1ebft", "merge keeps own pair and adds new");
        require(!mergedInto.reviews.count(L"x\u1ea5u") && !mergedInto.reviews.count(L"bizt") && mergedInto.reviews.count(L"nguoif"), "merge respects dismissals and pairs");
        require(decodePersonal(encodePersonal(mergedInto)) == mergedInto, "merge result is a valid store");
        for (const auto& entry : vgdata::rules) {
            require(corrector.correct(entry.first) == entry.second, "rule");
            require(corrector.correct(entry.second) == entry.second, "idempotent");
        }
        for (const auto& word : vgdata::words) require(corrector.correct(word) == word, "valid word");
        for (auto word : {L"FPT", L"HPG", L"VN30", L"Lan", L"hello", L"foo@bar.com", L"b\u1ea1"}) require(corrector.correct(word) == word, "protected/uncertain");
        require(corrector.correct(L"neesuu") == L"n\u1ebfu", "new Telex typo inference distance two");
        require(corrector.correct(L"looixi") == L"l\u1ed7i", "new Telex typo inference deletion");
        require(corrector.correct(L"suwa") == L"s\u1eeda", "new Telex typo inference missing tone");
        for (auto word : {L"need", L"news", L"nguoif", L"lan", L"book"})
            require(corrector.correct(word) == word, "novel inference conservative protection");
        corrector.novelInference = false;
        require(corrector.correct(L"suwa") == L"suwa", "novel inference follows learning toggle");
        require(corrector.correct(L"\u0111\u01b0o\u031bc") == L"\u0111\u01b0\u1ee3c", "NFC");
        require(difference(L"t\u00f4ii", L"t\u00f4i").backspaces == 1, "Unicode delta");
        Composition c;
        for (wchar_t key : std::wstring(L"tooi")) c.key(key);
        require(c.word == L"t\u00f4i", "composition");
        require(c.backspace() == L"t\u00f4", "Backspace");
        require(c.key(L'n') == L"t\u00f4n", "typing after Backspace");
        c.reset(); for (wchar_t key : std::wstring(L"Aa")) c.key(key);
        require(c.word == L"\u00c2", "initial capital");
        c.reset(); for (wchar_t key : std::wstring(L"DDI")) c.key(key);
        require(c.word == L"\u0110I", "Shift uppercase Telex composition");
        require(c.backspace() == L"\u0110", "Shift uppercase Backspace");
        require(c.key(L'A') == L"\u0110A", "Shift uppercase typing after Backspace");
        require(c.key(L'S') == L"\u0110\u00c1", "Shift uppercase tone after Backspace");
        c.reset(); for (wchar_t key : std::wstring(L"VN3")) c.key(key);
        require(c.word == L"VN3", "uppercase code stays raw");
        require(c.backspace() == L"VN", "uppercase code Backspace");
        c.reset(); for (wchar_t key : std::wstring(L"GAS")) c.key(key);
        require(c.word == L"GAS", "listed uppercase code stays raw before boundary");
        require(c.backspace() == L"GA", "listed uppercase code Backspace");
        require(c.key(L'F') == L"GÀ", "tone after listed uppercase code Backspace");
        c.reset(); c.engine.caps = true;
        for (wchar_t key : std::wstring(L"TOOI")) c.key(key);
        require(c.word == L"T\u00d4I", "Caps Lock Telex composition");
        require(c.boundary(L' ') == L"T\u00d4I ", "Caps Lock Telex boundary");
        c.engine.configure(1);
        for (wchar_t key : std::wstring(L"TO6I")) c.key(key);
        require(c.boundary(L' ') == L"T\u00d4I ", "Caps Lock VNI boundary");
        c.engine.configure(0);
        c.engine.caps = false;
        auto finished = [&c](const std::wstring& keys) {
            c.reset(); for (wchar_t key : keys) c.key(key);
            return c.finish();
        };
        require(finished(L"BOOK") == L"BOOK", "Enter restores uppercase non-Vietnamese");
        require(finished(L"book") == L"book", "Enter restores lowercase non-Vietnamese");
        require(finished(L"TEST") == L"TEST", "Enter keeps protected English");
        require(finished(L"GAS") == L"GAS", "Enter keeps listed uppercase code");
        require(finished(L"DDI") == L"ĐI", "Enter keeps uppercase Vietnamese");
        require(finished(L"tooii") == L"tôi", "Enter applies verified correction");
        require(c.raw.empty() && c.word.empty() && c.undoAfter.empty(), "Enter leaves no state or undo");
        auto type = [](Composition& state, const std::wstring& keys) {
            std::wstring output;
            for (wchar_t key : keys) {
                if (key == L' ' || wcschr(L".,!?;:()[]{}\"'", key)) output += state.boundary(key);
                else state.key(key);
            }
            if (!state.raw.empty()) { auto token = state.boundary(L' '); token.pop_back(); output += token; }
            return output;
        };
        for (const auto& fixture : vgdata::contextFixtures) {
            Composition state; state.engine.configure(fixture.method);
            require(type(state, fixture.keys) == fixture.expected, "shared context typing corpus");
        }
        for (const auto& entry : vgdata::contextRules) {
            std::vector<std::wstring> left(entry.second.left.begin(), entry.second.left.begin() + entry.second.length);
            require(corrector.correct(entry.first, left) == entry.second.target, "context rule with prefix");
            require(corrector.correct(entry.first) == entry.first, "context rule without evidence");
        }
        const std::vector<std::wstring> subject{L"t\u00f4i"};
        for (const auto& word : vgdata::words) require(corrector.correct(word, subject) == word, "valid word in context");
        for (auto word : {L"Khoogn", L"KHOOGN", L"khoogn1", L"khoogn_id", L"foo@khoogn.com"})
            require(corrector.correct(word, subject) == word, "context protected token");
        corrector.contextRules[L"khoogn"].push_back({L"bi\u1ebft", {L"t\u00f4i"}, 1});
        require(corrector.correct(L"khoogn", subject) == L"khoogn", "conflicting context preserves token");
        Composition state;
        type(state, L"tooi ");
        require(state.leftContext == subject, "self-typed context");
        for (wchar_t key : std::wstring(L"khoogn")) state.key(key);
        require(state.boundary(L' ') == L"kh\u00f4ng ", "context at boundary");
        require(state.undoBefore == L"kh\u00f4gn ", "context undo stores composed original");
        state.rememberUndo(); state.reset();
        require(type(state, L"tooi khoogn ") == L"t\u00f4i kh\u00f4gn ", "undo exception in context");
        state.corrector.exceptions.clear(); state.reset();
        type(state, L"tooi "); state.reset();
        require(type(state, L"khoogn ") == L"khoogn ", "reset removes context");
        state.reset(); type(state, L"tooi ");
        for (wchar_t key : std::wstring(L"khoogx")) state.key(key);
        state.backspace(); state.key(L'n');
        require(state.boundary(L' ') == L"khoogn ", "backspace invalidates context");
        state.reset(); state.automatic = false;
        require(type(state, L"tooi khoogn ") == L"t\u00f4i khoogn ", "autocorrect disabled in context");
        state.reset(); state.automatic = true; state.contextual = false;
        require(type(state, L"tooi khoogn ") == L"t\u00f4i khoogn ", "TSF preview context opt-out");
        state.reset(); state.contextual = true;
        type(state, L"hoom nay tooi ddang muoons ");
        require(state.leftContext.size() == vgdata::maxLeftWords && state.leftContext.front() == L"t\u00f4i", "bounded context");
        PersonalData preferences; preferences.protectedWords.insert(L"t\u00f4ii"); preferences.replacements[L"bizt"] = L"bi\u1ebft";
        preferences.reviews[L"nguoif"] = {L"ng\u01b0\u1eddi", L"t\u00f4i"};
        preferences.dismissedReviews.insert({L"chaof", L"c\u1ea7n"});
        require(decodePersonal(encodePersonal(preferences)) == preferences, "personal UTF8 roundtrip");
        PersonalData manyReviews;
        for (int index = 0; index < 300; ++index) {
            std::wstring source{L'z', wchar_t(L'a' + index / 26), wchar_t(L'a' + index % 26)};
            manyReviews.reviews[source] = {L"t\u00f4i", L""};
        }
        require(decodePersonal(encodePersonal(manyReviews)).reviews.size() == 300, "review queue has no row count limit");
        for (auto raw : {"", "VietGPT-Personal\t2\nlearning\t1\n", "VietGPT-Personal\t1\nlearning\t2\n",
                         "VietGPT-Personal\t1\nlearning\t1\nprotect\tfoo@bar\n",
                         "VietGPT-Personal\t1\nlearning\t1\nprotect\tfoo\nprotect\tfoo\n",
                         "VietGPT-Personal\t1\nlearning\t1\nreplace\tfoo\tfoo\n"}) {
            bool rejected = false; try { decodePersonal(raw); } catch (...) { rejected = true; }
            require(rejected, "invalid personal data rejected");
        }
        Corrector custom; custom.personalRules[L"bizt"] = L"bi\u1ebft";
        require(custom.correct(L"bizt") == L"bi\u1ebft", "explicit personal correction");
        require(custom.reviewSuggestion(L"nguoif") == L"ng\u01b0\u1eddi", "manual review suggestion");
        custom.dismissedReviews.insert({L"nguoif", L"ng\u01b0\u1eddi"});
        require(custom.reviewSuggestion(L"nguoif").empty(), "dismissed review pair stays suppressed");
        custom.dismissedReviews.clear();
        Composition reviewState;
        require(type(reviewState, L"tooi nguoif ") == L"t\u00f4i nguoif ", "manual review preserves uncertain word");
        require(reviewState.reviewSource == L"nguoif" && reviewState.reviewSuggestion == L"ng\u01b0\u1eddi" &&
                reviewState.reviewContext == L"t\u00f4i", "manual review captures bounded left context");
        custom.personalProtected.insert(L"bizt"); require(custom.correct(L"bizt") == L"bizt", "personal protection overrides pair");
        custom.personalRules[L"t\u00f4i"] = L"bi\u1ebft"; custom.personalRules[L"hello"] = L"bi\u1ebft";
        require(custom.correct(L"t\u00f4i") == L"t\u00f4i" && custom.correct(L"hello") == L"hello", "valid/English priority over personal rule");
        for (auto word : {L"Bizt", L"bizt1", L"bizt_id", L"bizt@example.com"}) require(custom.correct(word) == word, "personal protected structure");
        custom.personalWords.insert(L"kh\u00f4ng");
        require(custom.correct(L"khoogn", subject) == L"kh\u00f4ng", "personal target does not block context");
        output("Native checks passed: " + std::to_string(checks) + "\n"); return 0;
    } catch (...) { return 1; }
}

int benchmarkContext() {
    Corrector corrector;
    const std::vector<std::wstring> left{L"t\u00f4i"};
    LARGE_INTEGER frequency{}, start{}, end{}; QueryPerformanceFrequency(&frequency);
    std::vector<double> samples;
    for (int i = 0; i < 12000; ++i) {
        QueryPerformanceCounter(&start);
        auto result = corrector.correct(L"kh\u00f4gn", left);
        QueryPerformanceCounter(&end);
        if (result != L"kh\u00f4ng") return 1;
        if (i >= 2000) samples.push_back(1000.0 * (end.QuadPart - start.QuadPart) / frequency.QuadPart);
    }
    std::sort(samples.begin(), samples.end());
    output("{\"samples\":10000,\"p50_ms\":" + std::to_string(samples[5000]) +
           ",\"p95_ms\":" + std::to_string(samples[9500]) +
           ",\"p99_ms\":" + std::to_string(samples[9900]) +
           ",\"scope\":\"Warm native contextual corrector; excludes hook/UIA/SendInput/render\"}\n");
    return 0;
}
}

int WINAPI wWinMain(HINSTANCE app, HINSTANCE, PWSTR, int) {
    instance = app;
    QueryPerformanceFrequency(&qpcFrequency);
    int argc{}; LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    std::vector<std::wstring> arguments;
    for (int i = 1; i < argc; ++i) arguments.emplace_back(argv[i]);
    std::wstring argument = arguments.empty() ? L"" : arguments[0]; LocalFree(argv);
    wchar_t personalOverride[32768]{};
    DWORD overrideSize = hostIntegrity() >= SECURITY_MANDATORY_HIGH_RID ? 0 :
        GetEnvironmentVariableW(L"VIETGPT_PERSONAL_FILE", personalOverride, 32768);
    if (overrideSize >= 32768) { output("Personal path is too long\n"); return 30; }
    stateDirectory = resolveStateDirectory();
    settingsFile = stateDirectory + L"\\windows.ini";
    personalPath = overrideSize ? personalOverride : stateDirectory + L"\\personal.tsv";
    const std::wstring logDirectory = stateDirectory + L"\\logs";
    const auto hostStatusText = [] {
        HWND existing = FindWindowW(HostClass, nullptr);
        if (!existing) return std::string("not-running");
        DWORD_PTR value{};
        if (!SendMessageTimeoutW(existing, StatusMessage, 0, 0, SMTO_ABORTIFHUNG, 1000, &value)) return std::string("no-answer");
        return std::string("running ") + ((value & 1) ? "enabled " : "english ") +
               ((value & 2) ? "vni " : "telex ") + ((value & 4) ? "autocorrect " : "no-autocorrect ") +
               ((value & 8) ? "hook-ready " : "hook-failed ") + ((value & 16) ? "learning-on" : "learning-off") +
               ((value & 32) ? " elevated" : "");
    };
    if (argument == L"--version") { output(std::string(HostVersion) + "\n"); return 0; }
    if (argument == L"--log-self-test") {
        // Exercises rotation and line sanitizing on a directory owned by the test.
        if (arguments.size() != 2) { output("Usage: --log-self-test DIRECTORY\n"); return 30; }
        ActivityLog log;
        log.start(arguments[1]);
        const std::string filler(200, 'x');
        for (int line = 0; line < 12000; ++line) {
            log.write("INFO", "rotation-fixture line=" + std::to_string(line) + " " + filler);
            if (line % 200 == 0) Sleep(2);
        }
        log.write("INFO", "sanitize-fixture one\r\ntwo\tthree");
        log.stop();
        output("log-fixture-written\n"); return 0;
    }
    if (argument == L"--diagnostics") {
        wchar_t executable[32768]{}; GetModuleFileNameW(nullptr, executable, 32768);
        output("version " + std::string(HostVersion) + "\nexe " + logUtf8(executable) + "\nstate " + logUtf8(stateDirectory) +
               "\npersonal " + logUtf8(personalPath) + "\nlog " + logUtf8(logDirectory + L"\\vietgpt.log") +
               "\nsettings " + logUtf8(settingsFile) + "\nhost " + hostStatusText() + "\n");
        return 0;
    }
    const bool personalCommand = argument == L"--learn" || argument == L"--protect-word" || argument == L"--forget-word" ||
        argument == L"--list-learned" || argument == L"--learning-on" || argument == L"--learning-off" ||
        argument == L"--audit-learned" || argument == L"--merge-personal";
    if (personalCommand) {
        LegacyImport legacy;
        if (!overrideSize) legacy = importLegacyState(personalPath);
        if (!legacy.error.empty()) output("legacy-import-failed: " + legacy.error + "\n");
        try {
            PersonalStore store(personalPath);
            if (argument == L"--audit-learned") {
                // Without --apply this only reports. The words go to this console, never to the log.
                const bool apply = arguments.size() == 2 && arguments[1] == L"--apply";
                if (arguments.size() != 1 && !apply) throw std::runtime_error("Usage: --audit-learned [--apply]");
                PersonalAudit audit;
                std::string backup;
                if (apply) {
                    if (fileExists(personalPath)) backup = logUtf8(store.backup());
                    store.transact([&](PersonalData& data) { audit = auditPersonal(data); });
                } else { auto data = store.load(); audit = auditPersonal(data); }
                std::string report;
                for (const auto& pair : audit.demoted) report += "review\t" + personalUtf8(pair.first) + "\t" + personalUtf8(pair.second) + "\n";
                report += (apply ? "applied demoted=" : "would-demote=") + std::to_string(audit.demoted.size()) +
                          " dropped-reviews=" + std::to_string(audit.droppedReviews) + "\n";
                if (!backup.empty()) report += "backup " + backup + "\n";
                output(report);
                if (apply) if (HWND existing = FindWindowW(HostClass, nullptr)) PostMessageW(existing, PersonalReload, 0, 0);
                return 0;
            }
            if (argument == L"--merge-personal") {
                if (arguments.size() != 2) throw std::runtime_error("Usage: --merge-personal FILE");
                if (!fileExists(arguments[1])) throw std::runtime_error("File to merge was not found");
                const auto other = PersonalStore(arguments[1]).load();
                std::string backup;
                if (fileExists(personalPath)) backup = logUtf8(store.backup());
                auto merged = store.transact([&](PersonalData& data) { mergePersonal(data, other); });
                output("merged protect=" + std::to_string(merged.protectedWords.size()) + " replace=" + std::to_string(merged.replacements.size()) +
                       " review=" + std::to_string(merged.reviews.size()) + " dismiss=" + std::to_string(merged.dismissedReviews.size()) + "\n" +
                       (backup.empty() ? "" : "backup " + backup + "\n"));
                if (HWND existing = FindWindowW(HostClass, nullptr)) PostMessageW(existing, PersonalReload, 0, 0);
                return 0;
            }
            if (argument == L"--list-learned") {
                auto data = store.load(); output(encodePersonal(data)); return 0;
            }
            PersonalMutation mutation{PersonalOp::Learning};
            if (argument == L"--learn") {
                if (arguments.size() != 3) throw std::runtime_error("Usage: --learn SOURCE TARGET");
                mutation = {PersonalOp::Replace, personalWord(arguments[1]), personalWord(arguments[2], true)};
                if (composition.corrector.words.count(mutation.source) || composition.corrector.english.count(mutation.source))
                    throw std::runtime_error("Keep valid dictionary/English words unchanged");
            } else if (argument == L"--protect-word" || argument == L"--forget-word") {
                if (arguments.size() != 2) throw std::runtime_error("Usage: --protect-word WORD / --forget-word WORD");
                mutation = {argument == L"--protect-word" ? PersonalOp::Protect : PersonalOp::Forget, personalWord(arguments[1])};
            } else mutation.learning = argument == L"--learning-on";
            store.update(mutation);
            if (HWND existing = FindWindowW(HostClass, nullptr)) PostMessageW(existing, PersonalReload, 0, 0);
            output("Saved personal dictionary locally\n"); return 0;
        } catch (const std::exception& error) { output(std::string("Personal dictionary: ") + error.what() + "\n"); return 30; }
    }
    if (argument == L"--self-test") return selfTest();
    if (argument == L"--benchmark-context") return benchmarkContext();
    if (argument == L"--inspect-focus") return inspectFocus();
    if (argument == L"--start-integration") {
        HWND existing = FindWindowW(HostClass, nullptr); DWORD_PTR started = 0;
        if (!existing || !SendMessageTimeoutW(existing, IntegrationStart, 0, 0, SMTO_ABORTIFHUNG, 1000, &started) || !started) return 31;
        output("Started owned integration fixture\n"); return 0;
    }
    if (argument == L"--install" || argument == L"--uninstall") {
        CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
        bool remove = argument == L"--uninstall";
        if (remove) {
            if (HWND existing = FindWindowW(HostClass, nullptr)) PostMessageW(existing, WM_CLOSE, 0, 0);
        }
        bool ok = shortcut(FOLDERID_Programs, remove);
        if (remove) ok = shortcut(FOLDERID_Startup, true) && ok;
        output(ok ? (remove ? "Removed VietGPT shortcuts\n" : "Installed VietGPT Start Menu shortcut\n") : "Shortcut operation failed\n");
        CoUninitialize(); return ok ? 0 : 20;
    }
    if (argument == L"--enable" || argument == L"--disable" || argument == L"--telex" || argument == L"--vni") {
        HWND existing = FindWindowW(HostClass, nullptr);
        if (!existing) { output("not-running\n"); return 1; }
        DWORD_PTR status{};
        if (!SendMessageTimeoutW(existing, StatusMessage, 0, 0, SMTO_ABORTIFHUNG, 1000, &status)) return 2;
        int command = argument == L"--telex" ? Telex : argument == L"--vni" ? Vni : Toggle;
        if ((command != Toggle || bool(status & 1) != (argument == L"--enable")) && !PostMessageW(existing, WM_COMMAND, command, 0)) {
            output("cannot-change: host runs with higher privileges\n"); return 3;
        }
        return 0;
    }
    if (argument == L"--quit" || argument == L"--status") {
        HWND existing = FindWindowW(HostClass, nullptr);
        if (!existing) { output("not-running\n"); return argument == L"--quit" ? 0 : 1; }
        if (argument == L"--quit") {
            // QuitRequest passes UIPI on this version; WM_CLOSE covers a host from an older build.
            const bool asked = PostMessageW(existing, QuitRequest, 0, 0) != 0;
            const bool closed = PostMessageW(existing, WM_CLOSE, 0, 0) != 0;
            if (asked || closed) return 0;
            output("cannot-quit: host runs with higher privileges; press Ctrl+Shift+F12\n"); return 3;
        }
        const auto status = hostStatusText();
        if (status == "no-answer") { output("no-answer: host runs with higher privileges or is not responding\n"); return 2; }
        output(status + "\n"); return 0;
    }
    HANDLE mutex = CreateMutexW(nullptr, TRUE, L"Local\\VietGPT.Windows.Input.0.2");
    const DWORD mutexError = GetLastError();
    if (!mutex && mutexError == ERROR_ACCESS_DENIED) {
        // A host started as administrator owns the mutex. Without this check the second
        // process ran on and failed later with a misleading "hotkey in use" message.
        constexpr wchar_t message[] = L"VietGPT đang chạy với quyền quản trị (thường do launcher XArena).\nThoát bản đó bằng Ctrl+Shift+F12 rồi mở lại nếu muốn chạy quyền thường.";
        if (argument.empty() || argument == L"--playground" || argument == L"--personal-dictionary")
            MessageBoxW(nullptr, message, L"Bàn phím VietGPT", MB_ICONINFORMATION);
        else output("already-running-elevated\n");
        return 4;
    }
    if (mutexError == ERROR_ALREADY_EXISTS) {
        HWND existing = FindWindowW(HostClass, nullptr);
        if (argument == L"--playground") PostMessageW(existing, WM_COMMAND, Playground, 0);
        if (argument == L"--personal-dictionary") PostMessageW(existing, WM_COMMAND, PersonalManager, 0);
        CloseHandle(mutex);
        // A harness that never ran must not look like one that passed.
        if (argument == L"--test-only" || argument.rfind(L"--integration-test", 0) == 0) { output("already-running\n"); return 5; }
        return 0;
    }
    integrationLearningTest = argument == L"--integration-test-learning";
    integrationPersonalFocusTest = argument == L"--integration-test-personal-focus";
    integrationTest = argument == L"--integration-test" || integrationLearningTest;
    testOnly = argument == L"--test-only" || integrationTest || integrationPersonalFocusTest;
    if (integrationLearningTest || integrationPersonalFocusTest) {
        wchar_t absolute[32768]{}, cache[32768]{};
        GetFullPathNameW(personalPath.c_str(), 32768, absolute, nullptr);
        GetFullPathNameW((moduleDirectory() + L"\\..\\.cache\\").c_str(), 32768, cache, nullptr);
        if (!overrideSize || lower(absolute).find(lower(cache)) != 0) { output("Personal harness requires a VIETGPT_PERSONAL_FILE inside repo .cache\n"); return 31; }
        personalPath = absolute;
    }
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    CreateDirectoryW(stateDirectory.c_str(), nullptr);
    // Elevated: read the per-user state, never write it. The folder belongs to the normal-privilege
    // user, so a planted junction would redirect log rotation, .tmp files or settings anywhere.
    elevatedHost = hostIntegrity() >= SECURITY_MANDATORY_HIGH_RID;
    LegacyImport legacy;
    if (!testOnly && !overrideSize && !elevatedHost) legacy = importLegacyState(personalPath);
    // Tests log only into a directory they own, so they cannot mix with the user's log.
    const bool loggingAllowed = !elevatedHost &&
        (testOnly ? !overrideValue(L"VIETGPT_STATE_DIR").empty()
                  : GetPrivateProfileIntW(L"VietGPT", L"logging", 1, settingsFile.c_str()) != 0);
    if (loggingAllowed) {
        activityLog.start(logDirectory);
        installCrashLog(activityLog.path());
    }
    {
        wchar_t executable[32768]{}; GetModuleFileNameW(nullptr, executable, 32768);
        WIN32_FILE_ATTRIBUTE_DATA info{};
        GetFileAttributesExW(executable, GetFileExInfoStandard, &info);
        activityLog.write("INFO", std::string("host.start version=") + HostVersion + " test=" + (testOnly ? "1" : "0") +
                                  " elevated=" + (elevatedHost ? "1" : "0") + " exe=\"" + logUtf8(executable) + "\" exe_size=" +
                                  std::to_string(info.nFileSizeLow) + " state=\"" + logUtf8(stateDirectory) + "\"");
    }
    if (legacy.imported)
        activityLog.write("INFO", "personal.imported demoted=" + std::to_string(legacy.audit.demoted.size()) +
                                  " dropped_reviews=" + std::to_string(legacy.audit.droppedReviews));
    if (!legacy.error.empty()) activityLog.write("ERROR", "personal.import_failed message=\"" + legacy.error + "\"");
    if (!testOnly) {
        logDetail = GetPrivateProfileIntW(L"VietGPT", L"log_detail", 0, settingsFile.c_str()) != 0;
        enabled = GetPrivateProfileIntW(L"VietGPT", L"enabled", 1, settingsFile.c_str()) != 0;
        composition.automatic = GetPrivateProfileIntW(L"VietGPT", L"autocorrect", 1, settingsFile.c_str()) != 0;
        wchar_t mode[20]{}; GetPrivateProfileStringW(L"VietGPT", L"method", L"telex", mode, 20, settingsFile.c_str());
        method = wcscmp(mode, L"vni") == 0;
    }
    if (!testOnly || integrationLearningTest || integrationPersonalFocusTest) {
        try {
            applyPersonal(PersonalStore(personalPath).load());
            activityLog.write("INFO", "personal.loaded protect=" + std::to_string(personalData.protectedWords.size()) +
                                      " replace=" + std::to_string(personalData.replacements.size()) +
                                      " review=" + std::to_string(personalData.reviews.size()) +
                                      " dismiss=" + std::to_string(personalData.dismissedReviews.size()));
        } catch (const std::exception& error) {
            personalData.learning = false; personalError = utf8(error.what(), int(strlen(error.what())));
            activityLog.write("ERROR", std::string("personal.load_failed message=\"") + error.what() + "\"");
        }
        learningRestartFixture = integrationLearningTest && personalData.protectedWords.count(L"t\u00f4ii") && personalData.replacements.count(L"bizt");
    }
    composition.engine.configure(method);
    WNDCLASSW host{}; host.lpfnWndProc = hostProcedure; host.hInstance = instance; host.lpszClassName = HostClass;
    if (!RegisterClassW(&host)) { output("RegisterClass failed: " + std::to_string(GetLastError()) + "\n"); return 11; }
    WNDCLASSW playground{}; playground.lpfnWndProc = testProcedure; playground.hInstance = instance;
    playground.lpszClassName = TestClass; playground.hCursor = LoadCursorW(nullptr, IDC_IBEAM);
    playground.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1);
    if (!RegisterClassW(&playground)) { output("Test RegisterClass failed: " + std::to_string(GetLastError()) + "\n"); return 12; }
    WNDCLASSW personalClass{}; personalClass.lpfnWndProc = personalProcedure; personalClass.hInstance = instance;
    personalClass.lpszClassName = PersonalClass; personalClass.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    personalClass.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1);
    if (!RegisterClassW(&personalClass)) { output("Personal window registration failed\n"); return 12; }
    hostWindow = CreateWindowExW(WS_EX_TOOLWINDOW, HostClass, L"Bàn phím VietGPT", WS_POPUP, 0,0,0,0, nullptr,nullptr,instance,nullptr);
    if (!hostWindow) { output("CreateWindow failed: " + std::to_string(GetLastError()) + "\n"); return 13; }
    // UIPI otherwise blocks these for a host started as administrator: status and quit from a
    // normal-privilege CLI, and the taskbar's request to re-add the icon after Explorer restarts.
    for (UINT allowed : {StatusMessage, QuitRequest, RegisterWindowMessageW(L"TaskbarCreated")})
        ChangeWindowMessageFilterEx(hostWindow, allowed, MSGFLT_ALLOW, nullptr);
    // Input stalls for the whole desktop if this thread is starved while it owns the hook.
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_ABOVE_NORMAL);
    uiFont = CreateFontW(-18,0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,DEFAULT_QUALITY,DEFAULT_PITCH,L"Segoe UI");
    vietnameseIcon = makeIcon(L'V', RGB(239,108,0));
    englishIcon = makeIcon(L'E', RGB(46,125,50));
    tray.cbSize = sizeof(tray); tray.hWnd = hostWindow; tray.uID = 1;
    tray.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP; tray.uCallbackMessage = TrayMessage;
    tray.hIcon = vietnameseIcon; wcscpy_s(tray.szTip, L"Bàn phím VietGPT");
    Shell_NotifyIconW(NIM_ADD, &tray); updateTray();
    if (!testOnly || integrationLearningTest || integrationPersonalFocusTest) {
        personalWorker.start(personalPath, hostWindow, PersonalUpdated, personalData, elevatedHost);
        if (personalError.empty()) personalWorker.submit({PersonalOp::Ensure});
        SetTimer(hostWindow, 100, 2000, nullptr);
    }
    lastHookTick.store(GetTickCount());
    keyboardHook = SetWindowsHookExW(WH_KEYBOARD_LL, keyboard, instance, 0);
    mouseHook = SetWindowsHookExW(WH_MOUSE_LL, mouse, instance, 0);
    focusHook = SetWinEventHook(EVENT_OBJECT_FOCUS, EVENT_OBJECT_FOCUS, nullptr, focusChanged, 0,0,WINEVENT_OUTOFCONTEXT);
    foregroundHook = SetWinEventHook(EVENT_SYSTEM_FOREGROUND, EVENT_SYSTEM_FOREGROUND, nullptr, focusChanged, 0,0,WINEVENT_OUTOFCONTEXT);
    if (!keyboardHook || !mouseHook || !focusHook || !foregroundHook) {
        activityLog.write("ERROR", "hook.install_failed error=" + std::to_string(GetLastError()));
        activityLog.stop();
        Shell_NotifyIconW(NIM_DELETE, &tray);
        MessageBoxW(nullptr, L"Không khởi tạo được hook Windows. VietGPT sẽ thoát.", L"Bàn phím VietGPT", MB_ICONERROR); return 2;
    }
    if (!RegisterHotKey(hostWindow, 1, MOD_CONTROL | MOD_SHIFT | MOD_NOREPEAT, VK_SPACE) ||
        !RegisterHotKey(hostWindow, 2, MOD_CONTROL | MOD_SHIFT | MOD_NOREPEAT, VK_F12)) {
        // Typing still works and the tray menu still toggles, so this is not worth quitting for.
        activityLog.write("ERROR", "hotkey.register_failed error=" + std::to_string(GetLastError()));
        tray.uFlags |= NIF_INFO;
        wcscpy_s(tray.szInfoTitle, L"VietGPT: phím tắt đang bị chiếm");
        wcscpy_s(tray.szInfo, L"Ứng dụng khác đang dùng phím tắt của VietGPT. Bộ gõ vẫn chạy; bật/tắt bằng menu ở khay hệ thống.");
        tray.dwInfoFlags = NIIF_WARNING; Shell_NotifyIconW(NIM_MODIFY, &tray);
        tray.uFlags &= ~NIF_INFO;
    }
    logMode();
    SetTimer(hostWindow, WatchdogTimer, WatchdogMs, nullptr);
    // Without it the worker simply keeps its idle poll while locked.
    const bool sessionNotify = WTSRegisterSessionNotification(hostWindow, NOTIFY_FOR_THIS_SESSION) != FALSE;
    workerWake = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    std::thread(accessibilityWorker).detach();
    if (testOnly || argument == L"--playground") openPlayground();
    if (argument == L"--personal-dictionary" || integrationPersonalFocusTest) openPersonalWindow();
    if (testOnly && !integrationPersonalFocusTest && !testWindow) { output("Test CreateWindow failed: " + std::to_string(GetLastError()) + "\n"); return 14; }
    if (integrationPersonalFocusTest) SetTimer(hostWindow, 98, 100, nullptr);
    if (integrationTest && std::find(arguments.begin(), arguments.end(), L"--wait-start") == arguments.end()) SetTimer(hostWindow, 99, 500, nullptr);
    MSG message;
    while (GetMessageW(&message, nullptr, 0, 0) > 0) {
        // Gives the manager window Tab/Shift+Tab between its controls.
        if (personalWindow && IsDialogMessageW(personalWindow, &message)) continue;
        TranslateMessage(&message); DispatchMessageW(&message);
    }
    workerRunning.store(false);
    if (workerWake) SetEvent(workerWake);
    if (sessionNotify) WTSUnRegisterSessionNotification(hostWindow);
    UnhookWindowsHookEx(keyboardHook); UnhookWindowsHookEx(mouseHook);
    if (!testOnly || integrationLearningTest || integrationPersonalFocusTest) {
        while (!pendingLearning.empty()) { personalWorker.submit(std::move(pendingLearning.front())); pendingLearning.pop_front(); }
        personalWorker.stop(); // Flush choices outside the hook before exiting.
    }
    UnhookWinEvent(focusHook); UnhookWinEvent(foregroundHook);
    UnregisterHotKey(hostWindow, 1); UnregisterHotKey(hostWindow, 2);
    Shell_NotifyIconW(NIM_DELETE, &tray);
    if (testWindow) DestroyWindow(testWindow);
    if (personalWindow) DestroyWindow(personalWindow);
    DestroyIcon(vietnameseIcon); DestroyIcon(englishIcon); DeleteObject(uiFont);
    composition.reset(); CloseHandle(mutex); CoUninitialize();
    logStats("exit");
    activityLog.write("INFO", "host.stop");
    activityLog.stop();
    // UIA providers may be hung. Do not wait for a cross-process COM thread.
    ExitProcess(UINT(message.wParam));
}
