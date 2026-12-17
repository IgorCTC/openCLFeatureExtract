#ifndef OCLFE_EXECUTOR_H
#define OCLFE_EXECUTOR_H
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
#include "Compiler.h"
#include "ExtractorAPI.h"
#include "FeatureStats.h"
#include "DataStructs.h"
#include "Aggregates.h"
#include "Aux.h"

struct Executor{
    Compiler cp;

    // Cache do bitcode do ÚLTIMO kernel compilado.
    // Como o bitcode não depende do problemSize, ele pode ser reutilizado
    // em todas as execuções (runs e tamanhos) do mesmo kernel.
    fs::path    cachedPath;
    std::string cachedBitcode;

    Executor(){};
    Executor(const Compiler& cp): cp(cp){};
    void set_comp(const Compiler& comp){cp = comp;};

    // seqC = true  -> recompila o bitcode em toda execução (comportamento antigo)
    // seqC = false -> compila o bitcode apenas UMA vez por kernel e reutiliza
    int execute_file(
        std::vector<RunSample>* data,
        const fs::path& clPath, uint64_t problemSize,
        bool seqC = false, bool show = false, int run = -1
    )
    {
        FeatureStats feat_it;
        const std::string clFile = clPath.string();

        std::string bitcode_runtime;
        std::chrono::milliseconds compilation_time{0};

        const bool cacheHit = (!seqC)
                           && (!cachedBitcode.empty())
                           && (cachedPath == clPath);

        if (cacheHit) {
            // Reutiliza o bitcode já compilado: nenhum custo de compilação nesta execução.
            bitcode_runtime = cachedBitcode;
        } else {
            auto start_comp = std::chrono::high_resolution_clock::now();
            bitcode_runtime = cp.compileToBitcode(clFile);
            auto end_comp   = std::chrono::high_resolution_clock::now();
            compilation_time =
                std::chrono::duration_cast<std::chrono::milliseconds>(end_comp - start_comp);

            if (bitcode_runtime.empty()) {
                std::cerr << "Falha na compilação para bitcode\n";
                return 1;
            }
            // Atualiza o cache para as próximas execuções deste kernel.
            cachedPath    = clPath;
            cachedBitcode = bitcode_runtime;
        }

        auto start_run = std::chrono::high_resolution_clock::now();
        if (!oclfe::extractFeaturesFromBitcode(bitcode_runtime, problemSize, feat_it)) {
            std::cerr << "Extração falhou\n";
            return 1;
        }
        auto end_run  = std::chrono::high_resolution_clock::now();
        auto run_time = std::chrono::duration_cast<std::chrono::nanoseconds>(end_run - start_run);

        data->push_back({feat_it, compilation_time, run_time});

        if(show)
        {
            std::cout << " - Extraction time (ns): "  << std::fixed << std::setprecision(3) << run_time.count() << "\n";
            std::cout << " - Compilation time (ms): " << std::fixed << std::setprecision(3) << compilation_time.count() << "\n";
        }
        return 0;
    }
};
#endif