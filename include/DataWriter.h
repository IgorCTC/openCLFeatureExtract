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
        const FeatureAggregate& feats,
        const TimeAggregate& times,
        bool seqC = true)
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
    
        // Cabeçalho: as três colunas de compilação só quando seqC == true.
        if (needHeader) {
            out << "kernel," << aux::featureHeaderCSV()
                << ",Runs,Features_Deterministic"
                << ",Ext_Extraction_Time_Mean_us,Ext_Extraction_Time_Best_us,Ext_Extraction_Time_Worst_us";
            if (seqC)
                out << ",Comp_Extraction_Time_Mean_us,Comp_Extraction_Time_Best_us,Comp_Extraction_Time_Worst_us";
            out << "\n";
        }
    
        out << aux::csvField(kernelName);
        for (std::size_t i = 0; i < kNumFeatures; ++i)
            out << ',' << aux::formatFeatureMean(feats.mean[i]);
    
        out << ',' << feats.runs
            << ',' << (feats.deterministic ? 1 : 0)
            << ',' << std::fixed << std::setprecision(3)
            << times.ext_mean << ',' << times.ext_best << ',' << times.ext_worst;
        if (seqC)
            out << ',' << times.comp_mean << ',' << times.comp_best << ',' << times.comp_worst;
        out << '\n';
    }

    inline constexpr const char* kDatasetDirName = "ExtractionDataset";
    
    // Fonte única do caminho: usado pelo reset e pela escrita, para não divergirem.
    inline fs::path kernelDatasetPath(const fs::path& clFile,
                                      const fs::path& base_dir = fs::absolute("res/data"))
    {
        return base_dir / kDatasetDirName / (clFile.stem().string() + ".csv");
    }
    
    // Descarta o CSV do kernel. Chamado UMA VEZ, antes da varredura de tamanhos.
    inline void ResetKernelDataset(const fs::path& clFile,
                                   const fs::path& base_dir = fs::absolute("res/data"))
    {
        const fs::path p = kernelDatasetPath(clFile, base_dir);
        std::error_code ec;
        fs::remove(p, ec);
        if (ec)
            std::cerr << "Aviso: nao foi possivel remover " << p << ": " << ec.message() << "\n";
    }
    
    inline bool WriteFeaturesCSV(const fs::path& clFile,
                                 const std::vector<RunSample>& samples,
                                 const fs::path& base_dir = fs::absolute("res/data"),
                                 bool seqC = true)
    {
        if (samples.empty()) {
            std::cerr << "WriteFeaturesCSV: nenhuma execucao para " << clFile << "\n";
            return false;
        }
    
        const fs::path csvPath = kernelDatasetPath(clFile, base_dir);
        if (csvPath.has_parent_path()) {
            std::error_code ec;
            fs::create_directories(csvPath.parent_path(), ec);
            if (ec) {
                std::cerr << "Erro ao criar " << csvPath.parent_path()
                          << ": " << ec.message() << "\n";
                return false;
            }
        }
    
        const bool needHeader = !fs::exists(csvPath) || fs::file_size(csvPath) == 0;
    
        std::ofstream out(csvPath, std::ios::app);
        if (!out.is_open()) {
            std::cerr << "Erro ao abrir o arquivo de saida: " << csvPath << "\n";
            return false;
        }
    
        // Cabeçalho: coluna de compilação só quando a compilação é sequencial.
        if (needHeader) {
            out << "Run," << aux::featureHeaderCSV() << ",Ext_Time_μs";
            if (seqC)
                out << ",Comp_Time_ms";
            out << "\n";
        }
    
        out << std::fixed << std::setprecision(3);
        for (std::size_t i = 0; i < samples.size(); ++i) {
            const RunSample& s = samples[i];
            std::ostringstream v;
            s.feats.toCSV(v);                 // 23 valores, o 1º é Problem_Data_Size
    
            out << (i + 1) << ','
                << aux::chomp(v.str()) << ','
                << s.ext.count();
            if (seqC)
                out << ',' << s.comp.count();
            out << '\n';
        }
        return true;
    }
    inline void write_aggregate_values(
        fs::path clPath,
        const TimeAggregate& t,
        const FeatureAggregate& f,
        bool write_result = false,
        fs::path output_dir = fs::absolute("."),
        bool seqC = true)
    {
        std::cout << std::fixed << std::setprecision(3)
                  << "Extraction time (ms): mean=" << t.ext_mean
                  << " best="  << t.ext_best
                  << " worst=" << t.ext_worst << "\n";
    
        if (f.deterministic)
            std::cout << "Features determinísticas em " << f.runs
                      << " execuções (média == valor único)\n";
        else {
            std::cerr << "AVISO: features variaram entre execuções!\n";
            reportFeatureVariation(f);
        }
    
        if (write_result) {
            const fs::path csvPath = output_dir / "features.csv";
            AggregateFeaturesCSV(csvPath, clPath.filename().string(), f, t, seqC);
            std::cout << "Features salvas em: " << csvPath << "\n";
        } else {
            for (std::size_t i = 0; i < kNumFeatures; ++i)
                std::cout << kFeatureFields[i].name << " = "
                          << aux::formatFeatureMean(f.mean[i]) << "\n";
        }
    }
};



#endif