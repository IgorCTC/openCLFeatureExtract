#include "../include/Pipeline.h"
#include <string>

int main(int argc, char* argv[]) {
    if (argc < 5) {
        std::cerr << "Uso: " << argv[0]<< " <pasta_libclc> <tipo> <arquivo.cl> <pasta dos resultados> [problem_size]\n";
        return 1;
    }
    std::cout<<"Início\n";
    fs::path libclc = argv[1];
    std::string cmd_type = argv[2];
    fs::path output_dir = argv[4];

    
    if(output_dir.empty())
        output_dir = fs::absolute(".");
    
    Pipeline pipe(libclc, 1);
    std::cout<<"Criou pipeline\n";
    
    uint64_t problemSize = (argc >= 6) ? std::stoull(argv[5]) : 1024;

    if(cmd_type == "-f"){
        pipe.execute_WRITE_pipeline(argv[3], output_dir, 1024, true, true);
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

            if (pipe.execute_WRITE_pipeline(clFile, output_dir, 1024, true, true) == 0) ++ok;
            else ++fail;
        }
    
        std::cout << "Concluído: " << ok << " extraídos, " << fail << " falharam\n";
        return fail ? 1 : 0;
    }
    return 0;
}