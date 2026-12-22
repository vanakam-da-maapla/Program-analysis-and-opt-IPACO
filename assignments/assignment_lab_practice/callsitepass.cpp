#include "llvm/Pass.h"
#include "llvm/IR/Module.h"
#include "llvm/IR/Function.h"
#include "llvm/IR/Instructions.h"
#include "llvm/IR/DebugInfoMetadata.h"
#include "llvm/IRReader/IRReader.h"
#include "llvm/Support/SourceMgr.h"
#include "llvm/Support/CommandLine.h"
#include "llvm/Support/raw_ostream.h"
#include "llvm/Support/FileSystem.h"

#include <set>
#include <map>
#include <vector>
#include <string>
#include <cxxabi.h>
#include <cstdlib>

using namespace llvm;
using namespace std;


static cl::opt<string>
DeviceIR("device-ir", cl::desc("Path to device .ll file"), cl::init(""));

namespace {


    unsigned getPointerLevel(Type *Ty) {
        unsigned level = 0;

        // Continue unwrapping as long as the type is a pointer
        while (Ty && Ty->isPointerTy()) {
            level++;
            // Get the type the pointer points to
            Type *ElementTy = Ty->getPointerElementType();
            if (!ElementTy) break;
            Ty = ElementTy;
        }
        return level;
    }

void analyzeUsage(Value* value, bool &isRead, bool &isWrite, set<Value*> &visited, set<Value*> &parent, int ptrLvl){

    if(visited.count(value)) return;

    // errs() << "Analyzing value: " << *value << ": \n";

    visited.insert(value);
    for(User *U: value->users()){
        // errs() << " ->" << *U << ": R=" << isRead << " W=" << isWrite << "\n";
        if(auto *LI = dyn_cast<LoadInst>(U)){
            if(LI->getPointerOperand() == value){
                int lPtrLvl = getPointerLevel(value->getType());
                if(lPtrLvl == ptrLvl) isRead = true;
                analyzeUsage(LI, isRead, isWrite, visited, parent, ptrLvl);
            }
        } else if(auto *SI = dyn_cast<StoreInst>(U)){
            if(SI->getPointerOperand() == value && parent.count(SI->getValueOperand()) == 0){
                int lPtrLvl = getPointerLevel(SI->getPointerOperand()->getType());
                if(lPtrLvl == ptrLvl) isWrite = true;
            } else if(SI->getValueOperand() == value){
                parent.insert(value);
                analyzeUsage(SI->getPointerOperand(), isRead, isWrite, visited, parent, ptrLvl);
            }   
        } else if (isa<GetElementPtrInst>(U) || isa<BitCastInst>(U)) {
            analyzeUsage(cast<Value>(U), isRead, isWrite, visited, parent, ptrLvl);
        }
        

    }
} 


string demangle(StringRef mangled) {
    int status = -1;
    char *d = abi::__cxa_demangle(mangled.str().c_str(),
                                   nullptr, nullptr, &status);
    string result = mangled.str();
    if (status == 0 && d) {
        result = d;
        auto p = result.find('(');
        if (p != string::npos) result = result.substr(0, p);
    }
    if (d) free(d);
    return result;
}


bool isKernel(Function &F) {
    Module *M = F.getParent();
    NamedMDNode *MD = M->getNamedMetadata("nvvm.annotations");
    if (!MD) return false;
    for (unsigned i = 0; i < MD->getNumOperands(); ++i) {
        MDNode *N = MD->getOperand(i);
        if (N->getNumOperands() < 2) continue;
        if (auto *VM = dyn_cast<ValueAsMetadata>(N->getOperand(0)))
            if (VM->getValue() == &F)
                if (auto *SM = dyn_cast<MDString>(N->getOperand(1)))
                    if (SM->getString() == "kernel") return true;
    }
    return false;
}


string stubToKernel(StringRef name) {
    // First demangle if mangled
    string d = demangle(name);
    const string prefix = "__device_stub__";
    auto p = d.find(prefix);
    if (p != string::npos)
        return d.substr(p + prefix.size());
    return "";   // not a stub
}


struct ArgInfo { string name; bool R, W; };


struct CallSiteClassifier : public ModulePass {
    static char ID;
    CallSiteClassifier() : ModulePass(ID) {}

