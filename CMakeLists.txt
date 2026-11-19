cmake_minimum_required(VERSION 3.10)
project(DivZeroAnalysis)

find_package(LLVM 14 REQUIRED CONFIG)
list(APPEND CMAKE_MODULE_PATH "${LLVM_CMAKE_DIR}")
include(HandleLLVMOptions)
include(AddLLVM)

message(STATUS "Found LLVM ${LLVM_PACKAGE_VERSION}")

option(USE_REFERENCE "Build with reference solution" OFF)

add_definitions(${LLVM_DEFINITIONS})
include_directories(${LLVM_INCLUDE_DIRS} include)
link_directories(${LLVM_LIBRARY_DIRS} ${CMAKE_CURRENT_BINARY_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/reference)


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

else (USE_REFERENCE)
  add_llvm_library(DivZeroPass MODULE # for creating libHiddenAnalysis.a: 1) change MODULE to OBJECT; 2) change DivZeroPass to HiddenAnalysis.
  src/DivZeroAnalysis.cpp
  src/Transfer.cpp
  src/ChaoticIteration.cpp
  src/Domain.cpp
  src/Utils.cpp
  )
endif (USE_REFERENCE)
# Shared interval domain
add_library(IntervalDomain STATIC src/Interval.cpp)

target_include_directories(
    IntervalDomain PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)

target_compile_features(IntervalDomain PUBLIC cxx_std_17)

set_target_properties(
    IntervalDomain PROPERTIES
    POSITION_INDEPENDENT_CODE ON
)

# CFG state unit test
add_executable(cfg_state_test
    tests/cfg_state_test.cpp
    src/IntervalCFG.cpp
)

target_compile_features(cfg_state_test PRIVATE cxx_std_17)

target_link_libraries(cfg_state_test PRIVATE
    IntervalDomain
    LLVMCore
    LLVMSupport
)

enable_testing()
add_test(NAME cfg_state COMMAND cfg_state_test)

# CFG worklist test
add_executable(cfg_worklist_test
    tests/cfg_worklist_test.cpp
    src/IntervalCFG.cpp
)

target_compile_features(cfg_worklist_test PRIVATE cxx_std_17)

target_link_libraries(cfg_worklist_test PRIVATE
    IntervalDomain
    LLVMCore
    LLVMAsmParser
    LLVMSupport
)

add_test(NAME cfg_worklist COMMAND cfg_worklist_test)
