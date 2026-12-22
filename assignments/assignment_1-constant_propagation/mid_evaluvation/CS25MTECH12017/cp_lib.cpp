#include "llvm/ADT/StringRef.h"
#include "llvm/IR/BasicBlock.h"
#include "llvm/IR/InstrTypes.h"
#include "llvm/IR/Instruction.h"
#include "llvm/IR/Value.h"
#include "llvm/Pass.h"
#include "llvm/IR/Function.h"
#include "llvm/IR/Module.h"
#include "llvm/Support/Casting.h"
#include "llvm/IR/Instructions.h"
#include "llvm/Support/ScopedPrinter.h"
#include "llvm/Support/raw_ostream.h"
#include "llvm/IR/CFG.h"
#include <sstream>
#include <fstream>
#include "llvm/Support/FileSystem.h"
#include "llvm/Support/Path.h"
#include <system_error>

#include "llvm/IR/LegacyPassManager.h"

#include <map>
#include <string>

using namespace llvm;
using namespace std;


/*
* 1) Find the inSet of every basic block(BB) by executing constant propagation pass
* 2) Using the inSet of every BB, traverse through that BB's instructions and print the 
*     variable's value in each inst.
* 3) 
*/

namespace {
struct constant_p : public FunctionPass {
  static char ID;
  map<string, string> valueMap;
  constant_p() : FunctionPass(ID) {}
  string fileName;
  map<string,string> emptyMap;

  bool isNumeric(const string& s) {
    istringstream iss(s);
    double d;
    // Check if we can read a double AND if there is no "junk" left at the end
    return (iss >> d) && (iss >> ws).eof();
  }

  string handleBinaryInstruction(unsigned opcode, string op1Val, string op2Val) {
    // // 1. Lattice Logic for BOTTOM and TOP
    // if (op1Val == "BOTTOM" || op2Val == "BOTTOM") return "BOTTOM";
    // if (op1Val == "TOP" || op2Val == "TOP") return "TOP";

    // // 2. Safety Check: Ensure both strings are actually numbers
    // if (!isNumeric(op1Val) || !isNumeric(op2Val)) return "BOTTOM";

    // 3. Perform the Math
    long long v1 = stoll(op1Val);
    long long v2 = stoll(op2Val);
    long long res = 0;

    switch (opcode) {
        case Instruction::Add: res = v1 + v2; break;
        case Instruction::Sub: res = v1 - v2; break;
        case Instruction::Mul: res = v1 * v2; break;
        case Instruction::SDiv: 
        case Instruction::UDiv:
            if (v2 == 0) return "BOTTOM"; 
            res = v1 / v2; 
            break;
        case Instruction::SRem:
        case Instruction::URem:
            if (v2 == 0) return "BOTTOM";
            res = v1 % v2;
            break;
        case Instruction::And: res = v1 & v2; break;
        case Instruction::Or:  res = v1 | v2; break;
        case Instruction::Xor: res = v1 ^ v2; break;
        case Instruction::Shl: res = v1 << v2; break;
        case Instruction::LShr: 
            res = (unsigned long long)v1 >> v2; break;
        case Instruction::AShr: res = v1 >> v2; break;
        default: return "BOTTOM";
    }

    return to_string(res);
  }

  string handleUnaryInstruction(unsigned opcode, string opVal) {
    // 1. Lattice Logic for BOTTOM and TOP
    if (opVal == "BOTTOM") return "BOTTOM";
    if (opVal == "TOP") return "TOP";

    // 2. Safety Check: Ensure string is a number
    if (!isNumeric(opVal)) return "BOTTOM";

    // 3. Perform the Math
    long long v = stoll(opVal);
    long long res = 0;

    switch (opcode) {
        // Standard Unary
        case Instruction::FNeg: 
            res = -v; 
            break;

        // Cast/Conversion Instructions (Unary in LLVM)
        case Instruction::Trunc: 
            // Truncation to i8 (example bitmask)
            res = (int8_t)v; 
            break;

        case Instruction::ZExt: 
            // Zero extend: treat as unsigned to prevent sign-bit propagation
            res = (unsigned int)v; 
            break;

        case Instruction::SExt: 
            // Sign extend: standard long long cast preserves sign
            res = (long long)v; 
            break;

        // Boolean/Logical Unary (often implemented via ICmp in LLVM)
        // But if you handle 'Not' as a custom opcode:
        // case CustomOp::Not: 
        //    res = ~v; 
        //    break;

        default: 
            return "BOTTOM";
    }

    return to_string(res);
}

