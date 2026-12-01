#include "../include/ExtractorAPI.h"

using namespace std;
namespace fs = std::filesystem;

std::vector<std::string> makeClangArgs(
    const fs::path& inc,
    const fs::path& clPath,
    const std::string& clangBin
){
    return {
        clangBin,
        "-include", (inc / "clc/clc.h").string(),
        "-I",       inc.string(),
        "-x", "cl",
        "-DBLOCK_SIZE=16",
        "-Dcl_clang_storage_class_specifiers",
        clPath.string(),
        "-o", "-",
        "-emit-llvm", "-c", "-O3",
    };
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
    const std::string& clangBin = "clang"
    ){
    fs::path inc    = fs::absolute(libclc) / "generic" / "include";
    fs::path clPath = fs::absolute(clFile);
    if (!fs::exists(clPath)) { std::cerr << "Arquivo não encontrado: " << clPath << "\n"; return ""; }

    auto args = makeClangArgs(inc, clPath, clangBin);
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

int main(int argc, char* argv[]) {
    if (argc < 3) {
        std::cerr << "Uso: " << argv[0]<< " <pasta_libclc> <arquivo.cl> [problem_size]\n";
        return 1;
    }
    
    fs::path libclc = argv[1];
    std::string clFile = argv[2];
    uint64_t problemSize = (argc >= 4) ? std::stoull(argv[3]) : 1024;

    auto start = chrono::high_resolution_clock::now();
    string bitcode_runtime = compileToBitcode(libclc, clFile, resolveClangBin());
    if (bitcode_runtime.empty()) {
        std::cerr << "Falha na compilação para bitcode\n";
        return 1;
    }
    std::unordered_map<string, int> extracted = oclfe::extractFeaturesMapFromBitcode(bitcode_runtime, problemSize);    
    auto end = chrono::high_resolution_clock::now();
    auto time = chrono::duration_cast<chrono::milliseconds>(end-start);
    
    std::cout<<"Extraction time: "<<time.count()<<"\n";
    
    if (extracted.empty()) {
        std::cerr << "Extração falhou\n";
        return 1;
    }

    for (const auto& [k, v] : extracted)
        std::cout << k << " = " << v << "\n";
    return 0;
}