    //
    map<string, vector<ArgInfo>> buildKernelMap(Module &DevM) {
        map<string, vector<ArgInfo>> km;
        for (Function &F : DevM) {
            if (F.isDeclaration() || !isKernel(F)) continue;
            string kname = demangle(F.getName());
            vector<ArgInfo> args;
            for (Argument &Arg : F.args()) {
                if (!Arg.getType()->isPointerTy()) continue;

                //
                bool R = false, W = false;
                set<Value*> visited;
                set<Value*> parent;
                int prtLvl = getPointerLevel(Arg.getType());

                //
                analyzeUsage(&Arg, R, W, visited, parent, prtLvl);
                string aname = Arg.hasName()
                    ? Arg.getName().str()
                    : ("arg" + to_string(Arg.getArgNo()));
                args.push_back({aname, R, W});
            }
            km[kname] = args;
        }
        return km;
    }

    //
    void analyzeHostIR(Module &HostM, map<string, vector<ArgInfo>> &km,  raw_ostream &Out) {
        for (Function &F : HostM) {
            if (F.isDeclaration()) continue;
            for (BasicBlock &BB : F) {
                for (Instruction &I : BB) {
                    auto *CI = dyn_cast<CallInst>(&I);
                    if (!CI) continue;
                    Function *callee = CI->getCalledFunction();
                    if (!callee) continue;

                    //
                    string kernelName = stubToKernel(callee->getName());
                    if (kernelName.empty()) continue;          // not a kernel stub
                    if (!km.count(kernelName)) continue;       // not in device map

                    unsigned line = CI->getDebugLoc() ? CI->getDebugLoc().getLine() : 0;

                    // ── Print call site header ────────────────────────────
                    Out << F.getName() << ":" << line
                        << "  ->  " << kernelName << "(";
                    for (unsigned i = 0; i < CI->arg_size(); ++i) {
                        if (i) Out << ", ";
                        CI->getArgOperand(i)->printAsOperand(Out, false);
                    }
                    Out << ")\n";

                    //
                    auto &results = km[kernelName];
                    unsigned pIdx = 0;
                    for (unsigned i = 0; i < CI->arg_size() && pIdx < results.size(); ++i) {
                        if (!CI->getArgOperand(i)->getType()->isPointerTy())
                            continue;
                        auto &a = results[pIdx++];
                        Out << "          arg" << (pIdx-1)
                            << " (" << a.name << ") : ";
                        if(a.R && a.W) Out << "READ WRITE";
                        else if (a.R) Out << "READ";
                        else if (a.W) Out << "WRITE";
                        else Out << "NONE";
                        Out << "\n";
                    }
                    Out << "\n";
                }
            }
        }
    }

    bool runOnModule(Module &M) override {
        // ── Open output file ──────────────────────────────────────────────
        error_code EC;
        raw_fd_ostream OutFile("pass_results.txt", EC, sys::fs::OF_Text);
        raw_ostream &Out = EC ? errs() : OutFile;

        // ── Device IR branch ──────────────────────────────────────────────
        if (M.getTargetTriple().find("nvptx") != string::npos) {

            if (DeviceIR.empty()) {

                //
                auto km = buildKernelMap(M);
                for (auto &[kname, args] : km) {
                    Out << "Kernel: " << kname << "\n";
                    for (auto &a : args) {
                        Out << "  " << a.name << " : ";
                        if      (a.R && a.W) Out << "READ WRITE";
                        else if (a.R)        Out << "READ";
                        else if (a.W)        Out << "WRITE";
                        else                 Out << "NONE";
                        Out << "\n";
                    }
                    Out << "\n";
                }

            } else {
                // Should not happen — but handle gracefully
                errs() << "[WARN] -device-ir ignored when input is device IR\n";
            }

        } else {
            // ── Host IR branch — load device IR internally ────────────────
            if (DeviceIR.empty()) {
                errs() << "[ERROR] Running on host IR requires -device-ir=<file>\n";
                return false;
            }
            SMDiagnostic Err;
            auto DevMod = parseIRFile(DeviceIR, Err, M.getContext());
            if (!DevMod) {
                errs() << "[ERROR] Cannot load device IR: " << DeviceIR << "\n";
                Err.print("callsite-classify", errs());
                return false;
            }
            auto km = buildKernelMap(*DevMod);
            analyzeHostIR(M, km, Out);
        }

        if (!EC) {
            OutFile.flush();
            errs() << "── Results written to pass_results.txt ──\n";
        }
        return false;
    }
};
} // namespace

char CallSiteClassifier::ID = 0;
static RegisterPass<CallSiteClassifier>
    X("callsite-classify",
      "Per-Callsite Array Read/Write Classifier",
      false,
      true);