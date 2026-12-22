#include "llvm/CodeGen/MachineSSAContext.h"
#include "llvm/IR/Argument.h"
#include "llvm/IR/BasicBlock.h"
#include "llvm/IR/CFG.h"
#include "llvm/IR/Constant.h"
#include "llvm/IR/Constants.h"
#include "llvm/Pass.h"
#include "llvm/IR/Function.h"
#include "llvm/Support/ScopedPrinter.h"
#include "llvm/Support/raw_ostream.h"
#include "llvm/Support/Casting.h"
#include "llvm/IR/Instructions.h"

#include "llvm/IR/LegacyPassManager.h"
#include <iterator>
#include <map>
#include <set>
#include <string>
#include <vector>
#include "llvm/Support/FileSystem.h"
#include "llvm/Support/Path.h"


using namespace llvm;
using namespace std;

namespace {

  bool writternOnce = false;

  struct StackType{
    unsigned llvmPtrLvl;
    set<string> valueSet;
    map<string, set<vector<int>>> gepMap;

    bool operator==(const StackType& Other) const {
      // Logic check: Should you also compare llvmPtrLvl? 
      // Usually, if the pointer levels are different, they aren't "equal."
      return llvmPtrLvl == Other.llvmPtrLvl && 
              valueSet == Other.valueSet &&
              gepMap == Other.gepMap;
    }

    bool operator!=(const StackType& Other) const {
        return !(*this == Other);
    }

  };

  struct AllocaVarAndReg {
    unsigned llvmPtrLvl;
    string pointingAddr;
    string varType; // alloca, virtualReg, global, alias
    set<string> valueSet;
    bool isPointingFunArg = false;
    bool isAlloca = false;
    bool isReg = false;
    map<string, set<vector<int>>> gepMap; // <baseAddr of each value in valueSet(only applicable to reg), gepindices>
    

    // AllocaVarAndReg(AllocaVarAndReg &obj) {
    //   this->llvmPtrLvl = obj.llvmPtrLvl;
    //   this->pointingAddr = obj.pointingAddr;
    // }

    AllocaVarAndReg() : llvmPtrLvl(0), pointingAddr(""), isAlloca(false), isReg(false), isPointingFunArg(false) {}

    AllocaVarAndReg(unsigned ptrlvl, string pointingAddress, bool isAlloca, bool isReg, set<string> valSet, bool isPointingFunArg, map<string, set<vector<int>>> gepMap) {
      this->llvmPtrLvl = ptrlvl;
      this->pointingAddr = pointingAddress;
      this->isAlloca = isAlloca;
      this->isReg = isReg;
      this->valueSet = valSet;
      this->isPointingFunArg = isPointingFunArg;
      this->gepMap = gepMap;
    }

    bool operator==(const AllocaVarAndReg& Other) const {
      // Logic check: Should you also compare llvmPtrLvl? 
      // Usually, if the pointer levels are different, they aren't "equal."
      return llvmPtrLvl == Other.llvmPtrLvl && 
              pointingAddr == Other.pointingAddr &&
              isAlloca == Other.isAlloca &&
              isReg == Other.isReg &&
              gepMap == Other.gepMap &&
              valueSet == Other.valueSet;
    }

    bool operator!=(const AllocaVarAndReg& Other) const {
        return !(*this == Other);
    }

  };

  struct BBFlowDataWrapper{
    map<string, AllocaVarAndReg> allocaRegVarsMap;
    map<string, StackType> virtualStack;

    bool operator==(const BBFlowDataWrapper& Other) const {
      // Logic check: Should you also compare llvmPtrLvl? 
      // Usually, if the pointer levels are different, they aren't "equal."
      return allocaRegVarsMap == Other.allocaRegVarsMap && virtualStack == Other.virtualStack;
    }

    bool operator!=(const BBFlowDataWrapper& Other) const {
        return !(*this == Other);
    }

    string getPointsAddrInAllocaRegFor(string &varName){
      return allocaRegVarsMap[varName].pointingAddr;
    }

    set<string> setValueSetAtStackAddr(string &addr, set<string> &valSet){
      virtualStack[addr].valueSet = valSet;
      return virtualStack[addr].valueSet;
    }

  };



struct alias_c : public FunctionPass {
  static char ID;
  alias_c() : FunctionPass(ID) {}

  string extratPTAValueForLog(const map<string, set<string>>& inpmap, const string& key) {
    // 1. Efficient empty map/missing key check
    auto it_map = inpmap.find(key);
    if (it_map == inpmap.end() || it_map->second.empty()) {
        return key + " -> {}";
    }

    // 2. Pre-allocate or build the string
    string result = key + " -> {";
    const set<string>& valSet = it_map->second;
    bool first = true;

    for (const string& val : valSet) {
        if (!first) {
            result += ", ";
        }
        result += val;
        first = false;
    }

    result += "}";
    return result;
  }

