#include <aalbatross/utils/streams/collectors.h>
#include <aalbatross/utils/streams/stream.h>
#include <aalbatross/utils/streams/ub_stream.h>
#include <algorithm>
#include <benchmark/benchmark.h>
#include <cstdlib>
#include <memory>
#include <new>
#include <numeric>
#include <random>
#include <string>
#include <string_view>
#include <vector>

using namespace aalbatross::utils::streams;
constexpr size_t MAX = 1000000;

static std::size_t alloc{0};
static std::size_t alloc_size{0};
static std::size_t dealloc{0};
static std::size_t dealloc_size{0};

void reset() {
  alloc = 0;
  dealloc = 0;
  alloc_size = 0;
  dealloc_size = 0;
}

void *operator new(std::size_t sz) {
  alloc += 1;
  alloc_size += sz;
  return std::malloc(sz);
}

void operator delete(void *ptr) noexcept {
  dealloc += 1;
  dealloc_size += sizeof(ptr);
  std::free(ptr);
}

class TestMemoryManager : public benchmark::MemoryManager {
 public:
  void Start() override {
    reset();
  }
  void Stop(Result *result) override {
    result->num_allocs = alloc;
    result->max_bytes_used = alloc_size;
  }
};

// MAX elements with the given number of distinct values, in the same random order on every run
static std::vector<size_t> shuffled(size_t distinct) {
  std::vector<size_t> data;
  for (size_t i = 0; i < MAX; i++) {
    data.emplace_back(i % distinct);
  }
  std::shuffle(data.begin(), data.end(), std::mt19937_64(42));
  return data;
}

static void BM_StreamGroupByOnSingleColumn(benchmark::State &state) {
  std::vector<size_t> data;
  for (size_t i = 0; i < MAX; i++) {
    data.emplace_back(i % 10);
  }
  Stream<size_t> stream(data.begin(), data.end());
  for (auto _ : state) {
    benchmark::DoNotOptimize(stream.collect(Collectors::groupingBy<size_t>([](auto element) { return element; })));
  }
  state.SetItemsProcessed(state.iterations() * MAX);
}

static void BM_StreamGroupByCascadingWithDuplicates(benchmark::State &state) {
  std::vector<size_t> data;
  for (size_t i = 0; i < MAX; i++) {
    data.emplace_back(i % 10);
  }
  Stream<size_t> stream(data.begin(), data.end());
  for (auto _ : state)
    benchmark::DoNotOptimize(stream.collect(Collectors::groupingBy<size_t>([](auto element) { return element; }, Collectors::averaging())));
  state.SetItemsProcessed(state.iterations() * MAX);
}

static void BM_StreamGroupByCascadingWithNoDuplicates(benchmark::State &state) {
  std::vector<size_t> data;
  for (size_t i = 0; i < MAX; i++) {
    data.emplace_back(i);
  }
  Stream<size_t> stream(data.begin(), data.end());
  for (auto _ : state)
    benchmark::DoNotOptimize(stream.collect(Collectors::groupingBy<size_t>([](auto element) { return element; }, Collectors::averaging())));
  state.SetItemsProcessed(state.iterations() * MAX);
}

static void BM_StreamGroupByCascadingWithNoDuplicatesShuffled(benchmark::State &state) {
  auto data = shuffled(MAX);
  Stream<size_t> stream(data.begin(), data.end());
  for (auto _ : state)
    benchmark::DoNotOptimize(stream.collect(Collectors::groupingBy<size_t>([](auto element) { return element; }, Collectors::averaging())));
  state.SetItemsProcessed(state.iterations() * MAX);
}

static void BM_StreamPartitionByCascadingWithDuplicates(benchmark::State &state) {
  std::vector<size_t> data;
  for (size_t i = 0; i < MAX; i++) {
    data.emplace_back(i % 10);
  }
  Stream<size_t> stream(data.begin(), data.end());
  for (auto _ : state)
    benchmark::DoNotOptimize(stream.collect(Collectors::partitioningBy<size_t>([](auto element) { return element % 2 == 0; }, Collectors::averaging())));
  state.SetItemsProcessed(state.iterations() * MAX);
}

