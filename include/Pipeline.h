#ifndef PIPELINE_H
#define PIPELINE_H
#include <filesystem>
#include <vector>
#include "DataStructs.h"
#include "Execute.h"
#include "Compiler.h"
#include "DataWriter.h"
namespace fs = std::filesystem;

struct Pipeline{
    fs::path libclc;
    Compiler cp;
    Executor ex;
    int n_runs;

    Pipeline(fs::path libclc, int n)
      : libclc(std::move(libclc)), cp(fs::absolute(this->libclc)), ex(cp), n_runs(n) {};

    // seqC = true  -> recompila o bitcode a cada execução
    // seqC = false -> compila o bitcode uma única vez por kernel (padrão, mais rápido)
    int execute_WRITE_pipeline(const fs::path& clFile,
                               fs::path out_dir = fs::absolute("."),
                               uint64_t problemSize = 1024,
                               bool write_result = false,
                               bool write_aggregated = true,
                               bool seqC = false)
    {
        if (n_runs < 1) {
            std::cerr << "n_runs deve ser >= 1 (recebido: " << n_runs << ")\n";
            return 1;
        }

        std::vector<RunSample> sample{};
        sample.reserve(n_runs);

        for(int i{0}; i < n_runs; ++i)
            if(ex.execute_file(&sample, clFile, problemSize, seqC) != 0) return 1;

        if(write_aggregated)
        {
            const TimeAggregate    t = Aggregate::summarizeTimes(sample);
            const FeatureAggregate f = Aggregate::aggregateFeatures(sample);
            DataWriter::write_aggregate_values(clFile, t, f, write_result, out_dir, seqC);
        }
        else if(!DataWriter::WriteFeaturesCSV(clFile, sample, out_dir, seqC))
            std::cerr << "Aviso: dataset por execucao nao gravado para " << clFile << "\n";

        return 0;
    };
};
#endif