  void logOutput(const string &fileName, string text, bool clear) {
    // 1. Ensure the directory exists
    SmallString<128> ParentPath(fileName);
    sys::path::remove_filename(ParentPath);

    if (!ParentPath.empty()) {
        if (error_code EC = sys::fs::create_directories(ParentPath)) {
            // errs() << "Error creating directory " << ParentPath << ": " << EC.message() << "\n";
            return;
        }
    }

    // 2. Determine Open Flags
    // If clear is true, we use OF_None (which truncates/overwrites by default)
    // If clear is false, we use OF_Append
    sys::fs::OpenFlags Flags = sys::fs::OF_Text;
    if (clear) {
        Flags |= sys::fs::OF_None; 
    } else {
        Flags |= sys::fs::OF_Append;
    }

    error_code EC;
    raw_fd_ostream outFile(fileName, EC, Flags);
    
    if (EC) {
        // errs() << "Error opening file " << fileName << ": " << EC.message() << "\n";
        return;
    }

    // 3. Write/Append the text
    if (!text.empty()) {
        outFile << text << "\n";
        outFile.flush(); 
    }
  }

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

  set<string> getSetForPointerLvl(string baseAddr, int ptrlevel, map<string, StackType> stack){

    // if(ptrlevel < 1) return baseSet;
    auto &processingSet = stack[baseAddr].valueSet;
    set<string> newSet;
    for(int lvl=0; lvl<ptrlevel; lvl++){

      newSet.clear();
      for(string pointer: processingSet){
        newSet.insert(stack[pointer].valueSet.begin(), stack[pointer].valueSet.end());
      }

      processingSet = newSet;
    }

    return processingSet;
  }
  

  BBFlowDataWrapper getBBFlowDataFromMap(map<BasicBlock*, BBFlowDataWrapper> &inpMap, BasicBlock *key){
    if(key == nullptr) return {};
    auto it = inpMap.find(key);
    if (it != inpMap.end()) {
        return it->second;
    }

    return {};

  }

  map<string, set<vector<int>>> unionOfMap_String_setVector(map<string, set<vector<int>>> &map1, map<string, set<vector<int>>> &map2){

    for(auto eachMap2Gep: map2){
      if(map1.find(eachMap2Gep.first) == map1.end()){
        map1[eachMap2Gep.first] = eachMap2Gep.second;
      } else{
        map1[eachMap2Gep.first].insert(eachMap2Gep.second.begin(), eachMap2Gep.second.begin());
      }
    }

    return map1;
  }

  map<string, StackType> unionOfMapOfStack(map<string, StackType> &map1, map<string, StackType> map2){

    for(auto &autoMap2: map2){
      string ptrName2 =autoMap2.first;
      auto map2Set = autoMap2.second.valueSet;
      map<string, set<vector<int>>> map2GepMap = autoMap2.second.gepMap;
      if(map1.find(ptrName2) == map1.end()){
        map1[ptrName2] = StackType(autoMap2.second);
      } else {
        auto map2ValSet = map2[ptrName2].valueSet;
        map1[ptrName2].valueSet.insert(map2Set.begin(), map2Set.end());
        unionOfMap_String_setVector(map1[ptrName2].gepMap, map2GepMap);
      }
    }
    return map1;
  }

  map<string, AllocaVarAndReg> unionOfMapOfAllocaAndReg(map<string, AllocaVarAndReg> &map1, map<string, AllocaVarAndReg> map2){

    for(auto &autoMap2: map2){
      string ptrName2 =autoMap2.first;
      if(map1.find(ptrName2) == map1.end()){
        auto map2AllocaAndReg = autoMap2.second;
        map1[ptrName2] = AllocaVarAndReg(map2AllocaAndReg);
      }
    }
    return map1;
  }

  BBFlowDataWrapper unionOfBBFlowData(BBFlowDataWrapper BBFlowData1, BBFlowDataWrapper BBFlowData2){
    map<string, StackType> &setMap1 = BBFlowData1.virtualStack;
    map<string, StackType> &setMap2 = BBFlowData2.virtualStack;
    map<string, AllocaVarAndReg> &allocaRegmap1 = BBFlowData1.allocaRegVarsMap;
    map<string, AllocaVarAndReg> &allocaRegmap2 = BBFlowData2.allocaRegVarsMap;

    BBFlowData1.virtualStack = unionOfMapOfStack(setMap1, setMap2);
    BBFlowData1.allocaRegVarsMap = unionOfMapOfAllocaAndReg(allocaRegmap1, allocaRegmap2);

    return BBFlowData1;
  }

