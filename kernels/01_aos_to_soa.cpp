#include <benchmark/benchmark.h>
#include <cstddef>
#include <vector>

// 20-byte struct (stride = 5 floats): bypasses X86InterleavedAccess lowering
struct Vertex {
  float x, y, z, u, v;
};

__attribute__((noinline)) void extract_aos_to_soa(
    const Vertex* __restrict__ src,
    float* __restrict__ out_x,
    float* __restrict__ out_y,
    float* __restrict__ out_z,
    std::size_t n) {
  asm volatile("# LLVM-MCA-BEGIN aos_to_soa_hot" ::: "memory");
  for (std::size_t i = 0; i < n; ++i) {
    out_x[i] = src[i].x;
    out_y[i] = src[i].y;
    out_z[i] = src[i].z;
  }
  asm volatile("# LLVM-MCA-END aos_to_soa_hot" ::: "memory");
}

static void BM_AoS_to_SoA(benchmark::State& state) {
  const std::size_t n = static_cast<std::size_t>(state.range(0));
  std::vector<Vertex> src(n, {1.0f, 2.0f, 3.0f});
  std::vector<float> out_x(n), out_y(n), out_z(n);

  for (auto _ : state) {
    extract_aos_to_soa(src.data(), out_x.data(), out_y.data(), out_z.data(), n);
    benchmark::DoNotOptimize(out_x.data());
    benchmark::DoNotOptimize(out_y.data());
    benchmark::DoNotOptimize(out_z.data());
    benchmark::ClobberMemory();
  }

  // 3 floats read + 3 floats written per element = 24 bytes/iter
  state.SetBytesProcessed(static_cast<int64_t>(state.iterations()) *
                          static_cast<int64_t>(n) * 24);
}

// 4096 vertices = 80 KiB input (fits inside 7800X3D 1 MiB L2, spills 32 KiB L1D)
BENCHMARK(BM_AoS_to_SoA)->Arg(1024)->Arg(4096)->Arg(65536);
BENCHMARK_MAIN();
