// The same tasks written as for loops, with C++20 ranges and with streams4cpp.
#include <aalbatross/utils/streams/collectors.h>
#include <aalbatross/utils/streams/stream.h>
#include <aalbatross/utils/streams/ub_stream.h>
#include <algorithm>
#include <array>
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
#include <span>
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

constexpr auto isValid = [](size_t element) { return element < 1000000; };
constexpr auto isBeforeStart = [](size_t element) { return element != 999; };
constexpr auto add = [](size_t a, size_t b) { return a + b; };
constexpr auto multiply = [](size_t a, size_t b) { return a * b; };
constexpr auto endsGroup = [](size_t element) { return element % 10 == 0; };
constexpr auto sumOf = [](const auto &elements) { return std::accumulate(elements.begin(), elements.end(), size_t{0}); };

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

// sum of the elements matching a predicate at random
size_t loopFilterSum(const Data &data) {
  size_t sum = 0;
  for (size_t element : data) {
    if (isSmall(element)) {
      sum += element;
    }
  }
  return sum;
}
size_t streamFilterSum(const Data &data) { return streamOf(data).filter(isSmall).sum(); }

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

// sum until an element is not valid, which does not happen here
size_t loopTakeWhile(const Data &data) {
  size_t sum = 0;
  for (size_t element : data) {
    if (!isValid(element)) {
      break;
    }
    sum += element;
  }
  return sum;
}
size_t streamTakeWhile(const Data &data) { return streamOf(data).takeWhile(isValid).sum(); }

// sum from a certain element on
size_t loopSkipWhile(const Data &data) {
  size_t i = 0;
  while (i < data.size() && isBeforeStart(data[i])) {
    ++i;
  }
  size_t sum = 0;
  for (; i < data.size(); i++) {
    sum += data[i];
  }
  return sum;
}
size_t streamSkipWhile(const Data &data) { return streamOf(data).skipWhile(isBeforeStart).sum(); }

// running totals
Data loopScan(const Data &data) {
  Data result;
  result.reserve(data.size());
  size_t total = 0;
  for (size_t element : data) {
    total += element;
    result.push_back(total);
  }
  return result;
}
Data streamScan(const Data &data) { return streamOf(data).scan(size_t{0}, add).toVector(); }

// leave out repeated neighbours
Data loopChanges(const Data &data) {
  Data result;
  for (size_t element : data) {
    if (result.empty() || result.back() != element) {
      result.push_back(element);
    }
  }
  return result;
}
Data streamChanges(const Data &data) { return streamOf(data).distinctUntilChanged().toVector(); }

// map and sum two sequences one after the other: the second half of the data and the first one
size_t loopConcat(const Data &data) {
  const size_t half = data.size() / 2;
  size_t sum = 0;
  for (size_t i = half; i < data.size(); i++) {
    sum += triple(data[i]);
  }
  for (size_t i = 0; i < half; i++) {
    sum += triple(data[i]);
  }
  return sum;
}
size_t streamConcat(const Data &data) {
  const auto middle = data.begin() + static_cast<std::ptrdiff_t>(data.size() / 2);
  return Stream<size_t>(Data::const_iterator(middle), data.end()).concatWith(Stream<size_t>(data.begin(), Data::const_iterator(middle))).map(triple).sum();
}

// multiply the elements of two sequences and sum the products
size_t loopZip(const Data &data) {
  const size_t half = data.size() / 2;
  size_t sum = 0;
  for (size_t i = 0; i < half; i++) {
    sum += multiply(data[i], data[half + i]);
  }
  return sum;
}
size_t streamZip(const Data &data) {
  const auto middle = data.begin() + static_cast<std::ptrdiff_t>(data.size() / 2);
  return Stream<size_t>(data.begin(), Data::const_iterator(middle)).zipWith(Stream<size_t>(Data::const_iterator(middle), data.end()), multiply).sum();
}

// multiply the elements by their position and sum the products
size_t loopIndex(const Data &data) {
  size_t sum = 0;
  for (size_t i = 0; i < data.size(); i++) {
    sum += i * data[i];
  }
  return sum;
}
size_t streamIndex(const Data &data) {
  return streamOf(data).index().map([](const auto &numbered) { return numbered.first * numbered.second; }).sum();
}

