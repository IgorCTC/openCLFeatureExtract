#include "../include/ExtractorAPI.h"
#include "../include/util.h"
#include <chrono>
#include <filesystem>
#include <vector>
#include <algorithm>

#ifndef OCLFE_SUPPRESS_KERNEL_WARNINGS
#define OCLFE_SUPPRESS_KERNEL_WARNINGS 0
#endif

using namespace std;
namespace fs = std::filesystem;

static bool defaultSuppressWarnings() {
    if (const char* e = std::getenv("OCLFE_SUPPRESS_WARNINGS")) {
        const std::string v(e);
        return !(v == "0" || v == "off" || v == "false");
    }
    return OCLFE_SUPPRESS_KERNEL_WARNINGS != 0;
}

std::vector<std::string> makeClangArgs(
    const fs::path& inc,
    const fs::path& clPath,
    const std::string& clangBin,
    bool suppressWarnings
){
    std::vector<std::string> args{ clangBin };
    if (suppressWarnings) {
        args.push_back("-w");
        args.push_back("-fno-diagnostics-color");
    }
    
    const std::vector<std::string> rest{
        "-include", (inc / "clc/clc.h").string(),
        "-I",       inc.string(),
        "-x", "cl",
        "-DBLOCK_SIZE=16",
        "-Dcl_clang_storage_class_specifiers",
        clPath.string(),
        "-o", "-",
        "-emit-llvm", "-c", "-O3",
    };
    args.insert(args.end(), rest.begin(), rest.end());
    return args;
}

std::vector<char*> toArgv(std::vector<std::string>& args) {
    std::vector<char*> argv;
    argv.reserve(args.size() + 1);
    for (auto& s : args) argv.push_back(s.data());
    argv.push_back(nullptr);
    return argv;
}

extern char** environ;
std::string compileToBitcode(
    const fs::path& libclc,
    const std::string& clFile,
    const std::string& clangBin = "clang",
    bool suppressWarnings=defaultSuppressWarnings()
    ){
    fs::path inc    = fs::absolute(libclc) / "generic" / "include";
    fs::path clPath = fs::absolute(clFile);
    if (!fs::exists(clPath)) { std::cerr << "Arquivo não encontrado: " << clPath << "\n"; return ""; }

    auto args = makeClangArgs(inc, clPath, clangBin,suppressWarnings);
    auto argv = toArgv(args);

    int pipefd[2];
    if (::pipe(pipefd) < 0) { std::cerr << "pipe\n"; return ""; }

    posix_spawn_file_actions_t actions;
    posix_spawn_file_actions_init(&actions);
    posix_spawn_file_actions_addclose(&actions, pipefd[0]);
    posix_spawn_file_actions_adddup2(&actions, pipefd[1], STDOUT_FILENO);
    posix_spawn_file_actions_addclose(&actions, pipefd[1]);

    pid_t pid;
    int rc = ::posix_spawnp(
        &pid, argv[0], &actions, nullptr,
        argv.data(), environ
    );

    posix_spawn_file_actions_destroy(&actions);
    ::close(pipefd[1]);

    if (rc != 0) {
        std::cerr << "posix_spawnp: " << std::strerror(rc) << "\n";
        ::close(pipefd[0]);
        return "";
    }

    std::string bitcode;
    char buf[8192];
    ssize_t n;
    while ((n = ::read(pipefd[0], buf, sizeof(buf))) > 0)
        bitcode.append(buf, static_cast<size_t>(n));
    ::close(pipefd[0]);

    int status = 0;
    ::waitpid(pid, &status, 0);
    if (!WIFEXITED(status) || WEXITSTATUS(status) != 0) {
        std::cerr << "clang falhou\n";
        return "";
    }
    return bitcode;
}

std::string resolveClangBin() {
    if (const char* env = std::getenv("OCLFE_CLANG")) return env;
    if (const char* env = std::getenv("CC"))          return env;
    return "clang";
}

int extract_file(fs::path libclc,
                  fs::path clPath,
                  uint64_t problemSize,
                  bool write_result = false,
                  fs::path output_dir = fs::absolute("."),
                  bool suppressWarnings = defaultSuppressWarnings(),
                  int n_runs = 1
)
{   
    if (n_runs < 1) {
        std::cerr << "n_runs deve ser >= 1 (recebido: " << n_runs << ")\n";
        return 1;
    }
    
    std::vector<FeatureStats> stats;
    std::vector<Ms> times;
    stats.reserve(n_runs);
    times.reserve(n_runs);
    std::string clFile = clPath.string();
    const std::string clangBin = resolveClangBin();

    for(int i{0}; i < n_runs; ++i) {
        auto start = chrono::high_resolution_clock::now();
        
        string bitcode_runtime = compileToBitcode(libclc, clFile, clangBin, suppressWarnings);
        if (bitcode_runtime.empty()) {
            std::cerr << "Falha na compilação para bitcode\n";
            return 1;
        }
        
        FeatureStats stat_at;
        if (!oclfe::extractFeaturesFromBitcode(bitcode_runtime, problemSize, stat_at)) {
            std::cerr << "Extração falhou\n";
            return 1;
        }
    
        auto end  = chrono::high_resolution_clock::now();
        auto time = chrono::duration_cast<chrono::milliseconds>(end - start);
        
        times.push_back(time);
        stats.push_back(stat_at);
        std::cout << "Run " << (i + 1) << "/" << n_runs
                         << " - Extraction time (ms): "
                         << std::fixed << std::setprecision(3) << time.count() << "\n";
    }
    
    const TimeAggregate    t = summarizeTimes(times);
    const FeatureAggregate f = aggregateFeatures(stats);
    std::cout << std::fixed << std::setprecision(3)
                  << "Extraction time (ms): mean=" << t.mean_ms
                  << " best="  << t.best_ms
                  << " worst=" << t.worst_ms << "\n";
    
    if (f.deterministic)
        std::cout << "Features determinísticas em " << f.runs << " execuções (média == valor único)\n";
    else {
        std::cerr << "AVISO: features variaram entre execuções!\n";
        reportFeatureVariation(f);
    }
    if (write_result) {
        const fs::path csvPath = output_dir / "features.csv";
        appendFeaturesCSV(csvPath, clPath.filename().string(), f, t);
        std::cout << "Features salvas em: " << csvPath << "\n";
    } else {
        for (std::size_t i = 0; i < kNumFeatures; ++i)
            std::cout << kFeatureFields[i].name << " = "
                      << formatFeatureMean(f.mean[i]) << "\n";
    }
    return 0;
}

int main(int argc, char* argv[]) {
    if (argc < 5) {
        std::cerr << "Uso: " << argv[0]<< " <pasta_libclc> <tipo> <arquivo.cl> <pasta dos resultados> [problem_size]\n";
        return 1;
    }

    fs::path libclc = argv[1];
    std::string cmd_type = argv[2];
    fs::path output_dir = argv[4];

    if(output_dir.empty())
        output_dir = fs::absolute(".");
    
    uint64_t problemSize = (argc >= 6) ? std::stoull(argv[5]) : 1024;

    if(cmd_type == "-f"){
        extract_file(libclc, argv[3], problemSize, true, output_dir, defaultSuppressWarnings(), 25);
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
            if (extract_file(libclc, clFile, problemSize, true, output_dir, quiet, 25) == 0) ++ok;
            else ++fail;
        }
    
        std::cout << "Concluído: " << ok << " extraídos, " << fail << " falharam\n";
        return fail ? 1 : 0;
    }
    return 0;
}