static void BM_StreamPartitionByCascadingWithNoDuplicates(benchmark::State &state) {
  std::vector<size_t> data;
  for (size_t i = 0; i < MAX; i++) {
    data.emplace_back(i);
  }
  Stream<size_t> stream(data.begin(), data.end());
  for (auto _ : state)
    benchmark::DoNotOptimize(stream.collect(Collectors::partitioningBy<size_t>([](auto element) { return element % 2 == 0; }, Collectors::averaging())));
  state.SetItemsProcessed(state.iterations() * MAX);
}

static void BM_StreamJoiningString(benchmark::State &state) {
  std::vector<std::string> strings;
  strings.reserve(MAX);
  for (size_t i = 0; i < MAX; i++) {
    strings.emplace_back(std::to_string(i) + "times");
  }
  std::vector<std::string_view> data(strings.begin(), strings.end());
  Stream<std::string_view> stream(data.begin(), data.end());
  for (auto _ : state)
    benchmark::DoNotOptimize(stream.collect(Collectors::joining(",", "{", "}")));
  state.SetItemsProcessed(state.iterations() * MAX);
}

static void BM_StreamCounting(benchmark::State &state) {
  std::vector<size_t> data;
  for (size_t i = 0; i < MAX; i++) {
    data.emplace_back(i);
  }
  Stream<size_t> stream(data.begin(), data.end());
  for (auto _ : state)
    benchmark::DoNotOptimize(stream.collect(Collectors::counting()));
  state.SetItemsProcessed(state.iterations() * MAX);
}

static void BM_StreamSumming(benchmark::State &state) {
  std::vector<size_t> data;
  for (size_t i = 0; i < MAX; i++) {
    data.emplace_back(i);
  }
  Stream<size_t> stream(data.begin(), data.end());
  for (auto _ : state)
    benchmark::DoNotOptimize(stream.collect(Collectors::summingLong([](auto element) { return element; })));
  state.SetItemsProcessed(state.iterations() * MAX);
}

static void BM_StreamAveraging(benchmark::State &state) {
  std::vector<size_t> data;
  for (size_t i = 0; i < MAX; i++) {
    data.emplace_back(i);
  }
  Stream<size_t> stream(data.begin(), data.end());
  for (auto _ : state)
    benchmark::DoNotOptimize(stream.collect(Collectors::averaging()));
  state.SetItemsProcessed(state.iterations() * MAX);
}

static void BM_StreamToVector(benchmark::State &state) {
  std::vector<size_t> data;
  for (size_t i = 0; i < MAX; i++) {
    data.emplace_back(i % 1000);
  }
  Stream<size_t> stream(data.begin(), data.end());
  for (auto _ : state)
    benchmark::DoNotOptimize(stream.toVector());
  state.SetItemsProcessed(state.iterations() * MAX);
}

static void BM_StreamToSet(benchmark::State &state) {
  std::vector<size_t> data;
  for (size_t i = 0; i < MAX; i++) {
    data.emplace_back(i % 1000);
  }
  Stream<size_t> stream(data.begin(), data.end());
  for (auto _ : state)
    benchmark::DoNotOptimize(stream.toSet());
  state.SetItemsProcessed(state.iterations() * MAX);
}

static void BM_StreamToSetShuffled(benchmark::State &state) {
  auto data = shuffled(1000);
  Stream<size_t> stream(data.begin(), data.end());
  for (auto _ : state)
    benchmark::DoNotOptimize(stream.toSet());
  state.SetItemsProcessed(state.iterations() * MAX);
}

static void BM_StreamToList(benchmark::State &state) {
  std::vector<size_t> data;
  for (size_t i = 0; i < MAX; i++) {
    data.emplace_back(i % 1000);
  }
  Stream<size_t> stream(data.begin(), data.end());
  for (auto _ : state)
    benchmark::DoNotOptimize(stream.toList());
  state.SetItemsProcessed(state.iterations() * MAX);
}

