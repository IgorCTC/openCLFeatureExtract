#include <filesystem>
#include <vector>
#include <spawn.h>
#include <sys/wait.h>
#include <iostream>
#include <cstring>

#include "../include/Compiler.h"

using namespace std;
namespace fs = std::filesystem;

std::vector<std::string> Compiler::makeClangArgs(const fs::path& clFile) {
    if(!validate()) {
        std::cerr<<"Caminho para libclc inválido";
        return {};
    }
    std::vector<std::string> args{ clang_bin };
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
        clFile.string(),
        "-o", "-",
        "-emit-llvm", "-c", "-O3",
    };
    args.insert(args.end(), rest.begin(), rest.end());
    return args;
}

std::vector<char*> Compiler::toArgv(std::vector<std::string>& args) {
    std::vector<char*> argv;
    argv.reserve(args.size() + 1);
    for (auto& s : args) argv.push_back(s.data());
    argv.push_back(nullptr);
    return argv;
}

extern char** environ;

std::string Compiler::compileToBitcode(const std::string& clFile) {
    fs::path clPath = fs::absolute(clFile);
    if (!fs::exists(clPath)) { std::cerr << "Arquivo não encontrado: " << clPath << "\n"; return ""; }

    auto args = makeClangArgs(clPath);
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
