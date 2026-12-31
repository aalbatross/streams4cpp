// The same tasks as for loops, with C++20 ranges and with streams4cpp, each on one thread and on several threads.
// Loops and ranges need threads started by hand, streams4cpp has parallel().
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
#if __has_include(<ranges>)
#include <ranges>
#include <span>
#endif
#if defined(__cpp_lib_ranges) && __cpp_lib_ranges >= 201911L && defined(__cpp_lib_span)
#define HAS_RANGES 1
#endif

using namespace aalbatross::utils::streams;
using Data = std::vector<int>;
using Averages = std::unordered_map<int, double>;

namespace {
/// Stands for a function that takes a while: 10 to 100 milliseconds for 1 million calls, depending on the machine.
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
double loopParallelSum(const Data &data, size_t threads) {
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
double streamSum(const Data &data, size_t) { return streamOf(data).map(slow).sum(); }
double streamParallelSum(const Data &data, size_t threads) { return streamOf(data).parallel(threads).map(slow).sum(); }
// the same with a lambda: the name of a function is passed as a pointer, which compilers often cannot look into
constexpr auto slowLambda = [](int x) { return slow(x); };
double streamSumLambda(const Data &data, size_t) { return streamOf(data).map(slowLambda).sum(); }
double streamParallelSumLambda(const Data &data, size_t threads) { return streamOf(data).parallel(threads).map(slowLambda).sum(); }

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
std::vector<double> loopParallelVector(const Data &data, size_t threads) {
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
std::vector<double> streamVector(const Data &data, size_t) { return streamOf(data).map(slow).filter(isLarge).toVector(); }
std::vector<double> streamParallelVector(const Data &data, size_t threads) { return streamOf(data).parallel(threads).map(slow).filter(isLarge).toVector(); }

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
Averages loopParallelGroups(const Data &data, size_t threads) {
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
Averages streamGroups(const Data &data, size_t) { return streamOf(data).collect(Collectors::groupingBy<int>(lastDigit, Collectors::averaging(identity))); }
Averages streamParallelGroups(const Data &data, size_t threads) { return streamOf(data).parallel(threads).collect(Collectors::groupingBy<int>(lastDigit, Collectors::averaging(identity))); }

// cheap map, filter, map, sum
constexpr auto triple = [](int x) { return static_cast<std::int64_t>(x) * 3; };
constexpr auto isEven = [](std::int64_t x) { return x % 2 == 0; };
constexpr auto increment = [](std::int64_t x) { return x + 1; };
std::int64_t loopChain(const Data &data, size_t) {
  std::int64_t sum = 0;
  for (int element : data) {
    const std::int64_t tripled = triple(element);
    if (isEven(tripled)) {
      sum += increment(tripled);
    }
  }
  return sum;
}
std::int64_t loopParallelChain(const Data &data, size_t threads) {
  std::vector<std::int64_t> sums(threads);
  onThreads(threads, data.size(), [&](size_t index, size_t first, size_t last) {
    std::int64_t sum = 0;
    for (size_t i = first; i < last; i++) {
      const std::int64_t tripled = triple(data[i]);
      if (isEven(tripled)) {
        sum += increment(tripled);
      }
    }
    sums[index] = sum;
  });
  return std::accumulate(sums.begin(), sums.end(), std::int64_t{0});
}
std::int64_t streamChain(const Data &data, size_t) { return streamOf(data).map(triple).filter(isEven).map(increment).sum(); }
std::int64_t streamParallelChain(const Data &data, size_t threads) { return streamOf(data).parallel(threads).map(triple).filter(isEven).map(increment).sum(); }

#ifdef HAS_RANGES
double rangesSum(const Data &data, size_t) {
  double sum = 0;
  for (double element : data | std::views::transform(slow)) {
    sum += element;
  }
  return sum;
}
double rangesParallelSum(const Data &data, size_t threads) {
  std::vector<double> sums(threads);
  onThreads(threads, data.size(), [&](size_t index, size_t first, size_t last) {
    double sum = 0;
    for (double element : std::span(data).subspan(first, last - first) | std::views::transform(slow)) {
      sum += element;
    }
    sums[index] = sum;
  });
  return std::accumulate(sums.begin(), sums.end(), 0.0);
}
std::vector<double> rangesVector(const Data &data, size_t) {
  std::vector<double> result;
  std::ranges::copy(data | std::views::transform(slow) | std::views::filter(isLarge), std::back_inserter(result));
  return result;
}
std::vector<double> rangesParallelVector(const Data &data, size_t threads) {
  std::vector<std::vector<double>> parts(threads);
  onThreads(threads, data.size(), [&](size_t index, size_t first, size_t last) {
    std::vector<double> part;
    std::ranges::copy(std::span(data).subspan(first, last - first) | std::views::transform(slow) | std::views::filter(isLarge), std::back_inserter(part));
    parts[index] = std::move(part);
  });
  std::vector<double> result;
  for (const auto &part : parts) {
    result.insert(result.end(), part.begin(), part.end());
  }
  return result;
}
std::int64_t rangesChain(const Data &data, size_t) {
  std::int64_t sum = 0;
  for (std::int64_t element : data | std::views::transform(triple) | std::views::filter(isEven) | std::views::transform(increment)) {
    sum += element;
  }
  return sum;
}
std::int64_t rangesParallelChain(const Data &data, size_t threads) {
  std::vector<std::int64_t> sums(threads);
  onThreads(threads, data.size(), [&](size_t index, size_t first, size_t last) {
    std::int64_t sum = 0;
    for (std::int64_t element : std::span(data).subspan(first, last - first) | std::views::transform(triple) | std::views::filter(isEven) | std::views::transform(increment)) {
      sum += element;
    }
    sums[index] = sum;
  });
  return std::accumulate(sums.begin(), sums.end(), std::int64_t{0});
}
#endif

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
  benchmark->Args({1000000, 1})->ArgNames({"elements", "threads"})->UseRealTime()->Unit(benchmark::kMillisecond);
}
void severalThreads(benchmark::internal::Benchmark *benchmark) {
  benchmark->Args({1000000, 8})->Args({1000000, static_cast<std::int64_t>(ThreadPool::hardwareThreads())});
  benchmark->ArgNames({"elements", "threads"})->UseRealTime()->Unit(benchmark::kMillisecond);
}
/// Little work, where starting threads takes a large part of the time.
template<int THREADS>
void fewElements(benchmark::internal::Benchmark *benchmark) {
  benchmark->Args({10000, THREADS})->ArgNames({"elements", "threads"})->UseRealTime()->Unit(benchmark::kMicrosecond);
}
}// namespace

// clang-format off: name/style becomes the name of the benchmark, including any spaces
#define COMPARE(style, task, name)                                                               \
  BENCHMARK_CAPTURE(run, name/style, style##task)->Apply(oneThread);                             \
  BENCHMARK_CAPTURE(run, name/style-parallel, style##Parallel##task)->Apply(severalThreads);     \
  BENCHMARK_CAPTURE(run, name/style, style##task)->Apply(fewElements<1>);                        \
  BENCHMARK_CAPTURE(run, name/style-parallel, style##Parallel##task)->Apply(fewElements<8>)
// clang-format on

COMPARE(loop, Chain, chain);
COMPARE(stream, Chain, chain);
COMPARE(loop, Sum, sum);
COMPARE(stream, Sum, sum);
COMPARE(stream, SumLambda, sum_lambda);
COMPARE(loop, Vector, vector);
COMPARE(stream, Vector, vector);
COMPARE(loop, Groups, groups);
COMPARE(stream, Groups, groups);
#ifdef HAS_RANGES
COMPARE(ranges, Chain, chain);
COMPARE(ranges, Sum, sum);
COMPARE(ranges, Vector, vector);
#endif