static void BM_StreamMapFilterMapSumming(benchmark::State &state) {
  auto data = shuffled(1000);
  Stream<size_t> stream(data.begin(), data.end());
  for (auto _ : state)
    benchmark::DoNotOptimize(stream.map([](size_t element) { return element * 3; })
                                 .filter([](size_t element) { return element % 2 == 0; })
                                 .map([](size_t element) { return element + 1; })
                                 .collect(Collectors::summingLong([](auto element) { return element; })));
  state.SetItemsProcessed(state.iterations() * MAX);
}

static void BM_StreamMapFilterToVector(benchmark::State &state) {
  auto data = shuffled(1000);
  Stream<size_t> stream(data.begin(), data.end());
  for (auto _ : state)
    benchmark::DoNotOptimize(stream.map([](size_t element) { return element * 3; })
                                 .filter([](size_t element) { return element % 2 == 0; })
                                 .toVector());
  state.SetItemsProcessed(state.iterations() * MAX);
}

static void BM_StreamFilterShuffledCounting(benchmark::State &state) {
  auto data = shuffled(1000);
  Stream<size_t> stream(data.begin(), data.end());
  for (auto _ : state)
    benchmark::DoNotOptimize(stream.filter([](size_t element) { return element < 500; }).collect(Collectors::counting()));
  state.SetItemsProcessed(state.iterations() * MAX);
}

static void BM_StreamMapFilterStringJoining(benchmark::State &state) {
  auto data = shuffled(1000);
  Stream<size_t> stream(data.begin(), data.end());
  for (auto _ : state)
    benchmark::DoNotOptimize(stream.map([](size_t element) { return std::to_string(element); })
                                 .filter([](const std::string &element) { return element.size() == 3; })
                                 .collect(Collectors::joining(",")));
  state.SetItemsProcessed(state.iterations() * MAX);
}

static void BM_StreamMapLimit(benchmark::State &state) {
  auto data = shuffled(1000);
  Stream<size_t> stream(data.begin(), data.end());
  for (auto _ : state)
    benchmark::DoNotOptimize(stream.map([](size_t element) { return element * 3; }).limit(10).toVector());
}

static void BM_StreamMapFilterHead(benchmark::State &state) {
  std::vector<size_t> data;
  for (size_t i = 0; i < MAX; i++) {
    data.emplace_back(i);
  }
  Stream<size_t> stream(data.begin(), data.end());
  for (auto _ : state)
    benchmark::DoNotOptimize(stream.map([](size_t element) { return element * 3; }).filter([](size_t element) { return element > 100; }).head());
}

static void BM_StreamFindHalfway(benchmark::State &state) {
  std::vector<size_t> data;
  for (size_t i = 0; i < MAX; i++) {
    data.emplace_back(i);
  }
  Stream<size_t> stream(data.begin(), data.end());
  for (auto _ : state)
    benchmark::DoNotOptimize(stream.find([](size_t element) { return element == MAX / 2; }));
}

static void BM_StreamAnyMatchWithoutMatch(benchmark::State &state) {
  std::vector<size_t> data;
  for (size_t i = 0; i < MAX; i++) {
    data.emplace_back(i);
  }
  Stream<size_t> stream(data.begin(), data.end());
  for (auto _ : state)
    benchmark::DoNotOptimize(stream.anyMatch([](size_t element) { return element == MAX; }));
}

static void BM_StreamAllMatchFailingFirst(benchmark::State &state) {
  std::vector<size_t> data;
  for (size_t i = 0; i < MAX; i++) {
    data.emplace_back(i);
  }
  Stream<size_t> stream(data.begin(), data.end());
  for (auto _ : state)
    benchmark::DoNotOptimize(stream.allMatch([](size_t element) { return element > 0; }));
}

static void BM_StreamTail(benchmark::State &state) {
  auto data = shuffled(MAX);
  Stream<size_t> stream(data.begin(), data.end());
  for (auto _ : state)
    benchmark::DoNotOptimize(stream.tail());
  state.SetItemsProcessed(state.iterations() * MAX);
}

