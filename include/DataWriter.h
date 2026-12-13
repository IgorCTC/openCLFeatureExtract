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
                << ",Ext_Extraction_Time_Mean_ns,Ext_Extraction_Time_Best_μs,Ext_Extraction_Time_Worst_μs"
                << ",Comp_Extraction_Time_Mean_ms,Comp_Extraction_Time_Best_ms,Comp_Extraction_Time_Worst_ms\n";
    
        out << aux::csvField(kernelName);
        for (std::size_t i = 0; i < kNumFeatures; ++i)
            out << ',' << aux::formatFeatureMean(feats.mean[i]);
    
        out << ',' << feats.runs
            << ',' << (feats.deterministic ? 1 : 0)
            << ',' << std::fixed << std::setprecision(3)
            << times.ext_mean << ',' << times.ext_best << ',' << times.ext_worst 
            << ',' << std::fixed << std::setprecision(3)
            << times.comp_mean << ',' << times.comp_best << ',' << times.comp_worst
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
        t.ext_mean = t.ext_best = t.ext_worst = static_cast<double>(extractionTimeMs);
        AggregateFeaturesCSV(csvPath, kernelName, f, t);
    } 

    
    inline constexpr const char* kDatasetDirName = "ExtractionDataset";
    inline bool WriteFeaturesCSV(const fs::path& clFile,
                                 const std::vector<RunSample>& samples,
                                 const fs::path& base_dir = fs::absolute("res/data"))
    {
        if (samples.empty()) {
            std::cerr << "WriteFeaturesCSV: nenhuma execucao para " << clFile << "\n";
            return false;
        }
    
        const fs::path dir = base_dir / kDatasetDirName;
        std::error_code ec;
        fs::create_directories(dir, ec);
        if (ec) {
            std::cerr << "Erro ao criar " << dir << ": " << ec.message() << "\n";
            return false;
        }
        const fs::path csvPath = dir / (clFile.stem().string() + ".csv");
    
        std::ofstream out(csvPath, std::ios::trunc);
        if (!out.is_open()) {
            std::cerr << "Erro ao abrir o arquivo de saida: " << csvPath << "\n";
            return false;
        }
    
        out << "Run," << aux::featureHeaderCSV()
            << ",Ext_Time_μs,Comp_Time_ms\n";
    
        out << std::fixed << std::setprecision(3);
        for (std::size_t i = 0; i < samples.size(); ++i) {
            const RunSample& s = samples[i];
    
            std::ostringstream v;
            s.feats.toCSV(v);
    
            out << (i + 1) << ','
                << aux::chomp(v.str()) << ','
                << s.ext.count()  << ','
                << s.comp.count() << '\n';
        }
    
        return true;
    }

    inline void write_aggregate_values(
        fs::path clPath,
        const TimeAggregate& t,
        const FeatureAggregate& f,
        bool write_result = false,
        fs::path output_dir = fs::absolute(".")
    ){        
        std::cout << std::fixed << std::setprecision(3)
                      << "Extraction time (ms): mean=" << t.ext_mean
                      << " best="  << t.ext_best
                      << " worst=" << t.ext_worst << "\n";
        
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