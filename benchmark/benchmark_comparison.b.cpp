// The same tasks written as for loops, with C++20 ranges and with streams4cpp.
#include <aalbatross/utils/streams/collectors.h>
#include <aalbatross/utils/streams/stream.h>
#include <aalbatross/utils/streams/ub_stream.h>
#include <algorithm>
#include <benchmark/benchmark.h>
#include <numeric>
#include <optional>
#include <random>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>
#if __has_include(<ranges>)
#include <ranges>
#endif
#if defined(__cpp_lib_ranges) && __cpp_lib_ranges >= 201911L
#define HAS_RANGES 1
#endif

using namespace aalbatross::utils::streams;
using Data = std::vector<size_t>;

namespace {
constexpr auto triple = [](size_t element) { return element * 3; };
constexpr auto isEven = [](size_t element) { return element % 2 == 0; };
constexpr auto increment = [](size_t element) { return element + 1; };
constexpr auto isSmall = [](size_t element) { return element < 500; };
constexpr auto identity = [](size_t element) { return element; };
constexpr auto toText = [](size_t element) { return std::to_string(element); };
constexpr auto hasThreeDigits = [](const std::string &element) { return element.size() == 3; };

auto streamOf(const Data &data) { return Stream<size_t>(data.begin(), data.end()); }

// map, filter, map, sum
size_t loopChainSum(const Data &data) {
  size_t sum = 0;
  for (size_t element : data) {
    const size_t tripled = triple(element);
    if (isEven(tripled)) {
      sum += increment(tripled);
    }
  }
  return sum;
}
size_t streamChainSum(const Data &data) {
  return streamOf(data).map(triple).filter(isEven).map(increment).sum();
}

// map, filter, collect into a vector
Data loopChainVector(const Data &data) {
  Data result;
  for (size_t element : data) {
    const size_t tripled = triple(element);
    if (isEven(tripled)) {
      result.push_back(tripled);
    }
  }
  return result;
}
Data streamChainVector(const Data &data) {
  return streamOf(data).map(triple).filter(isEven).toVector();
}

// count the elements matching a predicate at random
size_t loopFilterCount(const Data &data) {
  size_t count = 0;
  for (size_t element : data) {
    if (isSmall(element)) {
      ++count;
    }
  }
  return count;
}
size_t streamFilterCount(const Data &data) { return streamOf(data).filter(isSmall).count(); }

// largest element
size_t loopMax(const Data &data) {
  size_t result = data.front();
  for (size_t element : data) {
    result = std::max(result, element);
  }
  return result;
}
size_t streamMax(const Data &data) { return streamOf(data).max().value(); }

// convert to strings, filter, join
std::string loopJoin(const Data &data) {
  std::string result;
  bool first = true;
  for (size_t element : data) {
    const std::string text = toText(element);
    if (hasThreeDigits(text)) {
      if (!first) {
        result += ',';
      }
      first = false;
      result += text;
    }
  }
  return result;
}
std::string streamJoin(const Data &data) {
  return streamOf(data).map(toText).filter(hasThreeDigits).collect(Collectors::joining(","));
}

// average per key
using Averages = std::unordered_map<size_t, double>;
Averages loopGroupAverage(const Data &data) {
  std::unordered_map<size_t, std::pair<double, size_t>> groups;
  for (size_t element : data) {
    auto &[sum, count] = groups[element];
    sum += static_cast<double>(element);
    ++count;
  }
  Averages result;
  for (const auto &[key, group] : groups) {
    result.emplace(key, group.first / static_cast<double>(group.second));
  }
  return result;
}
Averages streamGroupAverage(const Data &data) {
  return streamOf(data).collect(Collectors::groupingBy<size_t>(identity, Collectors::averaging()));
}

// sum of every 10 neighbouring elements
Data loopSlidingSum(const Data &data) {
  constexpr size_t WINDOW = 10;
  Data result;
  for (size_t i = 0; i + WINDOW <= data.size(); i++) {
    size_t sum = 0;
    for (size_t j = i; j < i + WINDOW; j++) {
      sum += data[j];
    }
    result.push_back(sum);
  }
  return result;
}
Data streamSlidingSum(const Data &data) {
  return UBStream<size_t>(data.begin(), data.end())
      .sliding(10)
      .map([](const auto &window) { return std::accumulate(window.begin(), window.end(), size_t{0}); })
      .toVector();
}

#ifdef HAS_RANGES
size_t rangesChainSum(const Data &data) {
  size_t sum = 0;
  for (size_t element : data | std::views::transform(triple) | std::views::filter(isEven) | std::views::transform(increment)) {
    sum += element;
  }
  return sum;
}
Data rangesChainVector(const Data &data) {
  Data result;
  std::ranges::copy(data | std::views::transform(triple) | std::views::filter(isEven), std::back_inserter(result));
  return result;
}
size_t rangesFilterCount(const Data &data) { return static_cast<size_t>(std::ranges::count_if(data, isSmall)); }
size_t rangesMax(const Data &data) { return std::ranges::max(data); }
std::string rangesJoin(const Data &data) {
  std::string result;
  bool first = true;
  for (const std::string &text : data | std::views::transform(toText) | std::views::filter(hasThreeDigits)) {
    if (!first) {
      result += ',';
    }
    first = false;
    result += text;
  }
  return result;
}
#endif

// elements with the given number of distinct values, in the same random order on every run
Data shuffled(size_t size, size_t distinct) {
  Data data;
  for (size_t i = 0; i < size; i++) {
    data.emplace_back(i % distinct);
  }
  std::shuffle(data.begin(), data.end(), std::mt19937_64(42));
  return data;
}

template<typename Task>
void run(benchmark::State &state, Task task, size_t size, size_t distinct) {
  auto data = shuffled(size, distinct);
  for (auto _ : state) {
    // the compiler must assume that data changed, so it cannot reuse the previous result
    benchmark::DoNotOptimize(data.data());
    benchmark::ClobberMemory();
    benchmark::DoNotOptimize(task(data));
  }
  state.SetItemsProcessed(state.iterations() * size);
}
}// namespace

