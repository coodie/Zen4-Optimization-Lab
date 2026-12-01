cmake_minimum_required(VERSION 3.20)
project(Zen4-Optimization-Lab LANGUAGES CXX)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

if(NOT CMAKE_CXX_COMPILER_ID MATCHES "Clang")
  message(WARNING "Zen4-Optimization-Lab uses Clang/LLVM flags (-Rpass, -mllvm). Configure with -DCMAKE_CXX_COMPILER=clang++.")
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

option(EMIT_INTEL_ASM "Emit Intel syntax assembly instead of AT&T" OFF)
set(ASM_OUTPUT_DIR "${CMAKE_BINARY_DIR}/asm")

include(FetchContent)
FetchContent_Declare(
  googlebenchmark
  GIT_REPOSITORY https://github.com/google/benchmark.git
  GIT_TAG v1.9.1
)
set(BENCHMARK_ENABLE_TESTING OFF CACHE BOOL "" FORCE)
set(BENCHMARK_ENABLE_WERROR OFF CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(googlebenchmark)

# Clang 23+ flags __COUNTER__ in google/benchmark v1.9.1 under -pedantic-errors
if(CMAKE_CXX_COMPILER_ID MATCHES "Clang")
  target_compile_options(benchmark PRIVATE -Wno-c2y-extensions)
  if(TARGET benchmark_main)
    target_compile_options(benchmark_main PRIVATE -Wno-c2y-extensions)
  endif()
endif()

set(ALL_ASM_FILES "")

function(add_kernel_benchmark target_name source_file)
  set(extra_flags ${ARGN})
  set(codegen_flags -O3 -march=znver4 -gline-tables-only ${extra_flags})
  set(remark_flags
    -Rpass=loop-vectorize
    -Rpass-missed=loop-vectorize
    -Rpass-analysis=loop-vectorize
  )

  add_executable(${target_name} ${source_file})
  target_compile_options(${target_name} PRIVATE ${codegen_flags} ${remark_flags})
  target_link_libraries(${target_name} PRIVATE benchmark::benchmark)

  set(asm_file "${ASM_OUTPUT_DIR}/${target_name}.s")
  set(asm_syntax_flag "")
  if(EMIT_INTEL_ASM)
    set(asm_syntax_flag -masm=intel)
  endif()

  set(bench_inc "$<FILTER:$<TARGET_PROPERTY:benchmark::benchmark,INTERFACE_INCLUDE_DIRECTORIES>,EXCLUDE,^$>")

  add_custom_command(
    OUTPUT "${asm_file}"
    COMMAND "${CMAKE_COMMAND}" -E make_directory "${ASM_OUTPUT_DIR}"
    COMMAND "${CMAKE_CXX_COMPILER}"
      -std=c++${CMAKE_CXX_STANDARD}
      -DNDEBUG
      ${codegen_flags}
      -S -fverbose-asm ${asm_syntax_flag}
      "$<$<BOOL:${bench_inc}>:-I$<JOIN:${bench_inc},;-I>>"
      -o "${asm_file}"
      "${CMAKE_CURRENT_SOURCE_DIR}/${source_file}"
    DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/${source_file}"
    COMMAND_EXPAND_LISTS
    COMMENT "Generating assembly ${target_name}.s"
    VERBATIM
  )

  add_custom_target(${target_name}_asm DEPENDS "${asm_file}")
  list(APPEND ALL_ASM_FILES "${asm_file}")
  set(ALL_ASM_FILES "${ALL_ASM_FILES}" PARENT_SCOPE)
endfunction()

# Kernel 1: AoS -> SoA extraction (stride-5 struct, ZMM 512-bit vs YMM 256-bit)
add_kernel_benchmark(bench_k1_zmm512 kernels/01_aos_to_soa.cpp)
add_kernel_benchmark(bench_k1_ymm256 kernels/01_aos_to_soa.cpp -mprefer-vector-width=256)

# Kernel 2: Dot product — FP latency chains vs multi-accumulator SIMD
# Strict IEEE-754 (scalar FMA latency bound)
add_kernel_benchmark(bench_k2_strict kernels/02_dot_product.cpp)
# Fast-math with single vector accumulator (vectorized, still FMA latency bound)
add_kernel_benchmark(bench_k2_simd_1acc kernels/02_dot_product.cpp -ffast-math -mllvm -force-vector-interleave=1)
# Fast-math default (multi-accumulator SIMD, hides FMA latency -> L1D/FMA throughput bound)
add_kernel_benchmark(bench_k2_simd_fast kernels/02_dot_product.cpp -ffast-math)

# Umbrella target to generate .s assembly for all benchmark variants
add_custom_target(asm ALL DEPENDS ${ALL_ASM_FILES})
