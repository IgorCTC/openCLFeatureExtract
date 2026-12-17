#include "../include/Pipeline.h"
#include "../include/problemSize.h"
#include <sstream>
#include <string>
#include <vector>

namespace ps = oclfe::partition;

// Interpreta "1/0", "true/false", "on/off".
static bool parseFlag(const std::string& s, bool fallback) {
    if (s == "1" || s == "true"  || s == "True"  || s == "on")  return true;
    if (s == "0" || s == "false" || s == "False" || s == "off") return false;
    return fallback;
}

int main(int argc, char* argv[]) {
    if (argc < 9) {
        std::cerr << "Uso: " << argv[0]
                  << " <n_runs> <aggregated:0|1> <write_result:0|1> <seq_compilation:0|1>"
                     " <pasta_libclc> <-f|-d> <arquivo.cl|pasta_kernels>"
                     " <pasta_resultados> [problem_size]\n";
        return 1;
    }

    // ---- Parsing de argumentos ---------------------------------------------
    int  n_runs = 10;
    bool aggregate = false, writeR = true, seqC = false;
    try {
        n_runs = std::stoi(argv[1]);
    } catch (const std::exception&) {
        std::cerr << "n_runs invalido\n"; return 1;
    }
    if (n_runs < 1) { std::cerr << "n_runs deve ser >= 1\n"; return 1; }

    aggregate = parseFlag(argv[2], false);
    writeR    = parseFlag(argv[3], true);
    seqC      = parseFlag(argv[4], false);   // novo: compilação sequencial do bitcode

    const fs::path libclc      = argv[5];
    const std::string cmd_type = argv[6];
    const fs::path kernels_arg = argv[7];
    fs::path output_dir        = argv[8];
    if (output_dir.empty()) output_dir = fs::absolute(".");

    uint64_t problemSize = 1024;
    if (argc >= 10) {
        try { problemSize = std::stoull(argv[9]); }
        catch (...) { std::cerr << "problem_size invalido\n"; return 1; }
    }

    // ---- Sweep içado: calculado UMA VEZ, reutilizado por kernel ------------
    const auto dom    = ps::mesh_domain(50, 50, 3200, 8, sizeof(float));
    const auto counts = ps::device_counts_uniform(4, 2);
    const auto sizes  = ps::sweep_problem_sizes(dom, counts, 40);
    std::cout << "Grid de tamanhos: " << sizes.size() << " pontos"
              << " | compilacao do bitcode: "
              << (seqC ? "sequencial (toda execucao)" : "unica por kernel") << "\n";

    Pipeline pipe(libclc, n_runs);

    // ---- Modo -f: arquivo único --------------------------------------------
    if (cmd_type == "-f") {
        if (aggregate) {
            return pipe.execute_WRITE_pipeline(kernels_arg, output_dir, problemSize,
                                               writeR, true, seqC);
        }
        DataWriter::ResetKernelDataset(kernels_arg, output_dir);   // uma vez
        int rc = 0;
        for (const auto& s : sizes) {
            if (pipe.execute_WRITE_pipeline(kernels_arg, output_dir, s.problem_size,
                                            writeR, false, seqC) != 0) { rc = 1; break; }
        }
        return rc;
    }

    // ---- Modo -d: diretório de kernels --------------------------------------
    if (cmd_type == "-d") {
        const fs::path root = fs::absolute(kernels_arg);
        std::error_code ec;
        fs::recursive_directory_iterator it(
            root, fs::directory_options::skip_permission_denied, ec);
        if (ec) {
            std::cerr << "Não foi possível abrir " << root << ": " << ec.message() << "\n";
            return 1;
        }

        fs::remove(output_dir / "features.csv");   // CSV agregado

        const fs::recursive_directory_iterator end;
        int ok = 0, fail = 0;

        for (; it != end; it.increment(ec)) {
            if (ec) { std::cerr << "Aviso: " << ec.message() << "\n"; ec.clear(); continue; }
            if (!it->is_regular_file()) continue;
            if (it->path().extension() != ".cl") continue;

            const std::string clFile = it->path().string();
            std::cout << "Extracting kernel: " << clFile << "\n";

            if (aggregate) {
                if (pipe.execute_WRITE_pipeline(clFile, output_dir, problemSize,
                                                writeR, true, seqC) == 0) ++ok;
                else ++fail;
            } else {
                DataWriter::ResetKernelDataset(clFile, output_dir);   // uma vez por kernel
                bool kernel_ok = true;
                for (const auto& s : sizes) {
                    if (pipe.execute_WRITE_pipeline(clFile, output_dir, s.problem_size,
                                                    writeR, false, seqC) != 0) {
                        kernel_ok = false;
                        break;
                    }
                }
                if (kernel_ok) ++ok; else ++fail;
            }
        }
        std::cout << "Concluído: " << ok << " extraídos, " << fail << " falharam\n";
        return fail ? 1 : 0;
    }

    std::cerr << "tipo inválido: " << cmd_type << " (use -f ou -d)\n";
    return 1;
}