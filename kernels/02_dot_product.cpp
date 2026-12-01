#include <benchmark/benchmark.h>
#include <cstddef>
#include <vector>

__attribute__((noinline)) float dot_product(
    const float* __restrict__ a,
    const float* __restrict__ b,
    std::size_t n) {
  float sum = 0.0f;
  for (std::size_t i = 0; i < n; ++i) {
    sum += a[i] * b[i];
  }
  return sum;
}

static void BM_DotProduct(benchmark::State& state) {
  const std::size_t n = static_cast<std::size_t>(state.range(0));
  std::vector<float> a(n, 1.0001f);
  std::vector<float> b(n, 0.9999f);

  for (auto _ : state) {
    float res = dot_product(a.data(), b.data(), n);
    benchmark::DoNotOptimize(res);
    // benchmark::ClobberMemory();
  }

  // 2 floats read per element = 8 bytes/iter, 2 FLOPs/iter (1 mul + 1 add)
  const auto total_elems = static_cast<double>(state.iterations()) *
                           static_cast<double>(n);
  state.SetBytesProcessed(static_cast<int64_t>(total_elems) * 8);
  state.counters["GFLOP/s"] = benchmark::Counter(
      total_elems * 2.0, benchmark::Counter::kIsRate,
      benchmark::Counter::kIs1000);
}

// Working set = 8 bytes * n:
//   2048    =  16 KiB (cleanly inside 32 KiB L1D)
//   32768   = 256 KiB (cleanly inside 1 MiB L2)
//   1048576 =   8 MiB (cleanly inside 96 MiB L3)
BENCHMARK(BM_DotProduct)->Arg(2048)->Arg(32768)->Arg(1048576);
BENCHMARK_MAIN();
