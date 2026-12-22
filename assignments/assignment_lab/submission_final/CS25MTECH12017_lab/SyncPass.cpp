#include "llvm/ADT/StringRef.h"
#include "llvm/Analysis/LoopInfo.h"
#include "llvm/Analysis/PostDominators.h"
#include "llvm/IR/BasicBlock.h"
#include "llvm/IR/Constants.h"
#include "llvm/IR/DebugInfoMetadata.h"
#include "llvm/IR/Function.h"
#include "llvm/IR/Instruction.h"
#include "llvm/IR/Instructions.h"
#include "llvm/IR/Metadata.h"
#include "llvm/IR/Module.h"
#include "llvm/Pass.h"
#include "llvm/Support/Casting.h"
#include "llvm/Support/raw_ostream.h"

using namespace llvm;

namespace {

struct SyncCostProfiler : public ModulePass {
    static char ID;
    SyncCostProfiler() : ModulePass(ID) {}

    void getAnalysisUsage(AnalysisUsage &AU) const override {
       
        AU.addRequired<LoopInfoWrapperPass>();
        AU.addRequired<PostDominatorTreeWrapperPass>();
        
        AU.setPreservesAll();
    }

    std::vector<Function *> collectKernels(Module &M) {

        std::vector<Function*> kernels;
        
        NamedMDNode *MD = M.getNamedMetadata("nvvm.annotations");

        if(!MD) return kernels;

        for(int i=0, e= MD->getNumOperands(); i != e; i++){
            MDNode *node = MD->getOperand(i);

            if(node->getNumOperands() < 3) continue;

            ValueAsMetadata *VAM = dyn_cast<ValueAsMetadata>(node->getOperand(0));
            if (!VAM) continue;
            
            Function *F = dyn_cast<Function>(VAM->getValue());
            if (!F) continue;

            MDString *funPropName = dyn_cast<MDString>(node->getOperand(1));
            if(funPropName && funPropName->getString() == "kernel"){

                ConstantAsMetadata *CAM = dyn_cast<ConstantAsMetadata>(node->getOperand(2));
                if (CAM) {
                    if (ConstantInt *CI = dyn_cast<ConstantInt>(CAM->getValue())) {
                        if (CI->getZExtValue() == 1) {
                            kernels.push_back(F);
                        }
                    }
                }
            }
        }

        return kernels;
    }

    bool isInsideLoop(Function &F, BasicBlock &BB, Instruction &I){

        LoopInfo &LInfo = getAnalysis<LoopInfoWrapperPass>(F).getLoopInfo();
        Loop *LoopFor = LInfo.getLoopFor(I.getParent());

        if(LoopFor){
            return true;
        }

        return false;
    }

    bool isInsideCondition(Function &F, BasicBlock &BB, Instruction &I){

        PostDominatorTree &PDT = getAnalysis<PostDominatorTreeWrapperPass>(F).getPostDomTree();

        BasicBlock *currInsBB = I.getParent();

        // errs() << "(&F.getEntryBlock() == currInsBB): " << (&F.getEntryBlock() == currInsBB) << " " << currInsBB->getName(); 
        if(&F.getEntryBlock() == &BB) return false;

        if(!PDT.properlyDominates(currInsBB, &F.getEntryBlock())){
            return true;
        }

        return false;

    }

    std::string getAPIName(StringRef strRef){
        if(strRef.startswith("llvm.nvvm.barrier")) return "__syncthreads()";
        if(strRef.startswith("llvm.nvvm.membar.cta")) return "__threadfence_block()";
        if(strRef.startswith("llvm.nvvm.membar.gl")) return "__threadfence()";
        if(strRef.startswith("llvm.nvvm.membar.sys")) return "__threadfence_system()";

        return "unkown CUDA API";
    }

    bool runOnModule(Module &M) override {

        std::vector<Function*> kernels = collectKernels(M);

        if(kernels.size() < 1) return false;
       
        for(auto *F: kernels){
            errs() << "\n" << F->getName();
            bool anyMemFenceAPI = false;
            for(auto &BB: *F){
                for(auto &I: BB){

                    if(auto *CallI = dyn_cast<CallInst>(&I)){

                        auto *callee = CallI->getCalledFunction();
                        if(callee && 
                            (callee->getName().startswith("llvm.nvvm.barrier")
                                || callee->getName().startswith("llvm.nvvm.membar.cta")
                                || callee->getName().startswith("llvm.nvvm.membar.gl")
                                || callee->getName().startswith("llvm.nvvm.membar.sys"))){

                                    bool insideLoop = isInsideLoop(*F, BB, I);
                                    bool insideConditional = isInsideCondition(*F, BB, I);

                                    unsigned line=0;
                                    if(DILocation *loc = I.getDebugLoc()){
                                        line = loc->getLine();
                                    }
                                    errs() << "\n   " << getAPIName(callee->getName()) << " at Line: ";if(line != 0) errs() << line; else errs() << "unkown";
                                    errs() << "\n      In Loop: "; if(insideLoop) errs() << "YES"; else errs() << "NO";
                                    errs() << "\n      In Conditional: "; if(insideConditional) errs() << "YES"; else errs() << "NO";
                                    // errs() << "Callee name: " << callee->getName();
                                    anyMemFenceAPI = true;

                        }
                    }
                }
            }
            if(!anyMemFenceAPI){
                errs() << "\n   ( no sync / fence instructions )";
            }
        }
        return false;
    }
};

} // namespace

char SyncCostProfiler::ID = 0;
static RegisterPass<SyncCostProfiler> X(
    "sync-analyzer",
    "CUDA Synchronisation Analyzer",
    false, true
);