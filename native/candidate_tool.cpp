// SPDX-License-Identifier: GPL-2.0-or-later
// Differential test and benchmark for native/candidate_index.hpp.
//   viet_keyboard_candidates.exe --verify QUERIES [ENTRIES.tsv]
//   viet_keyboard_candidates.exe --bench  QUERIES [ENTRIES.tsv]
// Without ENTRIES the built-in vgdata::novelCandidates table is used.
// The linear functions below are the pre-index host code, kept as the oracle.
#include "candidate_index.hpp"
#include <psapi.h>
#include <chrono>
#include <cstdio>
#include <fstream>
#include <sstream>

using namespace viet_keyboard;

namespace {
std::wstring fromUtf8(const std::string& text) {
    if (text.empty()) return {};
    int size = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text.data(), int(text.size()), nullptr, 0);
    if (!size) throw std::runtime_error("invalid UTF-8 input");
    std::wstring result(size, L'\0');
    MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text.data(), int(text.size()), result.data(), size);
    return result;
}
std::string toUtf8(const std::wstring& text) {
    if (text.empty()) return {};
    int size = WideCharToMultiByte(CP_UTF8, 0, text.data(), int(text.size()), nullptr, 0, nullptr, nullptr);
    std::string result(size, '\0');
    WideCharToMultiByte(CP_UTF8, 0, text.data(), int(text.size()), result.data(), size, nullptr, nullptr);
    return result;
}
std::vector<std::string> readLines(const char* path) {
    std::ifstream file(path, std::ios::binary);
    if (!file) throw std::runtime_error(std::string("cannot open ") + path);
    std::vector<std::string> lines; std::string line;
    while (std::getline(file, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (!line.empty()) lines.push_back(line);
    }
    return lines;
}
std::vector<CandidateEntry> loadEntries(const char* path) {
    std::vector<CandidateEntry> entries;
    if (!path) {
        for (const auto& c : vgdata::novelCandidates)
            entries.push_back({c.keys, c.target, accentSkeleton(c.target), c.frequency});
        return entries;
    }
    for (const auto& line : readLines(path)) {
        std::istringstream row(line); std::string keys, target, frequency;
        std::getline(row, keys, '\t'); std::getline(row, target, '\t'); std::getline(row, frequency, '\t');
        auto wide = normalize(fromUtf8(target));
        entries.push_back({fromUtf8(keys), wide, accentSkeleton(wide), std::stoi(frequency)});
    }
    return entries;
}

// ---- Oracle: the linear scans from windows_core.hpp before the index. ----
std::wstring linearInfer(const std::vector<CandidateEntry>& entries, const std::wstring& word) {
    if (!asciiWord(word)) {
        auto sourceSkeleton = accentSkeleton(word); std::wstring target; bool ambiguous = false;
        for (const auto& candidate : entries) {
            if (candidate.target == word || telexDistance(word, candidate.target, 1) != 1 ||
                accentSkeleton(candidate.target) != sourceSkeleton) continue;
            if (target.empty()) target = candidate.target;
            else if (target != candidate.target) ambiguous = true;
        }
        return target.empty() || ambiguous ? word : target;
    }
    if (!strongTelexSequence(word)) return word;
    int bestDistance = 3; std::wstring target; bool ambiguous = false;
    for (const auto& candidate : entries) {
        if (candidate.frequency < 80 || candidate.keys.empty() || candidate.keys[0] != word[0] ||
            candidate.keys.size() > word.size() + 2 || word.size() > candidate.keys.size() + 2) continue;
        int distance = telexDistance(word, candidate.keys);
        if (distance > 2 || !strongTelexEvidence(word, candidate.keys, distance)) continue;
        if (distance < bestDistance) {
            bestDistance = distance; target = candidate.target; ambiguous = false;
        } else if (distance == bestDistance && target != candidate.target) ambiguous = true;
    }
    return target.empty() || ambiguous ? word : target;
}
std::vector<std::wstring> linearSuggestions(const std::vector<CandidateEntry>& entries, const std::wstring& word,
                                            const DismissedReviews& dismissed, size_t limit) {
    std::vector<std::tuple<int, int, std::wstring>> ranked;
    if (asciiWord(word)) {
        for (const auto& candidate : entries)
            if (accentSkeleton(candidate.target) == word && !dismissed.count({word, candidate.target}))
                ranked.emplace_back(0, -candidate.frequency, candidate.target);
        if (ranked.empty() && asciiLowerWord(word)) {
            for (const auto& candidate : entries) {
                if (candidate.keys.empty() || candidate.keys[0] != word[0] ||
                    candidate.keys.size() > word.size() + 2 || word.size() > candidate.keys.size() + 2) continue;
                int distance = telexDistance(word, candidate.keys);
                if (reviewTelexEvidence(word, candidate.keys, distance) && !dismissed.count({word, candidate.target}))
                    ranked.emplace_back(distance, -candidate.frequency, candidate.target);
            }
        }
    } else {
        for (const auto& candidate : entries) {
            int distance = telexDistance(word, candidate.target);
            if (distance > 0 && distance <= 2 && !dismissed.count({word, candidate.target}))
                ranked.emplace_back(distance, accentSkeleton(word) == accentSkeleton(candidate.target) ? 0 : 1, candidate.target);
        }
    }
    std::sort(ranked.begin(), ranked.end());
    std::vector<std::wstring> result;
    for (const auto& item : ranked) {
        if (result.size() >= limit) break;
        if (std::find(result.begin(), result.end(), std::get<2>(item)) == result.end()) result.push_back(std::get<2>(item));
    }
    return result;
}

std::string join(const std::vector<std::wstring>& items) {
    std::string out;
    for (const auto& item : items) { if (!out.empty()) out += ','; out += toUtf8(item); }
    return out;
}
size_t workingSet() {
    PROCESS_MEMORY_COUNTERS counters{};
    GetProcessMemoryInfo(GetCurrentProcess(), &counters, sizeof(counters));
    return counters.WorkingSetSize;
}
struct Stats { double p50, p95, p99, max, mean; };
Stats summarize(std::vector<double> samples) {
    std::sort(samples.begin(), samples.end());
    double total = 0; for (double s : samples) total += s;
    auto at = [&](double q) { return samples[std::min(samples.size() - 1, size_t(samples.size() * q))]; };
    return {at(.5), at(.95), at(.99), samples.back(), total / samples.size()};
}
void printStats(const char* name, const Stats& s, bool last = false) {
    std::printf("    \"%s\": {\"p50_us\": %.3f, \"p95_us\": %.3f, \"p99_us\": %.3f, \"max_us\": %.3f, \"mean_us\": %.3f}%s\n",
                name, s.p50, s.p95, s.p99, s.max, s.mean, last ? "" : ",");
}
}