  void handleAssigningValuesToPTSOfPTS(string destinationName, string sourceName, BBFlowDataWrapper &currBBSFlowData){

    //
    auto &allocaRegVarsMap = currBBSFlowData.allocaRegVarsMap;
    auto &virtualStack = currBBSFlowData.virtualStack;

    //
    set<string> destinationValSet = allocaRegVarsMap[destinationName].valueSet;
    set<string> sourceValSet = allocaRegVarsMap[sourceName].valueSet;
    auto sourceGepMap = allocaRegVarsMap[sourceName].gepMap;

    // set<string> &valSetAtDestinationAddr = currBBStack[destinationAddr].valueSet;
    // set<string> &valSetAtSourceAddr = currBBStack[sourceAddr].valueSet;
    // errs() << "\n&valSetAtSourceAddr: "; printSet("", sourceValSet);

    if(allocaRegVarsMap[sourceName].isAlloca){
      sourceValSet = {allocaRegVarsMap[sourceName].pointingAddr};
    }

    // errs() << "\ndestinationBaseSet.size(): " << destinationBaseSet.size();
    if(destinationValSet.size() == 1){
      string ptrName = *destinationValSet.begin();
      virtualStack[ptrName].valueSet = set<string>(sourceValSet);
      virtualStack[ptrName].gepMap = sourceGepMap;
      return;
    }

    for(string ptrName: destinationValSet){
      set<string> &setAtPtr = virtualStack[ptrName].valueSet;
      auto &gepMapEach = virtualStack[ptrName].gepMap;
      setAtPtr.insert(sourceValSet.begin(), sourceValSet.end());
      gepMapEach.insert(sourceGepMap.begin(), sourceGepMap.end());
    }

  }

  string createPointerLocInStackForArg(int ptrLvl, int lastArgStackptrLvl, map<string, StackType> &virtualStack, string argName, string argBaseAddrName){
    if(ptrLvl > lastArgStackptrLvl) {  
      string argPointsAddrName;
      for(int lvl=lastArgStackptrLvl; lvl<=ptrLvl; lvl++){
        string argAddrName = argBaseAddrName + to_string(lvl);
        argPointsAddrName = (lvl == 1) ? ("commonArgAddr.ptrLvl0") :  argBaseAddrName + to_string(lvl-1);
        virtualStack[argAddrName].llvmPtrLvl = lvl;
        virtualStack[argAddrName].valueSet = {argPointsAddrName};

        // printSet("ArgAddrCreate for Lvl: " + to_string(lvl), virtualStack[argAddrName].valueSet);
      }
    }
    return (ptrLvl == 1) ? ("commonArgAddr.ptrLvl0") : argBaseAddrName + to_string(ptrLvl-1);
  }

  bool isIntersectionEmpty(const std::set<std::string>& set1, const std::set<std::string>& set2) {
    auto it1 = set1.begin();
    auto it2 = set2.begin();

    while (it1 != set1.end() && it2 != set2.end()) {
        if (*it1 < *it2) {
            ++it1;
        } else if (*it2 < *it1) {
            ++it2;
        } else {
            return false; // Found a common element! Intersection is NOT empty.
        }
    }
    return true; // Reached the end with no matches.
  }

  void replaceSomeStringInSet(set<string> &someSet, string &targetStr){

    for(string str: someSet){
        auto pos = str.find(targetStr);
        if(pos != string::npos){
          str.erase(pos, targetStr.length());
        }
      }

  }

