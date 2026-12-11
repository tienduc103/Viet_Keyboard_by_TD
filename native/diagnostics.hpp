// SPDX-License-Identifier: GPL-2.0-or-later
// Activity log for support: lifecycle, errors and aggregate counters.
// Callers pass metadata only. Typed text, tokens, clipboard data, window titles
// and control values must never reach this file, whatever the log level.
#pragma once
#include <windows.h>
#include <atomic>
#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <deque>
#include <exception>
#include <mutex>
#include <string>
#include <thread>

namespace viet_keyboard {
constexpr ULONGLONG LogMaxBytes = 512 * 1024;
constexpr int LogOldFiles = 2;  // viet_keyboard.log plus viet_keyboard.1.log and viet_keyboard.2.log: at most 1.5 MiB.
constexpr size_t LogMaxPendingLines = 1024;

inline std::string logUtf8(const std::wstring& text) {
    if (text.empty()) return {};
    int size = WideCharToMultiByte(CP_UTF8, 0, text.data(), int(text.size()), nullptr, 0, nullptr, nullptr);
    std::string result(size_t(size > 0 ? size : 0), '\0');
    if (size > 0) WideCharToMultiByte(CP_UTF8, 0, text.data(), int(text.size()), result.data(), size, nullptr, nullptr);
    return result;
}

// Hook-side numbers. The hook only bumps these and never touches the log itself.
struct HostCounters {
    using Count = std::atomic<unsigned long long>;
    Count keys{0}, composed{0}, boundaries{0}, corrections{0}, undos{0}, reviewsQueued{0}, pairsQueued{0};
    Count passDisabled{0}, passModifier{0}, passNotText{0}, passLayout{0}, passMenu{0};
    Count policyDenied{0}, policyStale{0}, policyOtherFocus{0};
    Count midWordResets{0}, focusEventsIgnored{0}, injected{0}, injectFailed{0}, foregroundRaces{0}, hookExceptions{0};
    Count hookSlow{0}, hookMaxMicros{0}, hookReinstalls{0}, uiaRuns{0}, uiaFailures{0};
    // Watchdog lag while a higher-integrity window is in front: its input never reaches this hook.
    Count reinstallsSkipped{0};
    // Watchdog lag while the foreground app is one Viet Keyboard by TD does not compose in (a VM holding input).
    Count reinstallsSkippedPassThrough{0};
};

class ActivityLog {
    std::mutex mutex;
    std::condition_variable changed;
    std::deque<std::string> pending;
    std::thread worker;
    std::wstring file;
    bool running = false, stopping = false;
    unsigned long long dropped = 0;

