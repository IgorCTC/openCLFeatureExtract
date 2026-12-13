#ifndef AUX_H
#define AUX_H

#include <string>
#include <cmath>
#include "DataStructs.h"
#include "FeatureStats.h"
#include <chrono>
#include <vector>

namespace aux{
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
    
    inline std::string featureHeaderCSV() {
        FeatureStats probe;
        std::ostringstream os;
        probe.printHeader(os);
        return chomp(os.str());
    }
    inline std::string formatFeatureMean(long double v)
    {
        std::ostringstream os;
        if (std::floor(v) == v) os << static_cast<unsigned long long>(v);
        else                    os << std::fixed << std::setprecision(3) << v;
        return os.str();
    }
    
    inline std::vector<FeatureStats>  featToVec(std::vector<RunSample> sp){
        std::vector<FeatureStats> ret; ret.reserve((int)sp.size());
        for(const auto& i : sp) ret.push_back(i.feats); 
        return ret;
    }
    inline std::vector<ms> msToVec(std::vector<RunSample> sp){
        std::vector<ms> ret; ret.reserve((int)sp.size());
        for(const auto& i : sp) ret.push_back(i.comp); 
        return ret;
    }
    inline std::vector<ns> nsToVec(std::vector<RunSample> sp){
        std::vector<ns> ret; ret.reserve((int)sp.size());
        for(const auto& i : sp) ret.push_back(i.ext);
        return ret;
    }
};

#endif