  void logInstructionState(const string &fileName, 
                          string text,
                          Instruction *I, 
                          string BBName, 
                          map<string, string> &valMap,
                          bool clearContent) {

      //
      SmallString<128> ParentPath(fileName);
      sys::path::remove_filename(ParentPath); // Get the directory part

      if (!ParentPath.empty()) {
          // create_directories handles nested paths (mkdir -p)
          error_code EC = sys::fs::create_directories(ParentPath);
          if (EC) {
              errs() << "Error creating directory: " << EC.message() << "\n";
              return;
          }
      }
      // -------------------------------------------------------

      // Handle file clearing
      if (clearContent) {
          error_code EC;
          raw_fd_ostream ofs(fileName, EC, sys::fs::OF_None);
          return; // File is truncated by opening without Append flag
      }

      // Open file for appending
      error_code EC;
      raw_fd_ostream outFile(fileName, EC, sys::fs::OF_Append);
      
      if (EC) {
          errs() << "Error opening file: " << EC.message() << "\n";
          return;
      }

      if (!text.empty()) {
          outFile << text;
      } else {  
          if (!BBName.empty()) {
              outFile << "\n" << BBName << ":\n";
          }

          if (I != nullptr) {
              // LLVM Instructions can print directly to raw_ostream
              I->print(outFile);

              if (!valMap.empty()) {
                  bool first = true;
                  outFile << " ---> ";
                  for (const auto &[var, val] : valMap) {
                      if (!first) outFile << ", ";
                      if (var.find("%") == string::npos) { outFile << "%"; }
                      outFile << var << "=" << val;
                      first = false;
                  }
              }
              outFile << "\n";
          }
      }
      
      // raw_fd_ostream closes automatically when it goes out of scope
  }


