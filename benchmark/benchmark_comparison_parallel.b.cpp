// The same tasks with several threads: started by hand, with OpenMP where the compiler supports it, and with parallel().
#include <aalbatross/utils/streams/collectors.h>
#include <aalbatross/utils/streams/stream.h>
#include <aalbatross/utils/streams/threadpool.h>
#include <algorithm>
#include <benchmark/benchmark.h>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <numeric>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

using namespace aalbatross::utils::streams;
using Data = std::vector<int>;
using Averages = std::unordered_map<int, double>;

namespace {
/// Stands for a function that takes a while: 10 to 100 nanoseconds, depending on the machine.
double slow(int x) {
  double result = x;
  for (int i = 0; i < 20; i++) {
    result = std::sqrt(result + i);
  }
  return result * (x % 100);
}
/// Keeps about half of the results of the slow function.
constexpr auto isLarge = [](double x) { return x > 240; };
constexpr auto lastDigit = [](int x) { return x % 10; };
constexpr auto identity = [](int x) { return x; };

auto streamOf(const Data &data) { return Stream<int>(data.begin(), data.end()); }

/// Calls a function with the index, the first and the last position of every thread's part. It must not throw.
template<typename Work>
void onThreads(size_t threads, size_t size, const Work &work) {
  std::vector<std::thread> running;
  for (size_t i = 0; i < threads; i++) {
    running.emplace_back([&work, i, first = size * i / threads, last = size * (i + 1) / threads] { work(i, first, last); });
  }
  for (auto &thread : running) {
    thread.join();
  }
}

// slow map, sum
double loopSum(const Data &data, size_t) {
  double sum = 0;
  for (int element : data) {
    sum += slow(element);
  }
  return sum;
}
double threadsSum(const Data &data, size_t threads) {
  std::vector<double> sums(threads);
  onThreads(threads, data.size(), [&](size_t index, size_t first, size_t last) {
    double sum = 0;// writing to the vector for every element would slow down the other threads
    for (size_t i = first; i < last; i++) {
      sum += slow(data[i]);
    }
    sums[index] = sum;
  });
  return std::accumulate(sums.begin(), sums.end(), 0.0);
}
double streamSum(const Data &data, size_t threads) { return streamOf(data).parallel(threads).map(slow).sum(); }
#ifdef _OPENMP
double openmpSum(const Data &data, size_t threads) {
  double sum = 0;
#pragma omp parallel for reduction(+ : sum) num_threads(static_cast<int>(threads))
  for (size_t i = 0; i < data.size(); i++) {
    sum += slow(data[i]);
  }
  return sum;
}
#endif

// slow map, filter, collect into a vector in the original order
std::vector<double> loopVector(const Data &data, size_t) {
  std::vector<double> result;
  for (int element : data) {
    const double mapped = slow(element);
    if (isLarge(mapped)) {
      result.push_back(mapped);
    }
  }
  return result;
}
std::vector<double> threadsVector(const Data &data, size_t threads) {
  std::vector<std::vector<double>> parts(threads);
  onThreads(threads, data.size(), [&](size_t index, size_t first, size_t last) {
    std::vector<double> part;
    for (size_t i = first; i < last; i++) {
      const double mapped = slow(data[i]);
      if (isLarge(mapped)) {
        part.push_back(mapped);
      }
    }
    parts[index] = std::move(part);
  });
  std::vector<double> result;
  for (const auto &part : parts) {
    result.insert(result.end(), part.begin(), part.end());
  }
  return result;
}
std::vector<double> streamVector(const Data &data, size_t threads) { return streamOf(data).parallel(threads).map(slow).filter(isLarge).toVector(); }

// average per key, 10 keys
struct Group {
  double sum = 0;
  size_t count = 0;
};
Averages averagesOf(const std::unordered_map<int, Group> &groups) {
  Averages result;
  for (const auto &[key, group] : groups) {
    result.emplace(key, group.sum / static_cast<double>(group.count));
  }
  return result;
}
Averages loopGroups(const Data &data, size_t) {
  std::unordered_map<int, Group> groups;
  for (int element : data) {
    auto &group = groups[lastDigit(element)];
    group.sum += element;
    ++group.count;
  }
  return averagesOf(groups);
}
Averages threadsGroups(const Data &data, size_t threads) {
  std::vector<std::unordered_map<int, Group>> parts(threads);
  onThreads(threads, data.size(), [&](size_t index, size_t first, size_t last) {
    std::unordered_map<int, Group> groups;
    for (size_t i = first; i < last; i++) {
      auto &group = groups[lastDigit(data[i])];
      group.sum += data[i];
      ++group.count;
    }
    parts[index] = std::move(groups);
  });
  std::unordered_map<int, Group> all;
  for (const auto &part : parts) {
    for (const auto &[key, group] : part) {
      all[key].sum += group.sum;
      all[key].count += group.count;
    }
  }
  return averagesOf(all);
}
Averages streamGroups(const Data &data, size_t threads) { return streamOf(data).parallel(threads).collect(Collectors::groupingBy<int>(lastDigit, Collectors::averaging(identity))); }

/// Arguments: number of elements, threads.
template<typename Task>
void run(benchmark::State &state, Task task) {
  Data data(static_cast<size_t>(state.range(0)));
  std::iota(data.begin(), data.end(), 1);
  for (auto _ : state) {
    benchmark::DoNotOptimize(data.data());
    benchmark::ClobberMemory();
    benchmark::DoNotOptimize(task(data, static_cast<size_t>(state.range(1))));
  }
  state.SetItemsProcessed(static_cast<std::int64_t>(state.iterations()) * state.range(0));
}

void oneThread(benchmark::internal::Benchmark *benchmark) {
  benchmark->Args({1000000, 1})->Args({10000, 1})->ArgNames({"elements", "threads"})->UseRealTime()->Unit(benchmark::kMicrosecond);
}
void severalThreads(benchmark::internal::Benchmark *benchmark) {
  benchmark->Args({1000000, 8})->Args({1000000, static_cast<std::int64_t>(ThreadPool::hardwareThreads())})->Args({10000, 8});
  benchmark->ArgNames({"elements", "threads"})->UseRealTime()->Unit(benchmark::kMicrosecond);
}
}// namespace

// clang-format off: name/style becomes the name of the benchmark, including any spaces
#define COMPARE_PARALLEL(task, name)                                   \
  BENCHMARK_CAPTURE(run, name/loop, loop##task)->Apply(oneThread);     \
  BENCHMARK_CAPTURE(run, name/threads, threads##task)->Apply(severalThreads); \
  BENCHMARK_CAPTURE(run, name/stream, stream##task)->Apply(severalThreads)

COMPARE_PARALLEL(Sum, sum);
#ifdef _OPENMP
BENCHMARK_CAPTURE(run, sum/openmp, openmpSum)->Apply(severalThreads);
#endif
COMPARE_PARALLEL(Vector, vector);
COMPARE_PARALLEL(Groups, groups);
// clang-format on