// numbers without a container
size_t loopNumbers(const Data &data) {
  size_t sum = 0;
  for (size_t i = 0; i < data.size(); i++) {
    if (isEven(triple(i))) {
      sum += triple(i);
    }
  }
  return sum;
}
size_t streamNumbers(const Data &data) { return Stream<size_t>::range(0, data.size()).map(triple).filter(isEven).sum(); }

// pseudo random numbers, each of which depends on the previous one
size_t loopGenerate(const Data &data) {
  size_t state = 1;
  size_t sum = 0;
  for (size_t i = 0; i < data.size(); i++) {
    state = state * 6364136223846793005 + 1442695040888963407;
    sum += state >> 33;
  }
  return sum;
}
size_t streamGenerate(const Data &data) {
  return Stream<size_t>::generate([state = size_t{1}]() mutable {
           state = state * 6364136223846793005 + 1442695040888963407;
           return state >> 33;
         })
      .limit(data.size())
      .sum();
}

// sum of every block of 10 elements
Data loopBlocks(const Data &data) {
  Data result;
  for (size_t i = 0; i < data.size(); i += 10) {
    size_t sum = 0;
    for (size_t j = i; j < std::min(i + 10, data.size()); j++) {
      sum += data[j];
    }
    result.push_back(sum);
  }
  return result;
}
Data streamBlocks(const Data &data) { return UBStream<size_t>(data.begin(), data.end()).buffer(10).map(sumOf).toVector(); }