  map<string, string> transformFun(BasicBlock *BB, map<string, string> &outSet, bool write){

    auto isInvalid = [](const string& s) {
        return s == "TOP" || s == "BOT" || s == "";
    };

    auto getMapVal = [](map<string, string> &m, const string &key) {
      auto it = m.find(key);
      if (it != m.end() && !it->second.empty()) {
          return it->second;
      }
      return string("BOTTOM");
    };


    map<string, string> localValueMap(outSet);

    //
    for (Instruction &I : *BB) {
        
        map<string, string> logMap;

        //
        if(auto *allocaIns = dyn_cast<AllocaInst>(&I)){
          
          string varName = allocaIns->getName().str();
          localValueMap.insert({to_string(varName), "TOP"});

          // errs() << "Instruction: " << I << " ----> ";
          // errs() << "Name: " << varName << "\n";

          if(write){
            logMap[varName] = localValueMap[varName];
          }
        }

        //
        else if(auto *storeIns = dyn_cast<StoreInst>(&I)){
          
          string varName = storeIns->getPointerOperand()->getName().str();
          string storeName = storeIns->getValueOperand()->getNameOrAsOperand();
          string storeVal = isa<ConstantInt>(storeIns->getValueOperand()) ? storeName : getMapVal(localValueMap ,storeName);
          localValueMap[varName] = storeVal;

          // errs() << "Instruction: " << I << " ----> ";
          // errs() << "varName: " << varName << "; ";
          // errs() << "storeName: " << storeName << "; ";
          // errs() << "storeVal: " << storeVal << "\n";

          if(write){
            logMap[varName] = localValueMap[varName];
            if(!isa<ConstantInt>(storeIns->getValueOperand())) {logMap[storeName] = storeVal;}
          }
        }

        //
        else if(auto *loadIns = dyn_cast<LoadInst>(&I)){
          
          string Name;
          raw_string_ostream RSO(Name);
          loadIns->printAsOperand(RSO, false); 
          
          string varName = RSO.str();
          string loadName = loadIns->getPointerOperand()->getNameOrAsOperand();
          string loadVal = isa<ConstantInt>(loadIns->getPointerOperand()) ? loadName : getMapVal(localValueMap ,loadName);
          localValueMap[varName] = loadVal;

          // errs() << "Instruction: " << I << " ----> ";
          // errs() << "varName: " << varName << "; ";
          // errs() << "loadName: " << loadName << "; ";
          // errs() << "loadVal: " << loadVal << "\n";

          if(write){
            logMap[varName] = localValueMap[varName];
            if(!isa<ConstantInt>(loadIns->getPointerOperand())) {logMap[loadName] = loadVal;}
          }
        }
      
        //
        else if(I.isBinaryOp()){

          auto *op = dyn_cast<BinaryOperator>(&I);
          Value *operand1 = op->getOperand(0);
          Value *operand2 = op->getOperand(1);
          unsigned opcode = op->getOpcode();
          string finalVal = "BOTTOM";

          //
          string op1Name = operand1->getNameOrAsOperand();
          string op1Val = isa<ConstantInt>(operand1) ? op1Name : getMapVal(localValueMap ,op1Name);
          string op2Name = operand2->getNameOrAsOperand();
          string op2Val = isa<ConstantInt>(operand2) ? op2Name : getMapVal(localValueMap ,op2Name);
          string varName = I.getName().str();

          if(isNumeric(op1Val) && isNumeric(op2Val)){
            finalVal = handleBinaryInstruction(opcode, op1Val, op2Val);
          } 
          else if (op1Val == "BOTTOM" || op2Val == "BOTTOM"){finalVal = "BOTTOM";}
          else{finalVal = "TOP";}



          localValueMap[varName] = finalVal;

          // errs() << "Instruction: " << I << " ----> ";
          // errs() << "Name: " << varName << "; ";
          // errs() << "operand1: " << op1Val << "; ";
          // errs() << "operand2: " << op2Val << "; ";
          // errs() << "operand1_name: " << operand1->getNameOrAsOperand() << "; ";
          // errs() << "operand2_name: " << operand2->getNameOrAsOperand() << "\n";

          if(write){
            logMap[varName] = localValueMap[varName];
            if(!isa<ConstantInt>(operand1)) {logMap[op1Name] = op1Val;}
            if(!isa<ConstantInt>(operand2)) {logMap[op2Name] = op2Val;}
          }
        }

        //
        else if(I.isUnaryOp()){

          auto *op = dyn_cast<UnaryOperator>(&I);
          Value *operand = op->getOperand(0);
          unsigned opcode = op->getOpcode();
          string finalVal = "BOTTOM";

          //
          string opName = operand->getNameOrAsOperand();
          string opVal = isa<ConstantInt>(operand) ? opName : getMapVal(localValueMap ,opName);
          string varName = I.getName().str();

          if(isNumeric(opVal)){
            finalVal = handleUnaryInstruction(opcode, opVal);
          } 
          else {finalVal = "BOTTOM";}



          localValueMap[varName] = finalVal;

          if(write){
            logMap[varName] = localValueMap[varName];
            if(!isa<ConstantInt>(operand)) {logMap[opName] = opVal;}
          }
        }

        //
        else if(isa<CallInst>(I)){
          string varName = I.getName().str();
          localValueMap[varName] = "TOP";

          auto *CI = dyn_cast<CallInst>(&I);
          for (unsigned i = 0; i < CI->arg_size(); ++i) {
            Value *Arg = CI->getArgOperand(i);
            Type *ArgTy = Arg->getType();

            string argName = Arg->getNameOrAsOperand();
            if(argName.substr(0, 13) != "getelementptr") { 
              if(ArgTy->isPointerTy()) {localValueMap[argName] ="BOTTOM";}
              logMap[argName] = localValueMap[argName];
            }
          }

          if(write){
            logMap[varName] = localValueMap[varName];
          }
        }

        // Specifically check for Integer Comparison (icmp)
        else if (auto *ICmp = dyn_cast<ICmpInst>(&I)) {

            Value *operand1 = ICmp->getOperand(0);
            Value *operand2 = ICmp->getOperand(1);
            string finalVal = "BOTTOM";

            //
            string op1Name = operand1->getNameOrAsOperand();
            string op1Val = isa<ConstantInt>(operand1) ? op1Name : getMapVal(localValueMap ,op1Name);
            string op2Name = operand2->getNameOrAsOperand();
            string op2Val = isa<ConstantInt>(operand2) ? op2Name : getMapVal(localValueMap ,op2Name);
            string varName = I.getName().str();

            if(isNumeric(op1Val) && isNumeric(op2Val)){
              // if (ICmp->getPredicate() == ICmpInst::ICMP_EQ) {
              //   finalVal = op1Val == op2Val ? "1" : "0";
              // } else { 
                APInt lhsVal(32, op1Val, 10);
                APInt rhsVal(32, op2Val, 10);
                finalVal = ICmpInst::compare(lhsVal, rhsVal, ICmp->getPredicate()) ? "1" : "0";
              // }
            }

            // errs() << "Instruction: " << I << " ----> ";
            // errs() << "Name: " << varName << "; ";
            // errs() << "val: " << finalVal << "\n";

            localValueMap[varName] = finalVal;

            if(write){
              logMap[varName] = localValueMap[varName];
              if(!isa<ConstantInt>(operand1)) {logMap[op1Name] = op1Val;}
              if(!isa<ConstantInt>(operand2)) {logMap[op2Name] = op2Val;}
            }

        }

        else if(auto *BI = dyn_cast<BranchInst>(&I)){
          if (BI->isConditional() and write) {
              string varName = BI->getCondition()->getNameOrAsOperand();
              logMap[varName] = localValueMap[varName];
          }
        }
        
        if (I.isTerminator()) {
          // errs() << "  This is a terminator instruction.\n";
        }

        if(write){logInstructionState(fileName, "", &I, "", logMap, false);}
    }

      return localValueMap;
  }