static void BM_StreamMax(benchmark::State &state) {
  auto data = shuffled(MAX);
  Stream<size_t> stream(data.begin(), data.end());
  for (auto _ : state)
    benchmark::DoNotOptimize(stream.max());
  state.SetItemsProcessed(state.iterations() * MAX);
}

static void BM_StreamMin(benchmark::State &state) {
  auto data = shuffled(MAX);
  Stream<size_t> stream(data.begin(), data.end());
  for (auto _ : state)
    benchmark::DoNotOptimize(stream.min());
  state.SetItemsProcessed(state.iterations() * MAX);
}

static void BM_UBStreamToVector(benchmark::State &state) {
  auto data = shuffled(MAX);
  UBStream<size_t> stream(data.begin(), data.end());
  for (auto _ : state)
    benchmark::DoNotOptimize(stream.toVector());
  state.SetItemsProcessed(state.iterations() * MAX);
}

static void BM_UBStreamFilterShuffledToVector(benchmark::State &state) {
  auto data = shuffled(MAX);
  UBStream<size_t> stream(data.begin(), data.end());
  for (auto _ : state)
    benchmark::DoNotOptimize(stream.filter([](size_t element) { return element % 2 == 0; }).toVector());
  state.SetItemsProcessed(state.iterations() * MAX);
}

static void BM_UBStreamMapFilterMapSumming(benchmark::State &state) {
  auto data = shuffled(MAX);
  UBStream<size_t> stream(data.begin(), data.end());
  for (auto _ : state)
    benchmark::DoNotOptimize(stream.map([](size_t element) { return element * 3; })
                                 .filter([](size_t element) { return element % 2 == 0; })
                                 .map([](size_t element) { return element + 1; })
                                 .collect(Collectors::summingLong([](auto element) { return element; })));
  state.SetItemsProcessed(state.iterations() * MAX);
}

static void BM_UBStreamMapLimit(benchmark::State &state) {
  auto data = shuffled(MAX);
  UBStream<size_t> stream(data.begin(), data.end());
  for (auto _ : state)
    benchmark::DoNotOptimize(stream.map([](size_t element) { return element * 3; }).limit(10).toVector());
  state.SetItemsProcessed(state.iterations() * MAX);
}

static void BM_UBStreamFixedWindowSumming(benchmark::State &state) {
  auto data = shuffled(MAX);
  UBStream<size_t> stream(data.begin(), data.end());
  for (auto _ : state)
    benchmark::DoNotOptimize(stream.fixed(10).map([](const auto &window) { return std::accumulate(window.begin(), window.end(), size_t{0}); }).toVector());
  state.SetItemsProcessed(state.iterations() * MAX);
}

static void BM_UBStreamSlidingWindowSumming(benchmark::State &state) {
  auto data = shuffled(MAX);
  UBStream<size_t> stream(data.begin(), data.end());
  for (auto _ : state)
    benchmark::DoNotOptimize(stream.sliding(10).map([](const auto &window) { return std::accumulate(window.begin(), window.end(), size_t{0}); }).toVector());
  state.SetItemsProcessed(state.iterations() * MAX);
}

// The operations below exist in both kinds of streams

// MAX elements in ascending order, each value repeated the given number of times
static std::vector<size_t> ascending(size_t repetitions) {
  std::vector<size_t> data;
  for (size_t i = 0; i < MAX; i++) {
    data.emplace_back(i / repetitions);
  }
  return data;
}

template<typename AnyStream>
static void BM_Sum(benchmark::State &state) {
  auto data = ascending(1);
  AnyStream stream(data.begin(), data.end());
  for (auto _ : state)
    benchmark::DoNotOptimize(stream.sum());
  state.SetItemsProcessed(state.iterations() * MAX);
}

template<typename AnyStream>
static void BM_Count(benchmark::State &state) {
  auto data = ascending(1);
  AnyStream stream(data.begin(), data.end());
  for (auto _ : state)
    benchmark::DoNotOptimize(stream.count());
  state.SetItemsProcessed(state.iterations() * MAX);
}

