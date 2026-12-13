#ifndef EXTRACTORAPI_H
#define EXTRACTORAPI_H

#include "Extractor.h"
#include <llvm/Bitcode/BitcodeReader.h>
#include <llvm/Support/MemoryBuffer.h>


namespace oclfe {
    inline bool extractFeaturesFromBitcode(
        llvm::StringRef bcData,
        uint64_t problemSize,
        FeatureStats& out)
    {
        if (bcData.empty()) {
            llvm::errs() << "extractFeaturesFromBitcode: buffer vazio\n";
            return false;
        }
    
        auto mb = llvm::MemoryBuffer::getMemBufferCopy(bcData, "<in-memory-bitcode>");
    
        llvm::LLVMContext context;
        auto moduleOrErr = llvm::parseBitcodeFile(mb->getMemBufferRef(), context);
        if (!moduleOrErr) {
            llvm::errs() << "extractFeaturesFromBitcode: "
                         << llvm::toString(moduleOrErr.takeError()) << "\n";
            return false;
        }
        std::unique_ptr<llvm::Module> module = std::move(*moduleOrErr);
    
        FeatureExtractor visitor;
        visitor.stats.reset();
        visitor.stats.problemDataSize = problemSize;
    
        for (llvm::Function& F : *module) {
            if (F.isDeclaration()) continue;
            visitor.visitFunction(F);
            for (llvm::BasicBlock& BB : F) {
                visitor.visitBasicBlock(BB);
                for (llvm::Instruction& I : BB) {
                    visitor.visit(I);
                }
            }
        }
    
        out = std::move(visitor.stats);
        return true;
    }
    inline std::unordered_map<std::string,int> extractFeaturesMapFromBitcode(
        llvm::StringRef bcData,
        uint64_t problemSize)
    {
        FeatureStats s;
        if (!extractFeaturesFromBitcode(bcData, problemSize, s)) return {};
        return s.toMap();
    }
}

#endif