  map<string, string> meetOf(map<string, string> mapA, map<string, string> mapB) {
    
      if (mapB.size() > mapA.size()) { swap(mapA, mapB); }
      map<string, string> meetMap = move(mapA);

      for (const auto& [key, valB] : mapB) {
        
          auto it = meetMap.find(key);

          if (it != meetMap.end()) {
              string& valA = it->second;

              // Lattice Merge Logic
              if (valA == valB) {continue;}
              else {valA = "BOTTOM";}
          } else {
              // Key is in B but was not in A.
              meetMap[key] = "BOTTOM";
          }
      }

      return meetMap;
  }

  map<string, string> getSetValueFromMap(map<BasicBlock*, map<string, string>> &inpMap, BasicBlock *key){
    if(key == nullptr) return {};
    auto it = inpMap.find(key);
    if (it != inpMap.end()) {
        return it->second;
    }

    return {};

  }

  void printMap(const map<string, string> &varMap){

    if (varMap.empty()) {
            errs() << "  (Empty set)\n";
        } else {
            for (const auto& [varName, value] : varMap) {
                errs() << "  " << varName << " => " << value << "\n";
            }
        }
  }

  void printOutSetMap(map<BasicBlock*, map<string, string>> &outSetMap){
        for (const auto& [bb, varMap] : outSetMap) {
        // 1. Print BasicBlock identifier
        if (bb) {
            errs() << "BasicBlock [" << bb->getName().str() << "]:\n";
        } else {
            errs() << "BasicBlock [nullptr]:\n";
        }

        // 2. Iterate through the inner map of variables
        printMap(varMap);
        errs() << "--------------------------\n";
    }
  }