template<typename AnyStream>
static void BM_ToSet(benchmark::State &state) {
  auto data = shuffled(1000);
  AnyStream stream(data.begin(), data.end());
  for (auto _ : state)
    benchmark::DoNotOptimize(stream.toSet());
  state.SetItemsProcessed(state.iterations() * MAX);
}

template<typename AnyStream>
static void BM_TakeWhile(benchmark::State &state) {
  auto data = ascending(1);
  AnyStream stream(data.begin(), data.end());
  for (auto _ : state)
    benchmark::DoNotOptimize(stream.takeWhile([](size_t element) { return element < MAX - 1; }).sum());
  state.SetItemsProcessed(state.iterations() * MAX);
}

template<typename AnyStream>
static void BM_SkipWhile(benchmark::State &state) {
  auto data = ascending(1);
  AnyStream stream(data.begin(), data.end());
  for (auto _ : state)
    benchmark::DoNotOptimize(stream.skipWhile([](size_t element) { return element < MAX / 2; }).sum());
  state.SetItemsProcessed(state.iterations() * MAX);
}

template<typename AnyStream>
static void BM_Scan(benchmark::State &state) {
  auto data = ascending(1);
  AnyStream stream(data.begin(), data.end());
  for (auto _ : state)
    benchmark::DoNotOptimize(stream.scan(size_t{0}, [](size_t total, size_t element) { return total + element; }).sum());
  state.SetItemsProcessed(state.iterations() * MAX);
}

template<typename AnyStream>
static void BM_DistinctUntilChanged(benchmark::State &state) {
  auto data = ascending(10);
  AnyStream stream(data.begin(), data.end());
  for (auto _ : state)
    benchmark::DoNotOptimize(stream.distinctUntilChanged().sum());
  state.SetItemsProcessed(state.iterations() * MAX);
}

template<typename AnyStream>
static void BM_Peek(benchmark::State &state) {
  auto data = ascending(1);
  AnyStream stream(data.begin(), data.end());
  size_t seen = 0;
  for (auto _ : state)
    benchmark::DoNotOptimize(stream.peek([&seen](size_t element) { seen += element; }).sum());
  benchmark::DoNotOptimize(seen);
  state.SetItemsProcessed(state.iterations() * MAX);
}

template<typename AnyStream>
static void BM_TakeUntil(benchmark::State &state) {
  auto data = ascending(1);
  AnyStream stream(data.begin(), data.end());
  for (auto _ : state)
    benchmark::DoNotOptimize(stream.takeUntil([](size_t element) { return element == MAX - 1; }).sum());
  state.SetItemsProcessed(state.iterations() * MAX);
}

template<typename AnyStream>
static void BM_ConcatWith(benchmark::State &state) {
  auto data = ascending(1);
  AnyStream first(data.begin(), data.begin() + MAX / 2);
  AnyStream second(data.begin() + MAX / 2, data.end());
  for (auto _ : state)
    benchmark::DoNotOptimize(first.concatWith(second).sum());
  state.SetItemsProcessed(state.iterations() * MAX);
}

template<typename AnyStream>
static void BM_StartWith(benchmark::State &state) {
  auto data = ascending(1);
  AnyStream first(data.begin(), data.begin() + MAX / 2);
  AnyStream second(data.begin() + MAX / 2, data.end());
  for (auto _ : state)
    benchmark::DoNotOptimize(second.startWith(first).sum());
  state.SetItemsProcessed(state.iterations() * MAX);
}

template<typename AnyStream>
static void BM_ZipWith(benchmark::State &state) {
  auto data = ascending(1);
  auto others = ascending(10);
  AnyStream stream(data.begin(), data.end());
  AnyStream other(others.begin(), others.end());
  for (auto _ : state)
    benchmark::DoNotOptimize(stream.zipWith(other, [](size_t a, size_t b) { return a * b; }).sum());
  state.SetItemsProcessed(state.iterations() * MAX);
}

