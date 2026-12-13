#include "../include/Pipeline.h"
#include <string>

int main(int argc, char* argv[]) {
    if (argc < 5) {
        std::cerr << "Uso: " << argv[0]<< " <pasta_libclc> <tipo> <arquivo.cl> <pasta dos resultados> [n_runs] [problem_size]\n";
        return 1;
    }
    std::cout<<"Início\n";
    fs::path libclc = argv[1];
    std::string cmd_type = argv[2];
    fs::path output_dir = argv[4];
    uint64_t problemSize = 1024;
    int n_runs = 1;

    if(output_dir.empty())
        output_dir = fs::absolute(".");

    try {
        if (argc >= 6) n_runs      = std::stoi(argv[5]);
        if (argc >= 7) problemSize = std::stoull(argv[6]);
    } catch (const std::exception&) {
        std::cerr << "problem_size/n_runs invalidos\n"; return 1;
    }

    Pipeline pipe(libclc, n_runs);
    if(cmd_type == "-f"){
        pipe.execute_WRITE_pipeline(argv[3], output_dir, 1024, true, false);
    }
    else if (cmd_type == "-d") {
        const fs::path root = fs::absolute(argv[3]);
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