// sum of groups that end with certain elements
Data loopGroupsUntil(const Data &data) {
  Data result;
  size_t sum = 0;
  bool isOpen = false;
  for (size_t element : data) {
    sum += element;
    isOpen = !endsGroup(element);
    if (!isOpen) {
      result.push_back(sum);
      sum = 0;
    }
  }
  if (isOpen) {
    result.push_back(sum);
  }
  return result;
}
Data streamGroupsUntil(const Data &data) { return UBStream<size_t>(data.begin(), data.end()).bufferUntil(endsGroup).map(sumOf).toVector(); }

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
size_t rangesFilterSum(const Data &data) {
  size_t sum = 0;
  for (size_t element : data | std::views::filter(isSmall)) {
    sum += element;
  }
  return sum;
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
template<typename Range>
size_t sumOfRange(Range &&range) {
  size_t sum = 0;
  for (size_t element : range) {
    sum += element;
  }
  return sum;
}
size_t rangesTakeWhile(const Data &data) { return sumOfRange(data | std::views::take_while(isValid)); }
size_t rangesSkipWhile(const Data &data) { return sumOfRange(data | std::views::drop_while(isBeforeStart)); }
Data rangesChanges(const Data &data) {
  Data result;
  std::ranges::unique_copy(data, std::back_inserter(result));
  return result;
}
size_t rangesConcat(const Data &data) {
  const std::span<const size_t> all(data);
  const std::array parts{all.subspan(data.size() / 2), all.first(data.size() / 2)};
  return sumOfRange(parts | std::views::join | std::views::transform(triple));
}
size_t rangesNumbers(const Data &data) { return sumOfRange(std::views::iota(size_t{0}, data.size()) | std::views::transform(triple) | std::views::filter(isEven)); }
#endif

enum class Order { SHUFFLED,
                   IN_ORDER };

// elements with the given number of distinct values: 0, 1, 2 and so on, or in the same random order on every run
Data numbers(size_t size, size_t distinct, Order order) {
  Data data;
  for (size_t i = 0; i < size; i++) {
    data.emplace_back(i % distinct);
  }
  if (order == Order::SHUFFLED) {
    std::shuffle(data.begin(), data.end(), std::mt19937_64(42));
  }
  return data;
}

template<typename Task>
void run(benchmark::State &state, Task task, size_t size, size_t distinct, Order order = Order::SHUFFLED) {
  auto data = numbers(size, distinct, order);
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
#define COMPARE(style, task, name, size, distinct) BENCHMARK_CAPTURE(run, name/style, style##task, size, distinct)->Unit(size < 1000 ? benchmark::kNanosecond : benchmark::kMillisecond)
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
COMPARE_ALL(FilterSum, filter_sum, LARGE, 1000);
COMPARE_ALL(Max, max, LARGE, LARGE);
COMPARE_ALL(Join, join, LARGE, 1000);
COMPARE(loop, GroupAverage, group_10_keys, LARGE, 10);
COMPARE(stream, GroupAverage, group_10_keys, LARGE, 10);
COMPARE(loop, GroupAverage, group_1M_keys, LARGE, LARGE);
COMPARE(stream, GroupAverage, group_1M_keys, LARGE, LARGE);
COMPARE(loop, SlidingSum, sliding, LARGE, 1000);
COMPARE(stream, SlidingSum, sliding, LARGE, 1000);
COMPARE_ALL(TakeWhile, take_while, LARGE, 1000);
COMPARE_ALL(SkipWhile, skip_while, LARGE, 1000);
COMPARE(loop, Scan, scan, LARGE, 1000);
COMPARE(stream, Scan, scan, LARGE, 1000);
COMPARE_ALL(Changes, distinct_until_changed, LARGE, 2);
COMPARE_ALL(Concat, concat, LARGE, 1000);
COMPARE(loop, Zip, zip, LARGE, 1000);
COMPARE(stream, Zip, zip, LARGE, 1000);
COMPARE(loop, Index, index, LARGE, 1000);
COMPARE(stream, Index, index, LARGE, 1000);
COMPARE_ALL(Numbers, range, LARGE, 1000);
COMPARE(loop, Generate, generate, LARGE, 1000);
COMPARE(stream, Generate, generate, LARGE, 1000);
COMPARE(loop, Blocks, buffer, LARGE, 1000);
COMPARE(stream, Blocks, buffer, LARGE, 1000);
COMPARE(loop, GroupsUntil, buffer_until, LARGE, 1000);
COMPARE(stream, GroupsUntil, buffer_until, LARGE, 1000);
COMPARE_ALL(ChainSum, chain_sum_small, SMALL, 1000);
COMPARE_ALL(ChainVector, chain_vector_small, SMALL, 1000);

// The same tasks with data in order. The CPU can then predict which elements a filter keeps, and equal or neighbouring keys are
// close to each other in memory.
// clang-format off
#define COMPARE_IN_ORDER(style, task, name, distinct) BENCHMARK_CAPTURE(run, name/style, style##task, LARGE, distinct, Order::IN_ORDER)->Unit(benchmark::kMillisecond)
// clang-format on
#ifdef HAS_RANGES
#define COMPARE_RANGES_IN_ORDER(task, name, distinct) COMPARE_IN_ORDER(ranges, task, name, distinct);
#else
#define COMPARE_RANGES_IN_ORDER(task, name, distinct)
#endif
#define COMPARE_ALL_IN_ORDER(task, name, distinct) \
  COMPARE_IN_ORDER(loop, task, name, distinct);    \
  COMPARE_RANGES_IN_ORDER(task, name, distinct)    \
  COMPARE_IN_ORDER(stream, task, name, distinct)

COMPARE_ALL_IN_ORDER(ChainSum, chain_sum_in_order, 1000);
COMPARE_ALL_IN_ORDER(ChainVector, chain_vector_in_order, 1000);
COMPARE_ALL_IN_ORDER(FilterCount, filter_count_in_order, 1000);
COMPARE_ALL_IN_ORDER(FilterSum, filter_sum_in_order, 1000);
COMPARE_ALL_IN_ORDER(Max, max_in_order, LARGE);
COMPARE_ALL_IN_ORDER(Join, join_in_order, 1000);
COMPARE_IN_ORDER(loop, GroupAverage, group_10_keys_in_order, 10);
COMPARE_IN_ORDER(stream, GroupAverage, group_10_keys_in_order, 10);
COMPARE_IN_ORDER(loop, GroupAverage, group_1M_keys_in_order, LARGE);
COMPARE_IN_ORDER(stream, GroupAverage, group_1M_keys_in_order, LARGE);
COMPARE_IN_ORDER(loop, SlidingSum, sliding_in_order, 1000);
COMPARE_IN_ORDER(stream, SlidingSum, sliding_in_order, 1000);
