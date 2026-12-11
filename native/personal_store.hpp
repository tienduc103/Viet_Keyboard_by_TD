// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include "windows_core.hpp"
#include <wincrypt.h>
#include <condition_variable>
#include <deque>
#include <mutex>
#include <thread>

namespace viet_keyboard {
constexpr size_t PersonalMaxEntries = 1024, PersonalMaxBytes = 131072;
// Review rows are optional hints: they stop growing here so real choices still fit.
constexpr size_t PersonalReviewReserveBytes = 16384;
// At rest the file is a DPAPI blob bound to the Windows user: other accounts, an offline copy of
// the disk, a backup or a synced folder cannot read it. Any program running as the same user can,
// so this does not protect against malware already running in the session.
// Format: magic line, then the CryptProtectData output of the plain "VietKeyboard-Personal\t1" text.
// A plain file from an older build is still read and is re-saved sealed on its next transaction.
// Files written before the rename to Viet Keyboard by TD carry the "VietGPT-" names; they are
// still read and are re-saved with the current names.
constexpr char PersonalSealMagic[] = "VietKeyboard-Personal-DPAPI\t1\n";
constexpr char PersonalLegacySealMagic[] = "VietGPT-Personal-DPAPI\t1\n";
constexpr size_t PersonalSealMagicSize = sizeof(PersonalSealMagic) - 1, PersonalSealOverhead = 4096;
constexpr size_t PersonalLegacySealMagicSize = sizeof(PersonalLegacySealMagic) - 1;
inline DATA_BLOB personalEntropy() {
    // Do not change: every sealed file, old or new, is encrypted with exactly these bytes.
    static const char value[] = "VietGPT personal dictionary v1";
    return DATA_BLOB{DWORD(sizeof(value) - 1), reinterpret_cast<BYTE*>(const_cast<char*>(value))};
}
// Length of the seal line at the start of raw, or 0 for a plain file.
inline size_t personalSealPrefix(const std::string& raw) {
    if (raw.compare(0, PersonalSealMagicSize, PersonalSealMagic) == 0) return PersonalSealMagicSize;
    if (raw.compare(0, PersonalLegacySealMagicSize, PersonalLegacySealMagic) == 0) return PersonalLegacySealMagicSize;
    return 0;
}
inline bool personalSealed(const std::string& raw) { return personalSealPrefix(raw) != 0; }
inline std::string sealPersonal(const std::string& plain) {
    DATA_BLOB input{DWORD(plain.size()), reinterpret_cast<BYTE*>(const_cast<char*>(plain.data()))}, output{};
    auto entropy = personalEntropy();
    if (!CryptProtectData(&input, L"Viet Keyboard by TD personal dictionary", &entropy, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN, &output))
        throw std::runtime_error("Cannot encrypt personal dictionary; preserving previous file");
    std::string result(PersonalSealMagic, PersonalSealMagicSize);
    result.append(reinterpret_cast<const char*>(output.pbData), output.cbData);
    SecureZeroMemory(output.pbData, output.cbData); LocalFree(output.pbData);
    return result;
}
inline std::string unsealPersonal(const std::string& raw) {
    const auto prefix = personalSealPrefix(raw);
    DATA_BLOB input{DWORD(raw.size() - prefix), reinterpret_cast<BYTE*>(const_cast<char*>(raw.data() + prefix))}, output{};
    auto entropy = personalEntropy();
    if (!CryptUnprotectData(&input, nullptr, &entropy, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN, &output))
        throw std::runtime_error("Cannot decrypt personal dictionary (another Windows user or machine?); preserving file");
    std::string result(reinterpret_cast<const char*>(output.pbData), output.cbData);
    SecureZeroMemory(output.pbData, output.cbData); LocalFree(output.pbData);
    return result;
}
inline std::wstring personalWord(const std::wstring& input, bool target = false) {
    auto word = normalize(input);
    if (!target) word = lower(word);
    if (word.empty() || word.size() > 32) throw std::runtime_error("Personal word must contain 1-32 letters");
    std::vector<WORD> types(word.size());
    if (!GetStringTypeW(CT_CTYPE1, word.data(), int(word.size()), types.data())) throw std::runtime_error("Cannot validate personal word");
    for (auto type : types) if (!(type & C1_ALPHA)) throw std::runtime_error("Personal words cannot contain spaces, numbers or symbols");
    return word;
}
inline std::string personalUtf8(const std::wstring& text) {
    int size = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, text.data(), int(text.size()), nullptr, 0, nullptr, nullptr);
    if (size <= 0 && !text.empty()) throw std::runtime_error("Invalid personal Unicode");
    std::string result(size, '\0');
    if (size) WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, text.data(), int(text.size()), result.data(), size, nullptr, nullptr);
    return result;
}
struct PersonalData {
    struct Review { std::wstring suggestion, context; bool operator==(const Review& other) const { return suggestion == other.suggestion && context == other.context; } };
    bool learning = true;
    std::set<std::wstring> protectedWords;
    std::map<std::wstring, std::wstring> replacements;
    std::map<std::wstring, Review> reviews;
    std::set<std::pair<std::wstring, std::wstring>> dismissedReviews;
    bool operator==(const PersonalData& other) const {
        return learning == other.learning && protectedWords == other.protectedWords && replacements == other.replacements &&
               reviews == other.reviews && dismissedReviews == other.dismissedReviews;
    }
};
inline std::wstring personalContext(const std::wstring& input) {
    if (input.size() > 128 || input.find_first_of(L"\t\r\n") != std::wstring::npos)
        throw std::runtime_error("Review context is invalid");
    size_t start = 0, count = 0;
    while (start < input.size()) {
        auto end = input.find(L' ', start); if (end == std::wstring::npos) end = input.size();
        auto word = input.substr(start, end - start);
        if (word.empty() || personalWord(word) != word || ++count > 3) throw std::runtime_error("Review context is invalid");
        start = end + 1;
    }
    return input;
}
inline PersonalData decodePersonal(const std::string& raw) {
    if (raw.size() > PersonalMaxBytes) throw std::runtime_error("Personal file is too large");
    auto text = utf8(raw.data(), int(raw.size()));
    std::vector<std::wstring> lines;
    for (size_t start = 0; start < text.size();) {
        size_t end = text.find(L'\n', start); if (end == std::wstring::npos) end = text.size();
        auto line = text.substr(start, end - start); if (!line.empty() && line.back() == L'\r') line.pop_back();
        lines.push_back(line); start = end + 1;
    }
    if (lines.size() < 2 || (lines[0] != L"VietKeyboard-Personal\t1" && lines[0] != L"VietGPT-Personal\t1") ||
        (lines[1] != L"learning\t0" && lines[1] != L"learning\t1"))
        throw std::runtime_error("Invalid personal file format/version; preserving file");
    PersonalData result; result.learning = lines[1] == L"learning\t1";
    for (size_t i = 2; i < lines.size(); ++i) {
        const auto& line = lines[i]; auto first = line.find(L'\t');
        if (first == std::wstring::npos) throw std::runtime_error("Invalid personal record");
        auto kind = line.substr(0, first), rest = line.substr(first + 1);
        if (kind == L"protect") {
            auto word = personalWord(rest);
            if (word != rest || !result.protectedWords.insert(word).second) throw std::runtime_error("Duplicate or noncanonical personal word");
        } else if (kind == L"replace") {
            auto split = rest.find(L'\t'); if (split == std::wstring::npos) throw std::runtime_error("Invalid personal replacement");
            auto source = rest.substr(0, split), target = rest.substr(split + 1);
            if (source != personalWord(source) || target != personalWord(target, true) || source == target ||
                !result.replacements.emplace(source, target).second) throw std::runtime_error("Invalid or duplicate personal replacement");
        } else if (kind == L"review") {
            auto second = rest.find(L'\t'), third = second == std::wstring::npos ? std::wstring::npos : rest.find(L'\t', second + 1);
            if (second == std::wstring::npos || third == std::wstring::npos) throw std::runtime_error("Invalid review record");
            auto source = rest.substr(0, second), suggestion = rest.substr(second + 1, third - second - 1), context = rest.substr(third + 1);
            if (source != personalWord(source) || suggestion != personalWord(suggestion, true) || context != personalContext(context) ||
                !result.reviews.emplace(source, PersonalData::Review{suggestion, context}).second)
                throw std::runtime_error("Invalid or duplicate review record");
        } else if (kind == L"dismiss") {
            auto split = rest.find(L'\t'); if (split == std::wstring::npos) throw std::runtime_error("Invalid dismissed review");
            auto source = rest.substr(0, split), suggestion = rest.substr(split + 1);
            if (source != personalWord(source) || suggestion != personalWord(suggestion, true) ||
                !result.dismissedReviews.emplace(source, suggestion).second)
                throw std::runtime_error("Invalid or duplicate dismissed review");
        } else throw std::runtime_error("Unknown personal record");
    }
    if (result.protectedWords.size() + result.replacements.size() > PersonalMaxEntries) throw std::runtime_error("Personal dictionary exceeds 1024 entries");
    for (const auto& word : result.protectedWords) if (result.replacements.count(word)) throw std::runtime_error("Conflicting personal choices for one word");
    for (const auto& word : result.protectedWords) if (result.reviews.count(word)) throw std::runtime_error("Review conflicts with personal choice");
    for (const auto& entry : result.replacements) if (result.reviews.count(entry.first)) throw std::runtime_error("Review conflicts with personal choice");
    for (const auto& entry : result.reviews)
        if (result.dismissedReviews.count({entry.first, entry.second.suggestion})) throw std::runtime_error("Review conflicts with dismissed pair");
    return result;
}
// File bytes without the round-trip validation; use encodePersonal() for anything written.
inline std::string serializePersonal(const PersonalData& data) {
    std::wstring text = L"VietKeyboard-Personal\t1\nlearning\t" + std::wstring(data.learning ? L"1\n" : L"0\n");
    for (const auto& word : data.protectedWords) text += L"protect\t" + word + L"\n";
    for (const auto& entry : data.replacements) text += L"replace\t" + entry.first + L"\t" + entry.second + L"\n";
    for (const auto& entry : data.reviews)
        text += L"review\t" + entry.first + L"\t" + entry.second.suggestion + L"\t" + entry.second.context + L"\n";
    for (const auto& entry : data.dismissedReviews) text += L"dismiss\t" + entry.first + L"\t" + entry.second + L"\n";
    return personalUtf8(text);
}
inline std::string encodePersonal(const PersonalData& data) {
    auto raw = serializePersonal(data); decodePersonal(raw); return raw; // Same bounds both directions.
}
// A new choice for `source` supersedes any review the user dismissed for it.
inline void eraseDismissedFor(PersonalData& data, const std::wstring& source) {
    for (auto it = data.dismissedReviews.lower_bound({source, std::wstring()});
         it != data.dismissedReviews.end() && it->first == source;) it = data.dismissedReviews.erase(it);
}
// Older builds learned pairs from valid words (cô -> có, cửa -> của, tool -> tôi) and queued
// almost every word typed. A pair whose source is a well-formed word or English returns to the
// review queue for an explicit decision; rows the current policy would not create are dropped.
struct PersonalAudit { std::vector<std::pair<std::wstring, std::wstring>> demoted; size_t droppedReviews = 0; };
inline PersonalAudit auditPersonal(PersonalData& data) {
    PersonalAudit audit;
    const Corrector reference;
    for (auto it = data.reviews.begin(); it != data.reviews.end();) {
        if (reference.reviewSuggestion(it->first).empty()) { it = data.reviews.erase(it); ++audit.droppedReviews; }
        else ++it;
    }
    for (auto it = data.replacements.begin(); it != data.replacements.end();) {
        if (!vietnameseSyllable(it->first) && !reference.english.count(it->first)) { ++it; continue; }
        audit.demoted.push_back(*it);
        if (!data.dismissedReviews.count(*it)) data.reviews[it->first] = {it->second, L""};
        it = data.replacements.erase(it);
    }
    return audit;
}
// Combine another copy of the store. `protect` comes from an undo or an explicit choice,
// so it beats a pair for the same word; otherwise the current store keeps its own choice.
inline void mergePersonal(PersonalData& into, const PersonalData& other) {
    for (const auto& word : other.protectedWords) {
        into.protectedWords.insert(word); into.replacements.erase(word); into.reviews.erase(word);
    }
    for (const auto& entry : other.replacements) {
        if (into.protectedWords.count(entry.first) || into.replacements.count(entry.first)) continue;
        into.replacements.insert(entry); into.reviews.erase(entry.first);
    }
    for (const auto& pair : other.dismissedReviews) {
        into.dismissedReviews.insert(pair);
        auto review = into.reviews.find(pair.first);
        if (review != into.reviews.end() && review->second.suggestion == pair.second) into.reviews.erase(review);
    }
    for (const auto& entry : other.reviews) {
        if (into.protectedWords.count(entry.first) || into.replacements.count(entry.first) || into.reviews.count(entry.first) ||
            into.dismissedReviews.count({entry.first, entry.second.suggestion})) continue;
        into.reviews.insert(entry);
    }
}
enum class PersonalOp { Reload, Ensure, Protect, Undo, Replace, AutoReplace, Forget, Review, DismissReview, RestoreReview, Learning };
struct PersonalMutation { PersonalOp kind; std::wstring source, target; bool learning = true; std::wstring context; };
struct PersonalHandle {
    HANDLE value = INVALID_HANDLE_VALUE;
    ~PersonalHandle() { if (value != INVALID_HANDLE_VALUE) CloseHandle(value); }
};
struct PersonalStore {
    std::wstring path;
    explicit PersonalStore(std::wstring file) : path(std::move(file)) {}
    PersonalData load() const { return load(nullptr); }
    // sealed reports whether the file on disk was already encrypted (true when there is no file).
    PersonalData load(bool* sealed) const {
        if (sealed) *sealed = true;
        PersonalHandle file; file.value = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
            nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (file.value == INVALID_HANDLE_VALUE) {
            if (GetLastError() == ERROR_FILE_NOT_FOUND || GetLastError() == ERROR_PATH_NOT_FOUND) return {};
            throw std::runtime_error("Cannot read personal dictionary");
        }
        LARGE_INTEGER size{};
        if (!GetFileSizeEx(file.value, &size) || size.QuadPart > PersonalMaxBytes + PersonalSealOverhead || size.QuadPart < 0)
            throw std::runtime_error("Invalid personal dictionary size");
        std::string raw(size_t(size.QuadPart), '\0'); DWORD read = 0;
        if (!ReadFile(file.value, raw.data(), DWORD(raw.size()), &read, nullptr) || read != raw.size())
            throw std::runtime_error("Cannot read complete personal dictionary");
        if (!personalSealed(raw)) {
            if (sealed) *sealed = false;
            return decodePersonal(raw);
        }
        // A pre-rename envelope is re-saved with the current magic, like a plain file.
        if (sealed && personalSealPrefix(raw) != PersonalSealMagicSize) *sealed = false;
        auto plain = unsealPersonal(raw);
        auto data = decodePersonal(plain);
        SecureZeroMemory(plain.data(), plain.size());
        return data;
    }
    void write(const PersonalData& data) const {
        auto plain = encodePersonal(data); auto raw = sealPersonal(plain); auto temporary = path + L".tmp";
        SecureZeroMemory(plain.data(), plain.size());
        {
            PersonalHandle file; file.value = CreateFileW(temporary.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
            if (file.value == INVALID_HANDLE_VALUE) throw std::runtime_error("Cannot write personal dictionary");
            DWORD written = 0;
            if (!WriteFile(file.value, raw.data(), DWORD(raw.size()), &written, nullptr) || written != raw.size() || !FlushFileBuffers(file.value))
                throw std::runtime_error("Cannot flush personal dictionary; preserving previous file");
        }
        if (!MoveFileExW(temporary.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
            throw std::runtime_error("Cannot replace personal dictionary; preserving previous file");
    }
    // Lock, merge with the latest file, apply one change, then replace atomically.
    template <class Mutate> PersonalData transact(Mutate&& mutate) const {
        auto split = path.find_last_of(L"\\/");
        if (split != std::wstring::npos) CreateDirectoryW(path.substr(0, split).c_str(), nullptr);
        PersonalHandle lock; auto lockPath = path + L".lock";
        lock.value = CreateFileW(lockPath.c_str(), GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE,
            nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (lock.value == INVALID_HANDLE_VALUE) throw std::runtime_error("Cannot lock personal dictionary");
        OVERLAPPED region{}; auto deadline = GetTickCount64() + 1000;
        while (!LockFileEx(lock.value, LOCKFILE_EXCLUSIVE_LOCK | LOCKFILE_FAIL_IMMEDIATELY, 0, 1, 0, &region)) {
            if (GetTickCount64() >= deadline) throw std::runtime_error("Personal dictionary is busy; choice not saved");
            Sleep(20); // Worker/CLI only, never the keyboard callback.
        }
        // Closing the handle releases the byte lock on every error path.
        const bool existed = GetFileAttributesW(path.c_str()) != INVALID_FILE_ATTRIBUTES;
        bool sealed = true;
        auto data = load(&sealed); const auto before = data;
        mutate(data);
        // Nothing changed: no rewrite or flush for a word typed again. A plain file from an
        // older build is rewritten once so it is encrypted from then on.
        if (!existed || !sealed || !(data == before)) write(data);
        return data;
    }
    PersonalData update(const PersonalMutation& mutation) const {
        return transact([&](PersonalData& data) {
            if ((mutation.kind == PersonalOp::Undo || mutation.kind == PersonalOp::AutoReplace || mutation.kind == PersonalOp::Review) && !data.learning) return;
            if (mutation.kind == PersonalOp::Protect || mutation.kind == PersonalOp::Undo) {
                auto source = personalWord(mutation.source); data.protectedWords.insert(source); data.replacements.erase(source); data.reviews.erase(source);
                eraseDismissedFor(data, source);
            }
            else if (mutation.kind == PersonalOp::Replace || mutation.kind == PersonalOp::AutoReplace) {
                auto source = personalWord(mutation.source), target = personalWord(mutation.target, true);
                if (source == target) throw std::runtime_error("Personal source and target must differ");
                data.replacements[source] = target; data.protectedWords.erase(source); data.reviews.erase(source);
                eraseDismissedFor(data, source);
            } else if (mutation.kind == PersonalOp::Forget) {
                auto source = personalWord(mutation.source); data.protectedWords.erase(source); data.replacements.erase(source);
            } else if (mutation.kind == PersonalOp::Review) {
                auto source = personalWord(mutation.source), suggestion = personalWord(mutation.target, true);
                auto context = personalContext(mutation.context);
                if (!data.protectedWords.count(source) && !data.replacements.count(source) &&
                    !data.dismissedReviews.count({source, suggestion}) &&
                    // Only the size matters here; `data` was validated when it was loaded.
                    (data.reviews.count(source) || serializePersonal(data).size() < PersonalMaxBytes - PersonalReviewReserveBytes))
                    data.reviews[source] = {suggestion, context};
            } else if (mutation.kind == PersonalOp::DismissReview) {
                auto source = personalWord(mutation.source); auto found = data.reviews.find(source);
                if (found != data.reviews.end()) { data.dismissedReviews.emplace(source, found->second.suggestion); data.reviews.erase(found); }
            } else if (mutation.kind == PersonalOp::RestoreReview) {
                data.dismissedReviews.erase({personalWord(mutation.source), personalWord(mutation.target, true)});
            } else if (mutation.kind == PersonalOp::Learning) data.learning = mutation.learning;
        });
    }
    // Keep a dated copy before a change the user cannot undo from the manager.
    std::wstring backup() const {
        SYSTEMTIME now{}; GetLocalTime(&now);
        wchar_t stamp[32]{};
        swprintf_s(stamp, L".bak-%04u%02u%02u-%02u%02u%02u", now.wYear, now.wMonth, now.wDay, now.wHour, now.wMinute, now.wSecond);
        // Two commands can run within the same second; a backup is never overwritten.
        for (int attempt = 0; attempt < 100; ++attempt) {
            auto target = path + stamp + (attempt ? L"-" + std::to_wstring(attempt) : L"");
            if (CopyFileW(path.c_str(), target.c_str(), TRUE)) return target;
            if (GetLastError() != ERROR_FILE_EXISTS) break;
        }
        throw std::runtime_error("Cannot back up personal dictionary");
    }
};
struct PersonalResult { PersonalData data; std::string error; PersonalOp kind = PersonalOp::Reload; std::wstring source; };
class PersonalWorker {
    std::mutex mutex;
    std::condition_variable changed;
    std::deque<PersonalMutation> commands;
    std::deque<PersonalResult> results;
    std::thread thread;
    bool stopping = false;
public:
    // readOnly: an elevated host only reloads. Its state folder is writable by normal-privilege
    // processes, so writing there as administrator could be redirected by a junction.
    void start(const std::wstring& path, HWND target, UINT message, const PersonalData& initial, bool readOnly = false) {
        thread = std::thread([this, path, target, message, initial, readOnly]() {
            PersonalStore store(path); auto last = initial; std::string lastError;
            for (;;) {
                PersonalMutation command;
                {
                    std::unique_lock<std::mutex> lock(mutex);
                    changed.wait(lock, [&] { return stopping || !commands.empty(); });
                    if (commands.empty() && stopping) break;
                    command = std::move(commands.front()); commands.pop_front();
                }
                if (readOnly && command.kind == PersonalOp::Ensure) continue;
                PersonalResult result; result.kind = command.kind; result.source = command.source;
                try {
                    if (readOnly && command.kind != PersonalOp::Reload)
                        throw std::runtime_error("Administrator host is read-only; choice not saved. Run Viet Keyboard by TD without admin rights to save.");
                    result.data = command.kind == PersonalOp::Reload ? store.load() : store.update(command);
                    if (command.kind == PersonalOp::Reload && result.data == last && lastError.empty()) continue;
                    last = result.data; lastError.clear();
                } catch (const std::exception& error) {
                    result.error = error.what();
                    if (command.kind == PersonalOp::Reload && result.error == lastError) continue;
                    lastError = result.error;
                }
                { std::lock_guard<std::mutex> lock(mutex); results.push_back(std::move(result)); }
                PostMessageW(target, message, 0, 0);
            }
        });
    }
    bool submit(PersonalMutation mutation) {
        std::lock_guard<std::mutex> lock(mutex);
        if (stopping || commands.size() >= 64) return false;
        if (mutation.kind == PersonalOp::Reload)
            for (const auto& item : commands) if (item.kind == PersonalOp::Reload) return true;
        commands.push_back(std::move(mutation)); changed.notify_one(); return true;
    }
    std::vector<PersonalResult> takeResults() {
        std::lock_guard<std::mutex> lock(mutex);
        std::vector<PersonalResult> output;
        while (!results.empty()) { output.push_back(std::move(results.front())); results.pop_front(); }
        return output;
    }
    void stop() {
        { std::lock_guard<std::mutex> lock(mutex); stopping = true; changed.notify_all(); }
        if (thread.joinable()) thread.join();
    }
    ~PersonalWorker() { stop(); }
};
}
