#include <string>
#include <filesystem>
#include "FeatureStats.h"

namespace fs = std::filesystem;

static std::string chomp(std::string s) {
    while (!s.empty() && (s.back() == '\n' || s.back() == '\r')) s.pop_back();
    return s;
}

static std::string csvField(const std::string& s) {
    if (s.find_first_of(",\"\n") == std::string::npos) return s;
    std::string out = "\"";
    for (char c : s) { if (c == '"') out += '"'; out += c; }
    out += '"';
    return out;
}

static void appendFeaturesCSV(const fs::path& csvPath,
                              const std::string& kernelName,
                              const FeatureStats& stats,
                              long long extractionTimeMs)
{
    if (csvPath.has_parent_path())
        fs::create_directories(csvPath.parent_path());

    const bool needHeader = !fs::exists(csvPath) || fs::file_size(csvPath) == 0;

    std::ofstream out(csvPath, std::ios::app);
    if (!out.is_open()) {
        std::cerr << "Erro ao abrir o arquivo de saida: " << csvPath << "\n";
        return;
    }

    if (needHeader) {
        std::ostringstream h;
        stats.printHeader(h); 
        out << "kernel," << chomp(h.str()) << ",Extraction_Time_ms\n";
    }

    std::ostringstream v;
    stats.toCSV(v);             
    out << csvField(kernelName) << ","
        << chomp(v.str()) << ","
        << extractionTimeMs << "\n";
}