template<typename AnyStream>
static void BM_Index(benchmark::State &state) {
  auto data = ascending(1);
  AnyStream stream(data.begin(), data.end());
  for (auto _ : state)
    benchmark::DoNotOptimize(stream.index().map([](const auto &pair) { return pair.first * pair.second; }).sum());
  state.SetItemsProcessed(state.iterations() * MAX);
}

template<typename AnyStream>
static void BM_DefaultIfEmpty(benchmark::State &state) {
  auto data = ascending(1);
  AnyStream stream(data.begin(), data.end());
  for (auto _ : state)
    benchmark::DoNotOptimize(stream.defaultIfEmpty(1).sum());
  state.SetItemsProcessed(state.iterations() * MAX);
}

template<typename AnyStream>
static void BM_Repeat(benchmark::State &state) {
  auto data = ascending(1);
  AnyStream stream(data.begin(), data.begin() + MAX / 10);
  for (auto _ : state)
    benchmark::DoNotOptimize(stream.repeat(9).sum());
  state.SetItemsProcessed(state.iterations() * MAX);
}

template<typename AnyStream>
static void BM_Range(benchmark::State &state) {
  for (auto _ : state)
    benchmark::DoNotOptimize(AnyStream::range(0, MAX).sum());
  state.SetItemsProcessed(state.iterations() * MAX);
}

template<typename AnyStream>
static void BM_Generate(benchmark::State &state) {
  for (auto _ : state)
    benchmark::DoNotOptimize(AnyStream::generate([i = size_t{0}]() mutable { return i++; }).limit(MAX).sum());
  state.SetItemsProcessed(state.iterations() * MAX);
}

template<typename AnyStream>
static void BM_Buffer(benchmark::State &state) {
  auto data = ascending(1);
  AnyStream stream(data.begin(), data.end());
  for (auto _ : state)
    benchmark::DoNotOptimize(stream.buffer(10).map([](const auto &group) { return group.size(); }).sum());
  state.SetItemsProcessed(state.iterations() * MAX);
}

template<typename AnyStream>
static void BM_BufferOverlapping(benchmark::State &state) {
  auto data = ascending(1);
  AnyStream stream(data.begin(), data.end());
  for (auto _ : state)
    benchmark::DoNotOptimize(stream.buffer(10, 5).map([](const auto &group) { return group.size(); }).sum());
  state.SetItemsProcessed(state.iterations() * MAX);
}

template<typename AnyStream>
static void BM_BufferUntil(benchmark::State &state) {
  auto data = ascending(1);
  AnyStream stream(data.begin(), data.end());
  for (auto _ : state)
    benchmark::DoNotOptimize(stream.bufferUntil([](size_t element) { return element % 10 == 9; }).map([](const auto &group) { return group.size(); }).sum());
  state.SetItemsProcessed(state.iterations() * MAX);
}

template<typename AnyStream>
static void BM_BufferWhile(benchmark::State &state) {
  auto data = ascending(1);
  AnyStream stream(data.begin(), data.end());
  for (auto _ : state)
    benchmark::DoNotOptimize(stream.bufferWhile([](size_t element) { return element % 10 != 9; }).map([](const auto &group) { return group.size(); }).sum());
  state.SetItemsProcessed(state.iterations() * MAX);
}

