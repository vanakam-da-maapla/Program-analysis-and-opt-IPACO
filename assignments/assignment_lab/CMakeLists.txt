cmake_minimum_required(VERSION 3.20)
project(MyPassProject)

# 1. Find the installed LLVM package
find_package(LLVM REQUIRED CONFIG)

# 2. Add LLVM's CMake modules to the path so we can use 'add_llvm_pass_plugin'
list(APPEND CMAKE_MODULE_PATH "${LLVM_CMAKE_DIR}")
include(AddLLVM)

# 3. Standard LLVM definitions and include directories
add_definitions(${LLVM_DEFINITIONS})
include_directories(${LLVM_INCLUDE_DIRS})

# 4. Link against the necessary C++ standard (LLVM usually requires C++17 or 20)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# 5. Define the pass plugin
# USE THIS INSTEAD of add_llvm_pass_plugin -> which is used for New PassManager(LLVM 16+)
# 'MODULE' is critical for dynamic loading via opt -load
add_llvm_library(SyncCostProfiler MODULE
    templete.cpp

  DEPENDS
  intrinsics_gen
  PLUGIN_TOOL
  opt
)

target_link_libraries(SyncCostProfiler PRIVATE ${llvm_libs})


# This prevents CMake from adding a 'lib' prefix (e.g., making it libConstPropPass.so)
# ensuring the name matches your run.sh script exactly.
set_target_properties(SyncCostProfiler PROPERTIES PREFIX "")
