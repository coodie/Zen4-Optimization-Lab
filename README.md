# Zen4-Optimization-Lab

Playing around with LLVM and C++ on a Ryzen 7 7800X3D with the purpose of learning how compilers optimize code.

## Build (Benchmarks + Assembly)

Requires Clang/LLVM, CMake (>= 3.20), and Ninja (or Make).

```bash
cmake -B build -G Ninja -DCMAKE_CXX_COMPILER=clang++
cmake --build build
```

This builds all benchmark binaries in `build/` and generates matching `.s` assembly files in `build/asm/` from scratch.

- Generate only assembly files: `cmake --build build --target asm` (or e.g. `--target bench_k1_zmm512_asm`)
- Emit Intel syntax assembly: configure with `-DEMIT_INTEL_ASM=ON`
- Analyze marked regions with `llvm-mca`:
  ```bash
  llvm-mca -mcpu=znver4 build/asm/bench_k1_zmm512.s
  ```

## Kernels

- `kernels/01_aos_to_soa.cpp` — Stride-5 AoS-to-SoA extraction comparing default 512-bit ZMM (`bench_k1_zmm512`) vs 256-bit YMM (`bench_k1_ymm256`).
- `kernels/02_dot_product.cpp` — Dot product comparing strict IEEE-754 (`bench_k2_strict`), single-accumulator fast-math SIMD (`bench_k2_simd_1acc`), and multi-accumulator fast-math SIMD (`bench_k2_simd_fast`).
