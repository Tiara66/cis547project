cmake_minimum_required(VERSION 3.13)
project(DivZeroAnalysis LANGUAGES C CXX)

find_package(LLVM 14 REQUIRED CONFIG)
list(APPEND CMAKE_MODULE_PATH "${LLVM_CMAKE_DIR}")
include(HandleLLVMOptions)
include(AddLLVM)

message(STATUS "Found LLVM ${LLVM_PACKAGE_VERSION}")

option(USE_REFERENCE "Build with reference solution" OFF)

add_definitions(${LLVM_DEFINITIONS})
include_directories(${LLVM_INCLUDE_DIRS} include)
link_directories(${LLVM_LIBRARY_DIRS} ${CMAKE_CURRENT_BINARY_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/reference)

# --------------------------------------------------
# Original Lab 6 analyzer
# --------------------------------------------------

if (USE_REFERENCE)

  find_library(HiddenAnalysis libHiddenAnalysis.a)

  message(STATUS "Use reference solution")
  add_llvm_library(DivZeroPass MODULE
    src/DivZeroAnalysis.cpp
    src/Transfer.cpp
    src/Domain.cpp
    src/Utils.cpp
  )

  target_link_libraries(DivZeroPass PRIVATE HiddenAnalysis)

else()

  add_llvm_library(DivZeroPass MODULE
    src/DivZeroAnalysis.cpp
    src/Transfer.cpp
    src/ChaoticIteration.cpp
    src/Domain.cpp
    src/Utils.cpp
  )

endif()

# --------------------------------------------------
# Shared interval domain (Yini)
# --------------------------------------------------

add_library(IntervalDomain STATIC
  src/Interval.cpp
)

target_include_directories(IntervalDomain PUBLIC
  ${CMAKE_CURRENT_SOURCE_DIR}/include
)

target_compile_features(IntervalDomain PUBLIC cxx_std_17)

set_target_properties(IntervalDomain PROPERTIES
  POSITION_INDEPENDENT_CODE ON
)

# --------------------------------------------------
# Shared interval transfer functions
# --------------------------------------------------

add_library(IntervalTransfer STATIC
  src/IntervalTransfer.cpp
)

target_include_directories(IntervalTransfer PUBLIC
  ${CMAKE_CURRENT_SOURCE_DIR}/include
)

target_compile_features(IntervalTransfer PUBLIC cxx_std_17)

set_target_properties(IntervalTransfer PROPERTIES
  POSITION_INDEPENDENT_CODE ON
)

target_link_libraries(IntervalTransfer PUBLIC
  IntervalDomain
)

# --------------------------------------------------
# Straight-line interval analysis (Yini)
# Compile and link to verify refactoring
# --------------------------------------------------

add_llvm_library(IntervalRangesPass MODULE
  src/StraightLineRanges.cpp
)

target_compile_features(IntervalRangesPass PRIVATE cxx_std_17)

target_link_libraries(IntervalRangesPass PRIVATE
  IntervalTransfer
)

# --------------------------------------------------
# CFG tests (Liulu)
# --------------------------------------------------

enable_testing()

add_executable(cfg_state_test
  tests/cfg_state_test.cpp
  src/IntervalCFG.cpp
)

target_compile_features(cfg_state_test PRIVATE cxx_std_17)

target_link_libraries(cfg_state_test PRIVATE
  IntervalTransfer
  LLVMCore
  LLVMSupport
)

add_test(NAME cfg_state COMMAND cfg_state_test)

add_executable(cfg_worklist_test
  tests/cfg_worklist_test.cpp
  src/IntervalCFG.cpp
)

target_compile_features(cfg_worklist_test PRIVATE cxx_std_17)

target_link_libraries(cfg_worklist_test PRIVATE
  IntervalTransfer
  LLVMCore
  LLVMAsmParser
  LLVMSupport
)

add_test(NAME cfg_worklist COMMAND cfg_worklist_test)
