#ifndef AGGREGATES_H
#define AGGREGATES_H

#include <ratio>
#include <vector>
#include <algorithm>
#include <string>
#include "DataStructs.h"

namespace Aggregate{
    inline FeatureAggregate aggregateFeatures(const std::vector<RunSample>& runs)
    {
        FeatureAggregate agg;
        agg.runs = runs.size();
        if (runs.empty()) { agg.deterministic = false; return agg; }
    
        for (std::size_t f = 0; f < kNumFeatures; ++f) {
            auto member = kFeatureFields[f].member;
            uint64_t lo = runs.front().feats.*member, hi = lo;
            long double sum = 0;
            for (const auto& s : runs) {
                const uint64_t v = s.feats.*member;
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
    
    inline TimeAggregate summarizeTimes(const std::vector<RunSample>& samples)
    {

        TimeAggregate t;
        t.runs = samples.size();
        if (samples.empty()) return t;
        
        ms csum = ms::zero();        
        for (const auto& s : samples) csum += s.ext;
        const auto [cmn, cmx] = std::minmax_element(samples.begin(), samples.end(),
            [](const RunSample& a, const RunSample& b){ return a.ext < b.ext; });
        
        t.comp_mean  = (csum / static_cast<double>(samples.size())).count();
        t.comp_best  = cmn->comp.count();
        t.comp_worst = cmx->comp.count();
        
        mcs esum = mcs::zero();
        for (const auto& s : samples) esum += s.ext;
        const auto [emn, emx] = std::minmax_element(samples.begin(), samples.end(),
            [](const RunSample& a, const RunSample& b){ return a.ext < b.ext; });
        
        t.ext_mean  = (esum / static_cast<double>(samples.size())).count();
        t.ext_best  = emn->ext.count();
        t.ext_worst = emx->ext.count();
        
        return t;
    }
};

#endif