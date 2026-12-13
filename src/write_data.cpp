#include "../include/Pipeline.h"
#include <sstream>
#include <string>

int main(int argc, char* argv[]) {
    if (argc < 5) {
        std::cerr << "Uso: " << argv[0]<< " [n_runs] [aggregated] <pasta_libclc> <tipo> <arquivo.cl> ou <pasta dos resultados> [problem_size]\n";
        return 1;
    }
    std::cout<<"Início\n";
    
    int n_runs = std::stoull(argv[1]);
    std::string aggregated = argv[2];
    std::string write_res = argv[3];
    fs::path libclc = argv[4];
    std::string cmd_type = argv[5];
    fs::path kernels_dir = argv[6];
    fs::path output_dir = argv[7];
    uint64_t problemSize = 1024;

    bool aggregate = false, writeR = true;
    std::istringstream(aggregated)>>aggregate;
    std::istringstream(write_res)>>writeR;
    
    if(output_dir.empty())
        output_dir = fs::absolute(".");

    try {
        if (argc >= 9) problemSize = std::stoull(argv[8]);
    } catch (const std::exception&) {
        std::cerr << "problem_size/n_runs invalidos\n"; return 1;
    }

    Pipeline pipe(libclc, n_runs);
    if(cmd_type == "-f"){
        pipe.execute_WRITE_pipeline(kernels_dir, output_dir, 1024, writeR, aggregate);
    }
    else if (cmd_type == "-d") {
        const fs::path root = fs::absolute(kernels_dir);
        std::error_code ec;
    
        fs::recursive_directory_iterator it(
            root, fs::directory_options::skip_permission_denied, ec);
        if (ec) {
            std::cerr << "Não foi possível abrir " << root << ": " << ec.message() << "\n";
            return 1;
        }
    
        fs::remove(output_dir / "features.csv");  
        const fs::recursive_directory_iterator end;
        int ok = 0, fail = 0;
        const bool quiet = true;
        for (; it != end; it.increment(ec)) {
            if (ec) { std::cerr << "Aviso: " << ec.message() << "\n"; ec.clear(); continue; }
            if (!it->is_regular_file()) continue;         
            if (it->path().extension() != ".cl") continue;    
            
            const std::string clFile = it->path();
            std::cout << "Extracting kernel: " << clFile << "\n";

            if (pipe.execute_WRITE_pipeline(clFile, output_dir, 1024, true, false) == 0) ++ok;
            else ++fail;
        }
    
        std::cout << "Concluído: " << ok << " extraídos, " << fail << " falharam\n";
        return fail ? 1 : 0;
    }
    return 0;
}