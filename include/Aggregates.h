#ifndef AGGREGATES_H
#define AGGREGATES_H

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
    
        ms sum = ms::zero(), cmx=ms::zero(), cmn=ms::max();
        for (auto v : samples) 
        {
            if(v.comp.count() > cmx.count()) cmx = v.comp;
            if(v.comp.count() < cmn.count()) cmn = v.comp;
            
            sum += v.comp;            
        }

        t.comp_mean_ms  = (sum / static_cast<double>(samples.size())).count();
        t.comp_best_ms  = cmn.count();
        t.comp_worst_ms = cmx.count();
        
        sum = ms::zero(), cmx=ms::zero(), cmn=ms::max();
        for (auto v : samples) 
        {
            if(v.comp.count() > cmx.count()) cmx = v.comp;
            if(v.comp.count() < cmn.count()) cmn = v.comp;
            
            sum += v.comp;            
        }
            
        t.ext_mean_ms  = (sum / static_cast<double>(samples.size())).count();
        t.ext_best_ms  = cmn.count();
        t.ext_worst_ms = cmx.count();
        
        return t;
    }
};

#endif