// Register the function as a benchmark
BENCHMARK(BM_StreamGroupByOnSingleColumn)->Unit(benchmark::kMillisecond);
BENCHMARK(BM_StreamGroupByCascadingWithDuplicates)->Unit(benchmark::kMillisecond);
BENCHMARK(BM_StreamGroupByCascadingWithNoDuplicates)->Unit(benchmark::kMillisecond);
BENCHMARK(BM_StreamGroupByCascadingWithNoDuplicatesShuffled)->Unit(benchmark::kMillisecond);
BENCHMARK(BM_StreamPartitionByCascadingWithDuplicates)->Unit(benchmark::kMillisecond);
BENCHMARK(BM_StreamPartitionByCascadingWithNoDuplicates)->Unit(benchmark::kMillisecond);
BENCHMARK(BM_StreamJoiningString)->Unit(benchmark::kMillisecond);
BENCHMARK(BM_StreamCounting)->Unit(benchmark::kMillisecond);
BENCHMARK(BM_StreamSumming)->Unit(benchmark::kMillisecond);
BENCHMARK(BM_StreamAveraging)->Unit(benchmark::kMillisecond);
BENCHMARK(BM_StreamToVector)->Unit(benchmark::kMillisecond);
BENCHMARK(BM_StreamToSet)->Unit(benchmark::kMillisecond);
BENCHMARK(BM_StreamToSetShuffled)->Unit(benchmark::kMillisecond);
BENCHMARK(BM_StreamToList)->Unit(benchmark::kMillisecond);
BENCHMARK(BM_StreamMapFilterMapSumming)->Unit(benchmark::kMillisecond);
BENCHMARK(BM_StreamMapFilterToVector)->Unit(benchmark::kMillisecond);
BENCHMARK(BM_StreamFilterShuffledCounting)->Unit(benchmark::kMillisecond);
BENCHMARK(BM_StreamMapFilterStringJoining)->Unit(benchmark::kMillisecond);
BENCHMARK(BM_StreamMapLimit)->Unit(benchmark::kMillisecond);
BENCHMARK(BM_StreamMapFilterHead)->Unit(benchmark::kMillisecond);
BENCHMARK(BM_StreamFindHalfway)->Unit(benchmark::kMillisecond);
BENCHMARK(BM_StreamAnyMatchWithoutMatch)->Unit(benchmark::kMillisecond);
BENCHMARK(BM_StreamAllMatchFailingFirst)->Unit(benchmark::kMillisecond);
BENCHMARK(BM_StreamTail)->Unit(benchmark::kMillisecond);
BENCHMARK(BM_StreamMax)->Unit(benchmark::kMillisecond);
BENCHMARK(BM_StreamMin)->Unit(benchmark::kMillisecond);
BENCHMARK(BM_UBStreamToVector)->Unit(benchmark::kMillisecond);
BENCHMARK(BM_UBStreamFilterShuffledToVector)->Unit(benchmark::kMillisecond);
BENCHMARK(BM_UBStreamMapFilterMapSumming)->Unit(benchmark::kMillisecond);
BENCHMARK(BM_UBStreamMapLimit)->Unit(benchmark::kMillisecond);
BENCHMARK(BM_UBStreamFixedWindowSumming)->Unit(benchmark::kMillisecond);
BENCHMARK(BM_UBStreamSlidingWindowSumming)->Unit(benchmark::kMillisecond);
BENCHMARK_TEMPLATE(BM_Sum, Stream<size_t>)->Unit(benchmark::kMillisecond);
BENCHMARK_TEMPLATE(BM_Sum, UBStream<size_t>)->Unit(benchmark::kMillisecond);
BENCHMARK_TEMPLATE(BM_Count, Stream<size_t>)->Unit(benchmark::kMillisecond);
BENCHMARK_TEMPLATE(BM_Count, UBStream<size_t>)->Unit(benchmark::kMillisecond);
BENCHMARK_TEMPLATE(BM_ToSet, Stream<size_t>)->Unit(benchmark::kMillisecond);
BENCHMARK_TEMPLATE(BM_ToSet, UBStream<size_t>)->Unit(benchmark::kMillisecond);
BENCHMARK_TEMPLATE(BM_TakeWhile, Stream<size_t>)->Unit(benchmark::kMillisecond);
BENCHMARK_TEMPLATE(BM_TakeWhile, UBStream<size_t>)->Unit(benchmark::kMillisecond);
BENCHMARK_TEMPLATE(BM_SkipWhile, Stream<size_t>)->Unit(benchmark::kMillisecond);
BENCHMARK_TEMPLATE(BM_SkipWhile, UBStream<size_t>)->Unit(benchmark::kMillisecond);
BENCHMARK_TEMPLATE(BM_Scan, Stream<size_t>)->Unit(benchmark::kMillisecond);
BENCHMARK_TEMPLATE(BM_Scan, UBStream<size_t>)->Unit(benchmark::kMillisecond);
BENCHMARK_TEMPLATE(BM_DistinctUntilChanged, Stream<size_t>)->Unit(benchmark::kMillisecond);
BENCHMARK_TEMPLATE(BM_DistinctUntilChanged, UBStream<size_t>)->Unit(benchmark::kMillisecond);
BENCHMARK_TEMPLATE(BM_Peek, Stream<size_t>)->Unit(benchmark::kMillisecond);
BENCHMARK_TEMPLATE(BM_Peek, UBStream<size_t>)->Unit(benchmark::kMillisecond);
BENCHMARK_TEMPLATE(BM_TakeUntil, Stream<size_t>)->Unit(benchmark::kMillisecond);
BENCHMARK_TEMPLATE(BM_TakeUntil, UBStream<size_t>)->Unit(benchmark::kMillisecond);
BENCHMARK_TEMPLATE(BM_ConcatWith, Stream<size_t>)->Unit(benchmark::kMillisecond);
BENCHMARK_TEMPLATE(BM_ConcatWith, UBStream<size_t>)->Unit(benchmark::kMillisecond);
BENCHMARK_TEMPLATE(BM_StartWith, Stream<size_t>)->Unit(benchmark::kMillisecond);
BENCHMARK_TEMPLATE(BM_StartWith, UBStream<size_t>)->Unit(benchmark::kMillisecond);
BENCHMARK_TEMPLATE(BM_ZipWith, Stream<size_t>)->Unit(benchmark::kMillisecond);
BENCHMARK_TEMPLATE(BM_ZipWith, UBStream<size_t>)->Unit(benchmark::kMillisecond);
BENCHMARK_TEMPLATE(BM_Index, Stream<size_t>)->Unit(benchmark::kMillisecond);
BENCHMARK_TEMPLATE(BM_Index, UBStream<size_t>)->Unit(benchmark::kMillisecond);
BENCHMARK_TEMPLATE(BM_DefaultIfEmpty, Stream<size_t>)->Unit(benchmark::kMillisecond);
BENCHMARK_TEMPLATE(BM_DefaultIfEmpty, UBStream<size_t>)->Unit(benchmark::kMillisecond);
BENCHMARK_TEMPLATE(BM_Repeat, Stream<size_t>)->Unit(benchmark::kMillisecond);
BENCHMARK_TEMPLATE(BM_Repeat, UBStream<size_t>)->Unit(benchmark::kMillisecond);
BENCHMARK_TEMPLATE(BM_Range, Stream<size_t>)->Unit(benchmark::kMillisecond);
BENCHMARK_TEMPLATE(BM_Range, UBStream<size_t>)->Unit(benchmark::kMillisecond);
BENCHMARK_TEMPLATE(BM_Generate, Stream<size_t>)->Unit(benchmark::kMillisecond);
BENCHMARK_TEMPLATE(BM_Generate, UBStream<size_t>)->Unit(benchmark::kMillisecond);
BENCHMARK_TEMPLATE(BM_Buffer, UBStream<size_t>)->Unit(benchmark::kMillisecond);
BENCHMARK_TEMPLATE(BM_BufferOverlapping, UBStream<size_t>)->Unit(benchmark::kMillisecond);
BENCHMARK_TEMPLATE(BM_BufferUntil, UBStream<size_t>)->Unit(benchmark::kMillisecond);
BENCHMARK_TEMPLATE(BM_BufferWhile, UBStream<size_t>)->Unit(benchmark::kMillisecond);

int main(int argc, char *argv[]) {
  std::unique_ptr<benchmark::MemoryManager> mm(new TestMemoryManager());

  benchmark::RegisterMemoryManager(mm.get());
  benchmark::Initialize(&argc, argv);
  benchmark::RunSpecifiedBenchmarks();
  benchmark::RegisterMemoryManager(nullptr);
}