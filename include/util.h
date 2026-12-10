#ifndef OCLFE_UTIL_H
#define OCLFE_UTIL_H

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <iterator>
#include <sstream>
#include <string>
#include <vector>

#include "FeatureStats.h"

namespace fs = std::filesystem;

inline std::string chomp(std::string s) {
    while (!s.empty() && (s.back() == '\n' || s.back() == '\r')) s.pop_back();
    return s;
}

inline std::string csvField(const std::string& s) {
    if (s.find_first_of(",\"\n") == std::string::npos) return s;
    std::string out = "\"";
    for (char c : s) { if (c == '"') out += '"'; out += c; }
    out += '"';
    return out;
}

struct FeatureField { const char* name; uint64_t FeatureStats::* member; };

inline constexpr FeatureField kFeatureFields[] = {
    {"Problem_Data_Size",       &FeatureStats::problemDataSize},
    {"Return_Instructions",     &FeatureStats::numReturnInsts},
    {"Branch_Instructions",     &FeatureStats::numBranchInsts},
    {"Memory_Allocations",      &FeatureStats::numMemAllocations},
    {"Memory_Loads",            &FeatureStats::numMemLoads},
    {"Memory_Stores",           &FeatureStats::numMemStores},
    {"Float_Multiplications",   &FeatureStats::numFloatMults},
    {"Integer_Multiplications", &FeatureStats::numIntMults},
    {"Float_Divisions",         &FeatureStats::numFloatDivs},
    {"Integer_Divisions",       &FeatureStats::numIntDivs},
    {"Condition_Checks",        &FeatureStats::numConditionChecks},
    {"Float_Additions",         &FeatureStats::numFloatAdds},
    {"Integer_Additions",       &FeatureStats::numIntAdds},
    {"Float_Subtractions",      &FeatureStats::numFloatSubs},
    {"Integer_Subtractions",    &FeatureStats::numIntSubs},
    {"Function_Calls",          &FeatureStats::numFunctionCalls},
    {"Functions",               &FeatureStats::numFunctions},
    {"Blocks_of_Instructions",  &FeatureStats::numBasicBlocks},
    {"Instructions",            &FeatureStats::numInstructions},
    {"Float_Operations",        &FeatureStats::numFloatOps},
    {"Integer_Operations",      &FeatureStats::numIntOps},
    {"Loop_Operation",          &FeatureStats::numLoopOps},
    {"Loops",                   &FeatureStats::numLoops},
};
inline constexpr std::size_t kNumFeatures = std::size(kFeatureFields);
static_assert(kNumFeatures == 23, "HBalancer usa exatamente 23 features");

inline std::string featureHeaderCSV() {
    FeatureStats probe;
    std::ostringstream os;
    probe.printHeader(os);
    return chomp(os.str());
}

inline bool featureTableMatchesHeader() {
    std::string expect;
    for (std::size_t i = 0; i < kNumFeatures; ++i) {
        if (i) expect += ',';
        expect += kFeatureFields[i].name;
    }
    return expect == featureHeaderCSV();
}

using Ms = std::chrono::duration<double, std::milli>;

struct FeatureAggregate {
    std::array<long double, kNumFeatures> mean{};
    std::array<uint64_t, kNumFeatures>    min{};
    std::array<uint64_t, kNumFeatures>    max{};
    bool        deterministic = true;
    std::size_t runs = 0;
};

struct TimeAggregate {
    double mean_ms = 0.0, best_ms = 0.0, worst_ms = 0.0;
    std::size_t runs = 0;
};

inline FeatureAggregate aggregateFeatures(const std::vector<FeatureStats>& runs)
{
    FeatureAggregate agg;
    agg.runs = runs.size();
    if (runs.empty()) { agg.deterministic = false; return agg; }

    for (std::size_t f = 0; f < kNumFeatures; ++f) {
        auto member = kFeatureFields[f].member;
        uint64_t lo = runs.front().*member, hi = lo;
        long double sum = 0;
        for (const auto& s : runs) {
            const uint64_t v = s.*member;
            lo = std::min(lo, v);
            hi = std::max(hi, v);
            sum += static_cast<long double>(v);
        }
        agg.mean[f] = sum / static_cast<long double>(runs.size());
        agg.min[f]  = lo;
        agg.max[f]  = hi;
        if (lo != hi) agg.deterministic = false;
    }
    return agg;
}

inline TimeAggregate summarizeTimes(const std::vector<Ms>& times)
{
    TimeAggregate t;
    t.runs = times.size();
    if (times.empty()) return t;

    Ms sum = Ms::zero();
    for (Ms v : times) sum += v;
    const auto [mn, mx] = std::minmax_element(times.begin(), times.end());

    t.mean_ms  = (sum / static_cast<double>(times.size())).count();
    t.best_ms  = mn->count();
    t.worst_ms = mx->count();
    return t;
}

inline std::string formatFeatureMean(long double v)
{
    std::ostringstream os;
    if (std::floor(v) == v) os << static_cast<unsigned long long>(v);
    else                    os << std::fixed << std::setprecision(3) << v;
    return os.str();
}

inline void reportFeatureVariation(const FeatureAggregate& f)
{
    for (std::size_t i = 0; i < kNumFeatures; ++i)
        if (f.min[i] != f.max[i])
            std::cerr << "  " << kFeatureFields[i].name
                      << ": mean=" << formatFeatureMean(f.mean[i])
                      << " min=" << f.min[i]
                      << " max=" << f.max[i] << "\n";
}

inline void appendFeaturesCSV(const fs::path& csvPath,
                              const std::string& kernelName,
                              const FeatureAggregate& feats,
                              const TimeAggregate& times)
{
    if (csvPath.has_parent_path())
        fs::create_directories(csvPath.parent_path());

    static const bool tableOk = featureTableMatchesHeader();
    if (!tableOk)
        std::cerr << "ERRO: kFeatureFields divergente de FeatureStats::printHeader()\n";

    const bool needHeader = !fs::exists(csvPath) || fs::file_size(csvPath) == 0;

    std::ofstream out(csvPath, std::ios::app);
    if (!out.is_open()) {
        std::cerr << "Erro ao abrir o arquivo de saida: " << csvPath << "\n";
        return;
    }

    if (needHeader)
        out << "kernel," << featureHeaderCSV()
            << ",Runs,Features_Deterministic"
            << ",Extraction_Time_Mean_ms,Extraction_Time_Best_ms,Extraction_Time_Worst_ms\n";

    out << csvField(kernelName);
    for (std::size_t i = 0; i < kNumFeatures; ++i)
        out << ',' << formatFeatureMean(feats.mean[i]);

    out << ',' << feats.runs
        << ',' << (feats.deterministic ? 1 : 0)
        << ',' << std::fixed << std::setprecision(3)
        << times.mean_ms << ',' << times.best_ms << ',' << times.worst_ms
        << '\n';
}

inline void appendFeaturesCSV(const fs::path& csvPath,
                              const std::string& kernelName,
                              const FeatureStats& stats,
                              long long extractionTimeMs)
{
    FeatureAggregate f = aggregateFeatures(std::vector<FeatureStats>{stats});
    TimeAggregate t;
    t.runs = 1;
    t.mean_ms = t.best_ms = t.worst_ms = static_cast<double>(extractionTimeMs);
    appendFeaturesCSV(csvPath, kernelName, f, t);
}

#endif