int wmain(int argc, wchar_t** argv) {
    if (argc < 3) { std::puts("Usage: --verify|--bench QUERIES [ENTRIES.tsv]"); return 2; }
    try {
        std::string mode = toUtf8(argv[1]), queriesPath = toUtf8(argv[2]);
        std::string entriesPath = argc > 3 ? toUtf8(argv[3]) : std::string();
        std::vector<std::wstring> queries;
        for (const auto& line : readLines(queriesPath.c_str())) queries.push_back(normalize(fromUtf8(line)));
        size_t before = workingSet();
        auto started = std::chrono::steady_clock::now();
        auto entries = loadEntries(entriesPath.empty() ? nullptr : entriesPath.c_str());
        CandidateIndex index(entries);
        double buildMs = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - started).count();
        size_t indexBytes = workingSet() - before;
        if (mode == "--verify") {
            // Dismiss every seventh query's best suggestion so the filter path is compared too.
            DismissedReviews dismissed;
            for (size_t i = 0; i < queries.size(); i += 7) {
                auto best = linearSuggestions(entries, queries[i], {}, 1);
                if (!best.empty()) dismissed.insert({queries[i], best.front()});
            }
            // Limits 1, 3 and 5: the two-stage search stops early depending on the limit.
            size_t mismatches = 0, inferred = 0, suggested = 0;
            for (const auto& word : queries) {
                auto a = linearInfer(entries, word), b = inferNovelTarget(index, word);
                inferred += a != word;
                bool same = a == b;
                std::string detail;
                for (size_t limit : {size_t(1), size_t(3), size_t(5)}) {
                    auto x = linearSuggestions(entries, word, dismissed, limit), y = rankedSuggestions(index, word, dismissed, limit);
                    if (limit == 3) suggested += !x.empty();
                    if (x != y) { same = false; detail = join(x) + " / " + join(y); }
                }
                if (!same && ++mismatches <= 10)
                    std::printf("MISMATCH %s infer=%s/%s suggest=%s\n", toUtf8(word).c_str(), toUtf8(a).c_str(),
                                toUtf8(b).c_str(), detail.c_str());
            }
            std::printf("{\"entries\": %zu, \"queries\": %zu, \"inferred\": %zu, \"suggested\": %zu, \"dismissed\": %zu, "
                        "\"mismatches\": %zu}\n",
                        entries.size(), queries.size(), inferred, suggested, dismissed.size(), mismatches);
            return mismatches ? 1 : 0;
        }
        if (mode == "--bench" || mode == "--bench-index") {
            const bool linear = mode == "--bench";
            DismissedReviews dismissed;
            auto time = [&](auto&& call) {
                std::vector<double> samples; samples.reserve(queries.size());
                for (const auto& word : queries) {
                    auto t0 = std::chrono::steady_clock::now(); call(word);
                    samples.push_back(std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - t0).count());
                }
                return summarize(samples);
            };
            volatile size_t sink = 0;
            for (int warm = 0; warm < 2; ++warm) for (const auto& w : queries) sink += rankedSuggestions(index, w, dismissed, 3).size();
            auto indexInfer = time([&](const std::wstring& w) { sink += inferNovelTarget(index, w).size(); });
            auto indexSuggest = time([&](const std::wstring& w) { sink += rankedSuggestions(index, w, dismissed, 3).size(); });
            Stats linearInferStats{}, linearSuggest{};
            if (linear) {
                linearInferStats = time([&](const std::wstring& w) { sink += linearInfer(entries, w).size(); });
                linearSuggest = time([&](const std::wstring& w) { sink += linearSuggestions(entries, w, dismissed, 3).size(); });
            }
            std::printf("{\n  \"entries\": %zu, \"queries\": %zu, \"build_ms\": %.2f, \"index_working_set_kib\": %zu, \"index_bytes_kib\": %zu,\n",
                        entries.size(), queries.size(), buildMs, indexBytes / 1024, index.bytes() / 1024);
            std::puts("  \"latency\": {");
            printStats("index_infer", indexInfer); printStats("index_suggest", indexSuggest);
            printStats("linear_infer", linearInferStats); printStats("linear_suggest", linearSuggest, true);
            std::puts("  }\n}");
            return 0;
        }
        std::puts("Unknown mode"); return 2;
    } catch (const std::exception& error) {
        std::printf("ERROR %s\n", error.what()); return 3;
    }
}
