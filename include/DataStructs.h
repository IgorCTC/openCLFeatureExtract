#ifndef DATASTRUCTS_H
#define DATASTRUCTS_H
#include "FeatureStats.h"
#include <array>
#include <chrono>
#include <ratio>

struct FeatureField { const char* name; uint64_t FeatureStats::* member; };
using ms = std::chrono::duration<double, std::milli>;
using ns = std::chrono::duration<double, std::nano>;
using mcs = std::chrono::duration<double, std::micro>;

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

struct FeatureAggregate {
    std::array<long double, kNumFeatures> mean{};
    std::array<uint64_t, kNumFeatures>    min{};
    std::array<uint64_t, kNumFeatures>    max{};
    bool        deterministic = true;
    std::size_t runs = 0;
};

struct TimeAggregate {
    double ext_mean = 0.0, ext_best = 0.0, ext_worst = 0.0;
    double comp_mean = 0.0, comp_best = 0.0, comp_worst = 0.0;
    
    std::size_t runs = 0;
};

struct RunSample { 
    FeatureStats feats; 
    mcs comp; 
    mcs ext; 
};

#endif