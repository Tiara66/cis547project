
cmake_minimum_required(VERSION 3.13)
project(ArrayBounds LANGUAGES C CXX)

find_package(LLVM 14 REQUIRED CONFIG)
list(APPEND CMAKE_MODULE_PATH "${LLVM_CMAKE_DIR}")
include(HandleLLVMOptions)
include(AddLLVM)

message(STATUS "Found LLVM ${LLVM_PACKAGE_VERSION}")

option(USE_REFERENCE "Build with reference solution" OFF)

add_definitions(${LLVM_DEFINITIONS})
include_directories(${LLVM_INCLUDE_DIRS} include)

link_directories(
  ${LLVM_LIBRARY_DIRS}
  ${CMAKE_CURRENT_BINARY_DIR}
  ${CMAKE_CURRENT_SOURCE_DIR}/reference
)

# --------------------------------------------------
# Original Lab 6 analyzer (Liulu)
# --------------------------------------------------

if(USE_REFERENCE)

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
# Shared interval transfer functions (Liulu + Yini)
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
# Integrated analyzer (Yini + Tianyun)
# --------------------------------------------------

add_llvm_library(ArrayBoundsPass MODULE
  src/ArrayBounds.cpp
  src/ArrayRangeAdapter.cpp
  src/IntervalCFG.cpp
  src/Register.cpp
  src/OverflowPass.cpp
  src/StraightLineRanges.cpp
)

target_compile_features(ArrayBoundsPass PRIVATE cxx_std_17)

target_link_libraries(ArrayBoundsPass PRIVATE
  IntervalTransfer
)

# --------------------------------------------------
# Tests (Liulu + Yini)
# --------------------------------------------------

include(CTest)

if(BUILD_TESTING)

  # Yini's interval domain test
  add_executable(interval_domain_test
    tests/interval/interval_domain_test.cpp
  )

  target_compile_features(interval_domain_test PRIVATE cxx_std_17)

  target_link_libraries(interval_domain_test PRIVATE
    IntervalDomain
  )

  add_test(NAME interval_domain COMMAND interval_domain_test)

  # Liulu's CFG state test
  add_executable(cfg_state_test
    tests/cfg/cfg_state_test.cpp
    src/IntervalCFG.cpp
  )

  target_compile_features(cfg_state_test PRIVATE cxx_std_17)

  target_link_libraries(cfg_state_test PRIVATE
    IntervalTransfer
    LLVMCore
    LLVMSupport
  )

  add_test(NAME cfg_state COMMAND cfg_state_test)

  # Liulu's CFG worklist test
  add_executable(cfg_worklist_test
    tests/cfg/cfg_worklist_test.cpp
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

  # Liulu's CFG widening test
  #[[
  add_executable(cfg_widening_test
    tests/cfg/widening/cfg_widening_test.cpp
    src/IntervalCFG.cpp
  )

  target_compile_features(cfg_widening_test PRIVATE cxx_std_17)

  target_link_libraries(cfg_widening_test PRIVATE
    IntervalTransfer
    LLVMCore
    LLVMAsmParser
    LLVMSupport
  )

  add_test(
    NAME cfg_widening
    COMMAND cfg_widening_test
      ${CMAKE_CURRENT_SOURCE_DIR}/tests/cfg/widening
  )

  set_tests_properties(cfg_widening PROPERTIES TIMEOUT 10)
  ]]

  # Liulu's CFG widening test with narrowing
  add_executable(cfg_widening_narrowing_test
    tests/cfg/widening/cfg_widening_narrowing_test.cpp
    src/IntervalCFG.cpp
  )

  target_compile_features(
    cfg_widening_narrowing_test PRIVATE cxx_std_17
  )

  target_link_libraries(cfg_widening_narrowing_test PRIVATE
    IntervalTransfer
    LLVMCore
    LLVMAsmParser
    LLVMSupport
  )

  add_test(
    NAME cfg_widening_narrowing
    COMMAND cfg_widening_narrowing_test
      ${CMAKE_CURRENT_SOURCE_DIR}/tests/cfg/widening
  )

  set_tests_properties(
    cfg_widening_narrowing PROPERTIES TIMEOUT 10
  )

  # Liulu's CFG branch refinement test
  add_executable(cfg_branch_refinement_test
    tests/cfg/branch_refinement/cfg_branch_refinement_test.cpp
    src/IntervalCFG.cpp
  )

  target_compile_features(
    cfg_branch_refinement_test PRIVATE cxx_std_17
  )

  target_link_libraries(cfg_branch_refinement_test PRIVATE
    IntervalTransfer
    LLVMCore
    LLVMAsmParser
    LLVMSupport
  )

  add_test(
    NAME cfg_branch_refinement
    COMMAND cfg_branch_refinement_test
      ${CMAKE_CURRENT_SOURCE_DIR}/tests/cfg/branch_refinement/branch_cases.ll
  )

  set_tests_properties(
    cfg_branch_refinement PROPERTIES TIMEOUT 10
  )

  # Liulu's CFG narrowing test
  add_executable(cfg_narrowing_test
    tests/cfg/narrowing/cfg_narrowing_test.cpp
    src/IntervalCFG.cpp
  )

  target_compile_features(
    cfg_narrowing_test PRIVATE cxx_std_17
  )

  target_link_libraries(cfg_narrowing_test PRIVATE
    IntervalTransfer
    LLVMCore
    LLVMAsmParser
    LLVMSupport
  )

  add_test(
    NAME cfg_narrowing
    COMMAND cfg_narrowing_test
      ${CMAKE_CURRENT_SOURCE_DIR}/tests/cfg/narrowing/narrowing_cases.ll
  )

  set_tests_properties(
    cfg_narrowing PROPERTIES TIMEOUT 10
  )

endif()