  map<string, set<string>> getAliasInfo(BBFlowDataWrapper bbflowData){

    /* 
    * traversing all multi-level pointers(more than 1 in C/C++) alias till last level (single pointer) and 
    * store it in their respective pointing set
    */
    auto &allocaRegMap = bbflowData.allocaRegVarsMap;
    auto &virtualStack = bbflowData.virtualStack;
    map<string, set<string>> allocaRegSinglePointerPtsTo;
    string target = ".pointsToAddr";
    for(auto &allocaRegPair: allocaRegMap){
      string allocaRegPtrName = allocaRegPair.first;
      auto &llvmPtrLvl = allocaRegPair.second.llvmPtrLvl;
      auto &ptsAddr = allocaRegPair.second.pointingAddr;
      auto &isAlloca = allocaRegPair.second.isAlloca;
      auto &isReg = allocaRegPair.second.isReg;
      auto &isPointingFunArg = allocaRegPair.second.isPointingFunArg;
      auto &valueSet = allocaRegPair.second.valueSet;
      // if((isAlloca && !isReg && !isPointingFunArg && llvmPtrLvl >= 2)){
      if((isAlloca && llvmPtrLvl >= 2)){

        //
        if(isPointingFunArg)
        { 
          string target1 = ".addr";
          auto pos = allocaRegPtrName.find(target1);
          if(pos != string::npos) {allocaRegPtrName.erase(pos, target1.length());}
        }
        allocaRegSinglePointerPtsTo[allocaRegPtrName] = getSetForPointerLvl(ptsAddr, llvmPtrLvl - 2, virtualStack);
        // printSet("allocaRegSinglePointerPtsTo[allocaRegPtrName]if1->" + allocaRegPtrName + ": ", allocaRegSinglePointerPtsTo[allocaRegPtrName]);
        // errs() << "->isPointingFunArg: " << isPointingFunArg;
        replaceSomeStringInSet(allocaRegSinglePointerPtsTo[allocaRegPtrName], target);
        
      }
      
    }

    /*
    * collect all the alias information.
    */
    map<string, set<string>> aliasMap;
    for(auto &ptrPair: allocaRegSinglePointerPtsTo){
      aliasMap[ptrPair.first] = {};
      for(auto &ptrPairChecking: allocaRegSinglePointerPtsTo){
        if(ptrPair.first == ptrPairChecking.first) {continue;}
        if(!isIntersectionEmpty(ptrPair.second, ptrPairChecking.second)){
          aliasMap[ptrPair.first].insert(ptrPairChecking.first);
        }
      }
    }

    return aliasMap;
  }

  void printSet(string text, set<string> valSet){
    errs() << "\n" << text << ": {";
    for(auto val: valSet){errs() << val << ", ";}
    errs() << "}";
  }

