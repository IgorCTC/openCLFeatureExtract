#ifndef OCLFE_DATAWRITER_H
#define OCLFE_DATAWRITER_H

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

#include "DataStructs.h"
#include "Aggregates.h"
#include "Aux.h"
#include "FeatureStats.h"

namespace fs = std::filesystem;

namespace DataWriter{
    inline bool featureTableMatchesHeader() {
        std::string expect;
        for (std::size_t i = 0; i < kNumFeatures; ++i) {
            if (i) expect += ',';
            expect += kFeatureFields[i].name;
        }
        return expect == aux::featureHeaderCSV();
    }
    
    inline void reportFeatureVariation(const FeatureAggregate& f)
    {
        for (std::size_t i = 0; i < kNumFeatures; ++i)
            if (f.min[i] != f.max[i])
                std::cerr << "  " << kFeatureFields[i].name
                          << ": mean=" << aux::formatFeatureMean(f.mean[i])
                          << " min=" << f.min[i]
                          << " max=" << f.max[i] << "\n";
    }
    
    inline void AggregateFeaturesCSV(
        const fs::path& csvPath,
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
            out << "kernel," << aux::featureHeaderCSV()
                << ",Runs,Features_Deterministic"
                << ",Ext_Extraction_Time_Mean_ns,Ext_Extraction_Time_Best_ns,Ext_Extraction_Time_Worst_ns"
                << ",Comp_Extraction_Time_Mean_ms,Comp_Extraction_Time_Best_ms,Comp_Extraction_Time_Worst_ms\n";
    
        out << aux::csvField(kernelName);
        for (std::size_t i = 0; i < kNumFeatures; ++i)
            out << ',' << aux::formatFeatureMean(feats.mean[i]);
    
        out << ',' << feats.runs
            << ',' << (feats.deterministic ? 1 : 0)
            << ',' << std::fixed << std::setprecision(3)
            << times.ext_mean_ms << ',' << times.ext_best_ms << ',' << times.ext_worst_ms 
            << ',' << std::fixed << std::setprecision(3)
            << times.comp_mean_ms << ',' << times.comp_best_ms << ',' << times.comp_worst_ms
            << '\n';
    }
    
    inline void AggregateFeaturesCSV(
        const fs::path& csvPath,
        const std::string& kernelName,
        const RunSample& sample,
        uint64_t extractionTimeMs)
    {
        FeatureAggregate f = Aggregate::aggregateFeatures(std::vector<RunSample>{sample});
        TimeAggregate t;
        t.runs = 1;
        t.ext_mean_ms = t.ext_best_ms = t.ext_worst_ms = static_cast<double>(extractionTimeMs);
        AggregateFeaturesCSV(csvPath, kernelName, f, t);
    } 

    inline void WriteFeaturesCSV(
        const fs::path& csvPath, 
        const std::string& kernelName,
        const FeatureStats& stats, 
        uint64_t extractionTimeMs){
    }

    inline void write_aggregate_values(
        fs::path clPath,
        const TimeAggregate& t,
        const FeatureAggregate& f,
        bool write_result = false,
        fs::path output_dir = fs::absolute(".")
    ){        
        std::cout << std::fixed << std::setprecision(3)
                      << "Extraction time (ms): mean=" << t.ext_mean_ms
                      << " best="  << t.ext_best_ms
                      << " worst=" << t.ext_worst_ms << "\n";
        
        if (f.deterministic)
            std::cout << "Features determinísticas em " << f.runs << " execuções (média == valor único)\n";
        else {
            std::cerr << "AVISO: features variaram entre execuções!\n";
            reportFeatureVariation(f);
        }
        if (write_result) {
            const fs::path csvPath = output_dir / "features.csv";
            AggregateFeaturesCSV(csvPath, clPath.filename().string(), f, t);
            std::cout << "Features salvas em: " << csvPath << "\n";
        } else {
            for (std::size_t i = 0; i < kNumFeatures; ++i)
                std::cout << kFeatureFields[i].name << " = "
                          << aux::formatFeatureMean(f.mean[i]) << "\n";
        }
    }
};



#endif