  map<string, string> getMapInitializedWithTOP(map<string, string> &inpMap){

    map<string, string> newMap;
    for (pair<string, string> p : inpMap) {
      newMap.insert({p.first, "TOP"});
    }

    return newMap;
  }

  string getOutputFileName(const string& rawName) {
    // 1. Locate boundaries
    size_t lastSlash = rawName.find_last_of('/');
    size_t lastDot = rawName.find_last_of('.');
    
    size_t start = (lastSlash == string::npos) ? 0 : lastSlash + 1;
    
    size_t length = (lastDot == string::npos || lastDot < start) 
                    ? string::npos 
                    : lastDot - start;

    return "./output/" + rawName.substr(start, length) + ".txt";
}

  bool runOnFunction(Function &F) override {
    // write your code here

    //
    // fileName = "file_bitwise_int_arthm"; //F.getParent()->getSourceFileName();
    // fileName = F.getParent()->getModuleIdentifier();
    // fileName = fileName.replace(2, 6, "output");
    // fileName = fileName.replace(fileName.find_last_of('.'), 3, ".txt");

    Module *M = F.getParent();
    string rawName = M ? M->getModuleIdentifier() : "default.ll";
    fileName = getOutputFileName(rawName);

    // Check if this specific F is the very first function in the Module's list
    if (&*M->begin() == &F) {
      map<string,string> emptyMap;
      logInstructionState(fileName, "", nullptr, "", emptyMap, true);
      // errs() << "\n>>> This is the FIRST function in the file: " << F.getName() << "\n";
    }

    { //
      vector<BasicBlock*> workList;
      map<BasicBlock*, map<string, string>> outSetMap;
      map<BasicBlock*, map<string, string>> inSetMap;


      // adding blocks to the workList
      for(BasicBlock &BB: F){
        workList.push_back(&BB);
        outSetMap.insert({&BB, {}});
      }
      reverse(workList.begin(), workList.end());


      //
      while(!workList.empty()) {

        //
        BasicBlock *currBB = workList.back();
        workList.pop_back();
        errs() << "\n" << "BB_name: " << currBB->getName() << "\n";

        //
        map<string, string> currOutSet = getSetValueFromMap(outSetMap, currBB);
        map<string, string> localInSetMap = inSetMap[currBB];


        //
        vector<BasicBlock*> BBPredecessorList;
        if(currBB->getName() == "entry") BBPredecessorList.push_back(nullptr);
        for(BasicBlock *predecessorBB: predecessors(currBB)){
          BBPredecessorList.push_back(predecessorBB);
        }

        while(!BBPredecessorList.empty()){

          BasicBlock *predecessorBB = BBPredecessorList.back();
          BBPredecessorList.pop_back();

          //
          map<string, string> predOutSet = getSetValueFromMap(outSetMap, predecessorBB);
          localInSetMap = meetOf(localInSetMap, predOutSet);

        }

        inSetMap[currBB] = localInSetMap;
        auto newOutSet = transformFun(currBB, localInSetMap, false);
        errs() << "newOutSet: " ;printMap(newOutSet);

        if(newOutSet != currOutSet){

          outSetMap[currBB] = newOutSet;
          for(auto *successorBB : successors(currBB)){
            workList.push_back(successorBB);
          }

        }

      }

      //
      logInstructionState(fileName, F.getName().str() + "\n", nullptr, "", emptyMap, false);
      for(BasicBlock &BB: F){
        logInstructionState(fileName, ("--------------------\n"), nullptr, "", emptyMap, false);
        transformFun(&BB, inSetMap[&BB], true);
      }
      logInstructionState(fileName, ("\n\n"), nullptr, "", emptyMap, false);

      // printOutSetMap(outSetMap);
    }


    // Return all analyses as preserved if you don't modify the IR
    return false;
  }
}; // end of struct constant_p
}  // end of anonymous namespace

char constant_p::ID = 0;
static RegisterPass<constant_p> X(
                            "libCP_given", 
                            "Constant Propagation Pass for Assignment",
                             false /* Only looks at CFG */,
                             false /* Analysis Pass */);
