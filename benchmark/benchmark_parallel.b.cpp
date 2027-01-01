#include "aalbatross/utils/streams/collectors.h"
#include "aalbatross/utils/streams/stream.h"
#include "aalbatross/utils/streams/threadpool.h"

#include <benchmark/benchmark.h>
#include <cmath>
#include <cstdint>
#include <numeric>
#include <string>
#include <vector>

using aalbatross::utils::streams::Collectors;
using aalbatross::utils::streams::Stream;
using aalbatross::utils::streams::ThreadPool;

namespace {
/// Stands for a function that takes a while: 10 to 100 milliseconds for 1 million calls, depending on the machine.
double slow(int x) {
  double result = x;
  for (int i = 0; i < 20; i++) {
    result = std::sqrt(result + i);
  }
  return result;
}

const auto slowSum = [](auto stream) { return stream.map(slow).sum(); };
const auto slowVector = [](auto stream) { return stream.map(slow).filter([](double x) { return x > 1; }).toVector(); };
const auto cheapSum = [](auto stream) { return stream.map([](int x) { return static_cast<std::int64_t>(x) * 3; }).filter([](std::int64_t x) { return x % 2 == 0; }).sum(); };
const auto strings = [](auto stream) { return stream.map([](int x) { return std::to_string(x); }).toVector(); };
const auto findLate = [](auto stream) { return stream.map(slow).find([last = slow(900000)](double x) { return x >= last; }); };

const auto collectAverage = [](auto stream) { return stream.collect(Collectors::averaging([](int x) { return x; })); };
const auto collectSlowSum = [](auto stream) { return stream.collect(Collectors::summingDouble(slow)); };
const auto collectJoined = [](auto stream) { return stream.map([](int x) { return std::to_string(x); }).collect(Collectors::joining(",")); };
const auto collectSet = [](auto stream) { return stream.map([](int x) { return x % 1000; }).collect(Collectors::toSet<int>()); };
const auto collectLargeSet = [](auto stream) { return stream.map([](int x) { return static_cast<int>(x * std::int64_t{7919} % 100000); }).collect(Collectors::toSet<int>()); };
const auto collectFewGroups = [](auto stream) { return stream.collect(Collectors::groupingBy<int>([](int x) { return x % 10; }, Collectors::averaging([](int x) { return x; }))); };
const auto collectGroupsOfElements = [](auto stream) { return stream.collect(Collectors::groupingBy<int>([](int x) { return x % 10; })); };
const auto collectManyGroups = [](auto stream) { return stream.collect(Collectors::groupingBy<int>([](int x) { return x; }, Collectors::averaging([](int x) { return x; }))); };

/// Puts the numbers 1 to 1,000,000 out of order.
int mixed(int x) { return static_cast<int>(x * std::int64_t{7919} % 1000003); }
const auto sortNumbers = [](auto stream) { return stream.map([](int x) { return mixed(x); }).sorted().toVector(); };
const auto distinctNumbers = [](auto stream) { return stream.map([](int x) { return mixed(x) % 100000; }).distinct().toVector(); };

/// Arguments: number of elements, threads. 0 threads leaves out the call to parallel().
template<typename Operation>
void run(benchmark::State &state, const Operation &operation) {
  std::vector<int> input(state.range(0));
  std::iota(input.begin(), input.end(), 1);
  const auto threads = static_cast<std::size_t>(state.range(1));
  for (auto _ : state) {
    auto stream = Stream<int>(input.begin(), input.end());
    auto result = operation(threads == 0 ? stream : stream.parallel(threads));
    benchmark::DoNotOptimize(result);
  }
  state.SetItemsProcessed(static_cast<std::int64_t>(state.iterations()) * state.range(0));
}

void threadCounts(benchmark::internal::Benchmark *benchmark) {
  const auto all = static_cast<std::int64_t>(ThreadPool::hardwareThreads());
  for (const std::int64_t threads : {std::int64_t{0}, std::int64_t{2}, std::int64_t{4}, std::int64_t{8}, all}) {
    benchmark->Args({1000000, threads});
  }
  benchmark->ArgNames({"elements", "threads"})->UseRealTime()->Unit(benchmark::kMillisecond);
}

/// Where starting to use threads pays off.
void sizes(benchmark::internal::Benchmark *benchmark) {
  for (const std::int64_t elements : {100, 1000, 10000, 100000}) {
    benchmark->Args({elements, 0})->Args({elements, 4});
  }
  benchmark->ArgNames({"elements", "threads"})->UseRealTime()->Unit(benchmark::kMicrosecond);
}
}// namespace

BENCHMARK_CAPTURE(run, slow_sum, slowSum)->Apply(threadCounts);
BENCHMARK_CAPTURE(run, slow_vector, slowVector)->Apply(threadCounts);
BENCHMARK_CAPTURE(run, strings, strings)->Apply(threadCounts);
BENCHMARK_CAPTURE(run, find_at_90_percent, findLate)->Apply(threadCounts);
BENCHMARK_CAPTURE(run, cheap_sum, cheapSum)->Apply(threadCounts);
BENCHMARK_CAPTURE(run, collect_average, collectAverage)->Apply(threadCounts);
BENCHMARK_CAPTURE(run, collect_slow_sum, collectSlowSum)->Apply(threadCounts);
BENCHMARK_CAPTURE(run, collect_joined, collectJoined)->Apply(threadCounts);
BENCHMARK_CAPTURE(run, collect_set, collectSet)->Apply(threadCounts);
BENCHMARK_CAPTURE(run, collect_large_set, collectLargeSet)->Apply(threadCounts);
BENCHMARK_CAPTURE(run, collect_10_groups, collectFewGroups)->Apply(threadCounts);
BENCHMARK_CAPTURE(run, collect_10_groups_of_elements, collectGroupsOfElements)->Apply(threadCounts);
BENCHMARK_CAPTURE(run, collect_1M_groups, collectManyGroups)->Apply(threadCounts);
BENCHMARK_CAPTURE(run, sorted, sortNumbers)->Apply(threadCounts);
BENCHMARK_CAPTURE(run, distinct, distinctNumbers)->Apply(threadCounts);
BENCHMARK_CAPTURE(run, slow_sum_sizes, slowSum)->Apply(sizes);
BENCHMARK_CAPTURE(run, cheap_sum_sizes, cheapSum)->Apply(sizes);