    static std::wstring generation(const std::wstring& path, int index) {
        auto stem = path.substr(0, path.size() - 4);  // Without ".log".
        return stem + L"." + std::to_wstring(index) + L".log";
    }
    void rotateIfNeeded(size_t incoming) const {
        WIN32_FILE_ATTRIBUTE_DATA info{};
        if (!GetFileAttributesExW(file.c_str(), GetFileExInfoStandard, &info)) return;
        ULONGLONG size = (ULONGLONG(info.nFileSizeHigh) << 32) | info.nFileSizeLow;
        if (size + incoming <= LogMaxBytes) return;
        for (int index = LogOldFiles; index > 1; --index)
            MoveFileExW(generation(file, index - 1).c_str(), generation(file, index).c_str(), MOVEFILE_REPLACE_EXISTING);
        MoveFileExW(file.c_str(), generation(file, 1).c_str(), MOVEFILE_REPLACE_EXISTING);
    }
    void append(const std::string& batch) const {
        rotateIfNeeded(batch.size());
        // Reopened per batch so the file can be read, copied or removed at any time.
        // No flush: a process crash cannot lose what the OS already holds.
        HANDLE handle = CreateFileW(file.c_str(), FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                                    nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (handle == INVALID_HANDLE_VALUE) return;  // Logging must never disturb typing.
        DWORD written = 0;
        WriteFile(handle, batch.data(), DWORD(batch.size()), &written, nullptr);
        CloseHandle(handle);
    }
    void run() {
        for (;;) {
            std::deque<std::string> lines; unsigned long long lost = 0;
            {
                std::unique_lock<std::mutex> lock(mutex);
                changed.wait(lock, [&] { return stopping || !pending.empty(); });
                if (pending.empty() && stopping) return;
                lines.swap(pending); lost = dropped; dropped = 0;
            }
            std::string batch;
            for (const auto& line : lines) batch += line;
            if (lost) batch += "log.dropped lines=" + std::to_string(lost) + "\n";
            append(batch);
        }
    }

public:
    ~ActivityLog() { stop(); }
    const std::wstring& path() const { return file; }
    void start(const std::wstring& directory) {
        std::lock_guard<std::mutex> lock(mutex);
        if (running) return;
        CreateDirectoryW(directory.c_str(), nullptr);
        file = directory + L"\\viet_keyboard.log";
        running = true; stopping = false;
        worker = std::thread([this] { run(); });
    }
    // Never call from the keyboard callback: a brief lock is still a wait.
    void write(const char* level, const std::string& message) {
        SYSTEMTIME now{}; GetLocalTime(&now);
        TIME_ZONE_INFORMATION zone{};
        DWORD zoneId = GetTimeZoneInformation(&zone);
        LONG bias = -(zone.Bias + (zoneId == TIME_ZONE_ID_DAYLIGHT ? zone.DaylightBias : zone.StandardBias));
        char stamp[64]{};
        snprintf(stamp, sizeof(stamp), "%04u-%02u-%02uT%02u:%02u:%02u.%03u%c%02ld:%02ld", now.wYear, now.wMonth, now.wDay,
                 now.wHour, now.wMinute, now.wSecond, now.wMilliseconds, bias < 0 ? '-' : '+', labs(bias) / 60, labs(bias) % 60);
        std::string line = std::string(stamp) + " " + level + " " + std::to_string(GetCurrentProcessId()) + " " + message;
        for (char& c : line) if (c == '\r' || c == '\n' || c == '\t') c = ' ';
        line += '\n';
        std::lock_guard<std::mutex> lock(mutex);
        if (!running) return;
        if (pending.size() >= LogMaxPendingLines) { ++dropped; return; }
        pending.push_back(std::move(line)); changed.notify_one();
    }
    void stop() {
        {
            std::lock_guard<std::mutex> lock(mutex);
            if (!running) return;
            stopping = true; changed.notify_all();
        }
        if (worker.joinable()) worker.join();
        std::lock_guard<std::mutex> lock(mutex);
        running = false;
    }
};

// Crash record only: code and addresses, resolved later against VietKeyboard.pdb.
// No dump is written because process memory can hold the word being typed.
inline wchar_t crashLogPath[1024]{};
inline void writeCrashLine(const char* line) {
    if (!crashLogPath[0]) return;
    HANDLE handle = CreateFileW(crashLogPath, FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                                nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (handle == INVALID_HANDLE_VALUE) return;
    DWORD written = 0;
    WriteFile(handle, line, DWORD(lstrlenA(line)), &written, nullptr);
    CloseHandle(handle);
}
inline void formatCrashStamp(char* buffer) {
    SYSTEMTIME now{}; GetLocalTime(&now);
    wsprintfA(buffer, "%04u-%02u-%02uT%02u:%02u:%02u.%03u", now.wYear, now.wMonth, now.wDay,
              now.wHour, now.wMinute, now.wSecond, now.wMilliseconds);
}
inline LONG WINAPI crashFilter(EXCEPTION_POINTERS* info) {
    char stamp[32]{}, line[256]{};
    formatCrashStamp(stamp);
    wsprintfA(line, "%s CRASH %lu code=0x%08lX address=0x%p exe_base=0x%p thread=%lu\n", stamp, GetCurrentProcessId(),
              info->ExceptionRecord->ExceptionCode, info->ExceptionRecord->ExceptionAddress,
              static_cast<void*>(GetModuleHandleW(nullptr)), GetCurrentThreadId());
    writeCrashLine(line);
    return EXCEPTION_CONTINUE_SEARCH;
}
inline void crashTerminate() {
    char stamp[32]{}, line[160]{};
    formatCrashStamp(stamp);
    wsprintfA(line, "%s CRASH %lu std::terminate thread=%lu\n", stamp, GetCurrentProcessId(), GetCurrentThreadId());
    writeCrashLine(line);
    std::abort();
}
inline void installCrashLog(const std::wstring& logFile) {
    if (logFile.size() >= ARRAYSIZE(crashLogPath)) return;
    lstrcpyW(crashLogPath, logFile.c_str());
    SetUnhandledExceptionFilter(crashFilter);
    std::set_terminate(crashTerminate);
}
}