constexpr size_t LARGE = 1000000;
constexpr size_t SMALL = 10;
// clang-format off: name/style becomes the name of the benchmark, including any spaces
#define COMPARE(style, task, name, size, distinct) BENCHMARK_CAPTURE(run, name/style, style##task, size, distinct)
// clang-format on
#ifdef HAS_RANGES
#define COMPARE_RANGES(task, name, size, distinct) COMPARE(ranges, task, name, size, distinct);
#else
#define COMPARE_RANGES(task, name, size, distinct)
#endif
#define COMPARE_ALL(task, name, size, distinct) \
  COMPARE(loop, task, name, size, distinct);    \
  COMPARE_RANGES(task, name, size, distinct)    \
  COMPARE(stream, task, name, size, distinct)

COMPARE_ALL(ChainSum, chain_sum, LARGE, 1000);
COMPARE_ALL(ChainVector, chain_vector, LARGE, 1000);
COMPARE_ALL(FilterCount, filter_count, LARGE, 1000);
COMPARE_ALL(Max, max, LARGE, LARGE);
COMPARE_ALL(Join, join, LARGE, 1000);
COMPARE(loop, GroupAverage, group_10_keys, LARGE, 10);
COMPARE(stream, GroupAverage, group_10_keys, LARGE, 10);
COMPARE(loop, GroupAverage, group_1M_keys, LARGE, LARGE);
COMPARE(stream, GroupAverage, group_1M_keys, LARGE, LARGE);
COMPARE(loop, SlidingSum, sliding, LARGE, 1000);
COMPARE(stream, SlidingSum, sliding, LARGE, 1000);
COMPARE_ALL(ChainSum, chain_sum_small, SMALL, 1000);
COMPARE_ALL(ChainVector, chain_vector_small, SMALL, 1000);
