#ifndef COMPILER_H
#define COMPILER_H

#include <filesystem>
#include <string>
#include <vector>
namespace fs = std::filesystem;

#ifndef OCLFE_SUPPRESS_KERNEL_WARNINGS
#define OCLFE_SUPPRESS_KERNEL_WARNINGS 0
#endif

class Compiler{
    public:    
        Compiler(){
            clang_bin = resolveClangBin();
            suppressWarnings = defaultSuppressWarnings();
        };
        Compiler(fs::path libclc): libclc(fs::absolute(libclc)){
            inc= libclc / "generic" / "include";
            clang_bin = resolveClangBin();
            suppressWarnings = defaultSuppressWarnings();
        };
        void set_path(const fs::path& path){libclc = fs::absolute(path); inc= libclc / "generic" / "include";}
        bool validate(){return (fs::exists(libclc) && fs::exists(inc));}
        
        std::string compileToBitcode(const std::string& clFile);
        inline bool defaultSuppressWarnings() {
            if (const char* e = std::getenv("OCLFE_SUPPRESS_WARNINGS")) {
                const std::string v(e);
                suppressWarnings = !(v == "0" || v == "off" || v == "false"); 
                return suppressWarnings;
            }
            return OCLFE_SUPPRESS_KERNEL_WARNINGS != 0;
        }
        inline std::string resolveClangBin(){
            if (const char* env = std::getenv("OCLFE_CLANG")) 
            {
                clang_bin = env;
                return env;                
            }
            if (const char* env = std::getenv("CC"))
                {
                    clang_bin = env;
                    return env;
                }
            clang_bin = "clang";
            return "clang";
        };
    private:
        fs::path libclc;
        fs::path inc;
        std::string clang_bin;
        bool suppressWarnings;
        
        std::vector<std::string> makeClangArgs();
        std::vector<std::string> makeClangArgs(const fs::path& clFile);
        std::vector<char*> toArgv(std::vector<std::string>& args);
};
#endif