  BBFlowDataWrapper transform(BasicBlock &BB, BBFlowDataWrapper &inBBFlowDataVars){

    auto newBBFlowDataVars = BBFlowDataWrapper(inBBFlowDataVars);

    for(auto &I: BB){

      if(auto *allocaIns = dyn_cast<AllocaInst>(&I)){
        // if(allocaIns->getType()->isPointerTy()){

          set<string> emptySet;
          string lhsVarName = allocaIns->getName().str();
          unsigned ptrLvl = getPointerLevel(allocaIns->getType());
          string returnedAddrByAlloca = lhsVarName + ".pointsToAddr";

          //
          newBBFlowDataVars.allocaRegVarsMap[lhsVarName] = {
            ptrLvl, 
            returnedAddrByAlloca,
            true,
            false,
            {},
            false,
            {{returnedAddrByAlloca, {}}}
          };
          newBBFlowDataVars.setValueSetAtStackAddr(returnedAddrByAlloca, emptySet);
        // }

        // errs() << "ptrLvl: " << ptrLvl << "( " << I << " )\n";

      }

      /*
      store i32* %a, i32** %p, align 8
      storeSource -> %a;
      storeDestination -> %p;
      */
      if(auto *storeIns = dyn_cast<StoreInst>(&I)){
        Value *storeSource = storeIns->getValueOperand();
        Value *storeDestination = storeIns->getPointerOperand();

        if(!storeSource || !storeDestination) continue;

        // only for pointer store
        if(storeSource->getType()->isPointerTy() 
            && !isa<ConstantPointerNull>(storeSource)){
          
          string storeSourceName = storeSource->getNameOrAsOperand();
          string storeDestinationName = storeDestination->getNameOrAsOperand();
          AllocaVarAndReg &sourceAllocaVarAndReg = newBBFlowDataVars.allocaRegVarsMap[storeSourceName];
          AllocaVarAndReg &destinationAllocaVarAndReg = newBBFlowDataVars.allocaRegVarsMap[storeDestinationName];

          // errs() << "\nisa<AllocaInst>(storeDestination): " << isa<AllocaInst>(storeDestination) << " -> " << I;
          if(sourceAllocaVarAndReg.llvmPtrLvl+1 != destinationAllocaVarAndReg.llvmPtrLvl){
            errs() << "\nerr:\nI->" << I <<  "\nstore op astrick(*) mismatch " 
                    << " source" << "(" << storeSourceName << "): " << sourceAllocaVarAndReg.llvmPtrLvl 
                    << " destination" << "(" << storeDestinationName << "): " << destinationAllocaVarAndReg.llvmPtrLvl;
          }
          
          /*
          * checks the destination location is pointer/register 
          * returns true, if it is stack pointer
          * Example: store i32 %1, i32* %stack_var
          */
          if(destinationAllocaVarAndReg.llvmPtrLvl > 0){ 

            string destinationPointsToAddr = destinationAllocaVarAndReg.pointingAddr;
            set<string> destinationValueSet = destinationAllocaVarAndReg.valueSet;
            
            string sourcePointsToAddr = sourceAllocaVarAndReg.pointingAddr;
            set<string> sourceValueSet = sourceAllocaVarAndReg.valueSet;
            auto &virtualStack = newBBFlowDataVars.virtualStack;

            if(destinationAllocaVarAndReg.isAlloca && sourceAllocaVarAndReg.isAlloca){  // p = q, p = &q
              
              virtualStack[destinationPointsToAddr].valueSet = {sourcePointsToAddr};
              virtualStack[destinationPointsToAddr].gepMap = {{sourcePointsToAddr, {}}};
              // errs() << "\n virtualStack[destinationPointsToAddr].valueSet: " << I << " ";
              // printSet("", virtualStack[destinationPointsToAddr].valueSet);

            } else if(destinationAllocaVarAndReg.isReg && sourceAllocaVarAndReg.isAlloca){  // *p = q

              handleAssigningValuesToPTSOfPTS(storeDestinationName, storeSourceName, newBBFlowDataVars);

            } else if(destinationAllocaVarAndReg.isAlloca && sourceAllocaVarAndReg.isReg){  // p = *q

              virtualStack[destinationPointsToAddr].valueSet = sourceValueSet;
              virtualStack[destinationPointsToAddr].gepMap = sourceAllocaVarAndReg.gepMap;
              
              if(sourceAllocaVarAndReg.isPointingFunArg){
                destinationAllocaVarAndReg.isPointingFunArg = sourceAllocaVarAndReg.isPointingFunArg;
              }
              // errs() << "\nvirtualStack[destinationPointsToAddr].valueSet: " << I << " " 
              // << "; sourceAllocaVarAndReg.isPointingFunArg: " << sourceAllocaVarAndReg.isPointingFunArg
              // << "; destinationAllocaVarAndReg.isPointingFunArg" << destinationAllocaVarAndReg.isPointingFunArg;
              // printSet("", virtualStack[destinationPointsToAddr].valueSet);
              // if(sourceAllocaVarAndReg.isPointingFunArg) {
              //   destinationAllocaVarAndReg.pointingAddr = argBaseAddrName + to_string(destinationAllocaVarAndReg.llvmPtrLvl-1);
              //   destinationAllocaVarAndReg.isPointingFunArg = true;
              // }

            } else if(destinationAllocaVarAndReg.isReg && sourceAllocaVarAndReg.isReg){ // *p = *q

              handleAssigningValuesToPTSOfPTS(storeDestinationName, storeSourceName, newBBFlowDataVars);
            }
            // if(isa<AllocaInst>(storeDestination)){
            //   if(isa<AllocaInst>(storeSource)){newBBFlowDataVars[storeDestinationName].pointingSet = {storeSourceName};}
            //   else{
            //     newBBFlowDataVars[storeDestinationName].pointingSet = newBBFlowDataVars[storeSourceName].pointingSet;
            //   }
            // } else {
            //   handleAssigningValuesToPTSOfPTS(newBBFlowDataVars[storeDestinationName], newBBFlowDataVars[storeSourceName], newBBFlowDataVars, storeSourceName);
            // }
          }
        }
      }

      if(auto *loadIns = dyn_cast<LoadInst>(&I)){

        //
        string Name;
        raw_string_ostream RSO(Name);
        loadIns->printAsOperand(RSO, false); 

        //
        auto &virtualStack = newBBFlowDataVars.virtualStack;
        auto &allocaRegVarsMap = newBBFlowDataVars.allocaRegVarsMap;
        
        //
        string loadDestinationName = RSO.str();
        Value *loadPtrOperand = loadIns->getPointerOperand();
        if(!loadPtrOperand) continue;
        string loadSourceName = loadPtrOperand->getNameOrAsOperand();
        map<string, set<vector<int>>> newGepMap;
        
        // if(loadIns->getType()->isPointerTy()){
        set<string> newSet;
        if(allocaRegVarsMap[loadSourceName].isAlloca){
          string sourcePointingAddr = newBBFlowDataVars.getPointsAddrInAllocaRegFor(loadSourceName);
          newSet = virtualStack[sourcePointingAddr].valueSet;
          newGepMap = virtualStack[sourcePointingAddr].gepMap;
        } else{
          for(string pointingAddrEach: allocaRegVarsMap[loadSourceName].valueSet){
            auto eachSet = virtualStack[pointingAddrEach].valueSet;
            auto eachGepMap = virtualStack[pointingAddrEach].gepMap;
            newSet.insert(eachSet.begin(), eachSet.end());
            newGepMap.insert(eachGepMap.begin(), eachGepMap.end());
          }
        }

        allocaRegVarsMap[loadDestinationName] = {
          allocaRegVarsMap[loadSourceName].llvmPtrLvl-1,
          "",
          false,
          true,
          newSet,
          false,
          newGepMap
        };
          // errs() << "loadDestinationName(" + loadDestinationName + ") -> " << I << " -> ";
          // printSet("", allocaRegVarsMap[loadDestinationName].valueSet);
        // }


      }

      if(auto *gep = dyn_cast<GetElementPtrInst>(&I)){

        // ref inst: %elem_ptr = getelementptr [4 x i32], [4 x i32]* %arr, i32 0, i32 2
        Value *result = gep;  //1) The Result Register (%elem_ptr)
        Value *basePtr = gep->getPointerOperand();  //2) The Base Pointer (%arr)
        Type *srcType = gep->getSourceElementType();  //3) The Source Element Type ([4 x i32])

        if(!basePtr || !srcType) continue;

        vector<int> indexValAt;
        string sourceName = basePtr->getNameOrAsOperand();
        string destinationName = gep->getName().str();

        //
        auto &virtualStack = newBBFlowDataVars.virtualStack;
        auto &allocaRegVarsMap = newBBFlowDataVars.allocaRegVarsMap;

        //
        string sourcePointingAddr = allocaRegVarsMap[sourceName].pointingAddr;
        map<string, set<vector<int>>> &gepMapSource = allocaRegVarsMap[sourceName].gepMap;
        map<string, set<vector<int>>> gepMapDestination;
        set<string> finalValueSet;

        //
        if(allocaRegVarsMap[sourceName].isAlloca){
          gepMapDestination = map<string, set<vector<int>>>({{allocaRegVarsMap[sourceName].pointingAddr, {}}});
        } else{
          gepMapDestination = map<string, set<vector<int>>>(gepMapSource); //coping
        }

        // errs() << "\ngepMapDestination before (" << I << ")" << " {";
        // for(auto pairEach: gepMapDestination){
        //   errs() << pairEach.first << "->{";
        //   for(auto setEach: pairEach.second){
        //     errs() << "[";
        //     for(auto valEach: setEach){errs() << valEach << ", ";}
        //     errs() << "], ";
        //   }
        //   errs() << "}, ";
        // }
        // errs() << "}\n";
        
        map<string, bool> isAllZero;
        if(!srcType->isArrayTy()){

          //4) The Indices (i32 0, i32 2)
          int i=0;
          for (auto it = gep->idx_begin(), ie = gep->idx_end(); it != ie; ++it, i++) {
            Value *indexValue = it->get();
            if (!indexValue) continue;
            if (auto *constInt = dyn_cast<ConstantInt>(indexValue)) {
              auto exactIndex = constInt->getSExtValue();
              indexValAt.push_back(exactIndex);
            }
          }

          // errs() << "\ndebug1";

          // 1)
          for(auto &destinationGepMapEach: gepMapDestination){
            string baseAddrDestinationEach = destinationGepMapEach.first;
            auto &gepIndexSetDestinationEach = destinationGepMapEach.second;
            set<vector<int>> newSet;

            if(gepIndexSetDestinationEach.empty()){
              // errs() << "\ndebug2";
              newSet.insert(indexValAt);
            } else{
              // errs() << "\ndebug3";
              for(auto gepIndexDestinationEach: gepIndexSetDestinationEach){
                // errs() << "\ndebug4";
                for(int i=0; i<indexValAt.size(); i++){
                  // errs() << "\ndebug5";
                  auto exactIndex = indexValAt[i];
                  if(exactIndex != 0) {isAllZero[baseAddrDestinationEach]=false;}
                  
                  if(gepIndexDestinationEach.size() > i){
                    gepIndexDestinationEach[i] = gepIndexDestinationEach[i] + exactIndex;
                  } else{
                    gepIndexDestinationEach.push_back(exactIndex);
                  }
                  // errs() << "\ndebug6";
                }

                // errs() << "\ndebug7";

                newSet.insert(gepIndexDestinationEach);
              }
            }


            // errs() << "\nnewSet(I=" << I << "): {";
            //   for(auto setEach: newSet){
            //     errs() << "[ ";
            //     for(auto valEach: setEach){errs() << valEach << ", ";}
            //     errs() << "], ";
            //   }
            // errs() << "}\n";
            gepMapDestination[baseAddrDestinationEach] = newSet;

            // 2)
            for(auto gepVectorDestinationEach: gepMapDestination[baseAddrDestinationEach]){   
              auto gepIndexSize = gepVectorDestinationEach.size();
              string finalPointingAddr = baseAddrDestinationEach;

              //
              if(!isAllZero[baseAddrDestinationEach]){  
                for(int i=0; i<gepIndexSize; i++){
                  if(i == gepIndexSize-1 && gepVectorDestinationEach[i] == 0) {continue;}
                  finalPointingAddr += "." + to_string(gepVectorDestinationEach[i]);
                }
                
              }
              finalValueSet.insert(finalPointingAddr);

              // if the addr "finalPointingAddr" not in the stack, add it to the satck
              if(virtualStack.find(finalPointingAddr) == virtualStack.end()){
                virtualStack[finalPointingAddr] = {
                  newBBFlowDataVars.allocaRegVarsMap[sourceName].llvmPtrLvl,
                  {},
                  {}
                };
              }
            }
          }

        }

        // errs() << "gepMapDestination after: " << " {";
        // for(auto pairEach: gepMapDestination){
        //   errs() << pairEach.first << "->[";
        //   for(auto setEach: pairEach.second){
        //     for(auto valEach: setEach){errs() << valEach << ", ";}
        //   }
        //   errs() << "], ";
        // }
        // errs() << "}\n";


        allocaRegVarsMap[destinationName] = {
          allocaRegVarsMap[sourceName].llvmPtrLvl,
          "",
          false,
          true,
          srcType->isArrayTy() ? set<string>({sourcePointingAddr}) : finalValueSet,
          false,
          gepMapDestination
        };

        // errs() << "\nGEP detinationName: " << destinationName << " (" << I << ") indexValAt->";
        // for(int i=0;auto str: indexValAt){
        //   errs() << " index: " << i << " , val: " << str;
        // }
        // errs() << "newBBFlowDataVars.allocaRegVarsMap[destinationName]->";
        // printSet("", allocaRegVarsMap[destinationName].valueSet);
        

      }

    }

    // errs() << "\nBB: " << BB.getName();
    // for(auto &someMap: newBBFlowDataVars.allocaRegVarsMap){
    //   errs() << "\nptrName: " << someMap.first
    //           << ", pointsToAddr: " << someMap.second.pointingAddr
    //           << ", isAlloca: " << someMap.second.isAlloca
    //           << ", isReg: " << someMap.second.isReg
    //           << ", isPointingFunArg: " << someMap.second.isPointingFunArg
    //           << ", valueSet: {";
    //           for(auto &setVal: someMap.second.valueSet){
    //             errs() << setVal << ", ";
    //           }
    //   errs() << "}, ptrLvl: " << someMap.second.llvmPtrLvl << ", gepMap: {";
    //   for(auto pairEach: someMap.second.gepMap){
    //     errs() << pairEach.first << "->[";
    //     for(auto vectorEach: pairEach.second){
    //       for(auto valEach: vectorEach){
    //        errs() << valEach << ", "; 
    //       }
    //     }
    //     errs() << "], ";
    //   }
    //   errs() << "}\n";
    // }

    // errs() << "stack:";
    // for(auto &someMap: newBBFlowDataVars.virtualStack){
    //   errs() << "\nptsName: " << someMap.first
    //           << ", set="; 
    //           printSet("", someMap.second.valueSet);
    //   errs() << ", gepMap: {";
    //   for(auto pairEach: someMap.second.gepMap){
    //     errs() << pairEach.first << "->[";
    //     for(auto vectorEach: pairEach.second){
    //       for(auto valEach: vectorEach){
    //        errs() << valEach << ", "; 
    //       }
    //     }
    //     errs() << "], ";
    //   }
    //   errs() << "}\n";
    // }

    return newBBFlowDataVars;
  } 

