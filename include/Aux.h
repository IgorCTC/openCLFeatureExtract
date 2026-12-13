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
};

#endif