  bool runOnFunction(Function &F) override {
    // start write your code here

    // errs() << "\n******************Function name: " << F.getName() << "*****************\n";
    map<BasicBlock*, BBFlowDataWrapper> outFlowVarsMap;
    map<string, AllocaVarAndReg> funArgs;
    map<string, StackType> virtualStackforEntryBB;
    vector<BasicBlock*> workList;
    bool isEntryBBProcessed = false;
    unsigned lastArgStackptrLvl = 1;

    //
    {  
      for(Argument &Arg: F.args()){
        if(Arg.getType()->isPointerTy()) {
          unsigned ptrLvl = getPointerLevel(Arg.getType());
          string argName = Arg.getNameOrAsOperand();
          string argBaseAddrName = "argAddr.ptrLvl";
          // errs() << "\nArg: " << argName << ", ptrLvl: " << ptrLvl << ", lastArgStackptrLvl: " << lastArgStackptrLvl;
          if(ptrLvl > 0){
            string addHoldedByReg = createPointerLocInStackForArg(ptrLvl, lastArgStackptrLvl, virtualStackforEntryBB, argName, argBaseAddrName);
            funArgs[argName] = {
              ptrLvl, 
              "",
              false,
              true,
              {addHoldedByReg},
              true,
              {}
            };
          }
        }
      }
    }

    //
    for(BasicBlock &BB: F){
      workList.push_back(&BB);
      if(BB.getName() == "entry") {outFlowVarsMap[&BB].allocaRegVarsMap = funArgs; continue;}
      outFlowVarsMap[&BB] =  {};
    }

    reverse(workList.begin(), workList.end());

    //
    while(!workList.empty()){
      // errs() << "worklist processing\n";
      //
      BasicBlock &currBB = *(workList.back());
      workList.pop_back();
      BBFlowDataWrapper currBBInFlowVars;
      BBFlowDataWrapper currBBOutFlowVars = getBBFlowDataFromMap(outFlowVarsMap, &currBB);

      // Collect inmap of curr BB
      {  
        vector<BasicBlock*> BBPredecessorsList;
        if(!currBB.hasNPredecessorsOrMore(1)) {BBPredecessorsList.push_back(nullptr);}
        for(BasicBlock *predecessorBB: predecessors(&currBB)){
          BBPredecessorsList.push_back(predecessorBB);
        }

        // errs() << "BB name and predecessor list size: " << currBB.getName() 
        // << ", " << BBPredecessorsList.size() << "\n";

        while(!BBPredecessorsList.empty()){
          BasicBlock *predecessorBB = BBPredecessorsList.back();
          BBPredecessorsList.pop_back();
          auto predecessorOutFlowMap = getBBFlowDataFromMap(outFlowVarsMap, predecessorBB);

          if(!isEntryBBProcessed && currBB.getName() == "entry") {
            predecessorOutFlowMap.allocaRegVarsMap = funArgs;
            predecessorOutFlowMap.virtualStack = virtualStackforEntryBB;
            isEntryBBProcessed=true;
          }

          currBBInFlowVars = unionOfBBFlowData(currBBInFlowVars, predecessorOutFlowMap);
        }
      }

      // transform
      BBFlowDataWrapper newOutFlowVars = transform(currBB, currBBInFlowVars);
      // errs() << "\nnewOutFlowVars != currBBOutVars: " << (newOutFlowVars != currBBOutFlowVars);
      if(newOutFlowVars != currBBOutFlowVars){
        outFlowVarsMap[&currBB] = newOutFlowVars;
        for(BasicBlock *successorBB: successors(&currBB)){
          workList.push_back(successorBB);
        }
      }


    }

    // print
    map<string, set<string>> finalPTA;
    BBFlowDataWrapper outFlowVarsExit;
    vector<string> varInProgramOrder;
    for(Argument &Arg: F.args()){
      varInProgramOrder.push_back(Arg.getNameOrAsOperand());
    }
    for (auto &BB : F) {

      //
      for(auto &I: BB){
        string varName;
        if(auto *allocaIns = dyn_cast<AllocaInst>(&I)){
          varName = allocaIns->getName().str();
        }
        if(!varName.empty()){varInProgramOrder.push_back(varName);}
      }

      //
      if (succ_empty(&BB)) {
          outFlowVarsExit = unionOfBBFlowData(outFlowVarsExit, getBBFlowDataFromMap(outFlowVarsMap, &BB));
          // finalPTA = getAliasInfo(getBBFlowDataFromMap(outFlowVarsMap, &BB));
      }
    }
    finalPTA = getAliasInfo(outFlowVarsExit);
    

    string text = "Function: " + F.getName().str();
    int n = varInProgramOrder.size();
    for(int index=0; string varName: varInProgramOrder){
      if(finalPTA.find(varName) != finalPTA.end()){
        // if(index != n-1) {text += "\n";}
        text += "\n" + extratPTAValueForLog(finalPTA, varName);
      }
      index++;
    }
    // for(int index = 0; auto mapPair: finalPTA){
    //   text += extratPTAValueForLog(finalPTA, mapPair.first);
    //   if(index != n-1) {text += "\n";} index++;
    // }

    logOutput("output.txt", text, !writternOnce);
    writternOnce = true;


    // end write your code here
    return false;
  }
}; // end of struct alias_c
}  // end of anonymous namespace

char alias_c::ID = 0;
static RegisterPass<alias_c> X("alias_lib_given", "Alias Analysis Pass for Assignment",
                             false /* Only looks at CFG */,
                             false /* Analysis Pass */);



/*

OPT CMD: opt -load ./your_plugin.so -alias_lib_given < input.ll > /dev/null

=> -load ./your_plugin.so: Tells opt to load your compiled library.

=> -alias_lib_given: This is the specific string you defined. It tells the tool, "Run the logic inside the alias_c class on this file."

*/