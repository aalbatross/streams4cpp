#include <aalbatross/utils/streams/collectors.h>
#include <aalbatross/utils/streams/stream.h>
#include <aalbatross/utils/streams/ub_stream.h>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <iterator>
#include <limits>
#include <list>
#include <numeric>
#include <optional>
#include <random>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include <gmock/gmock.h>
#include <gtest/gtest.h>
namespace aalbatross::utils::test {
TEST(UBStreamTestFixture, EmptyProcessorTest) {
  std::vector data{1, 2, 3, 4, 5};
  streams::UBStream<int> stream(data.begin(), data.end());
  EXPECT_THAT(stream.toVector(), ::testing::ElementsAre(1, 2, 3, 4, 5));
}

TEST(UBStreamTestFixture, MappersTest) {
  std::vector data{1, 2, 3, 4, 5};
  streams::UBStream<int> stream(data.begin(), data.end());
  auto mappedStream = stream
                          .map([](auto element) { return element + 100; })
                          .map([](auto element) { return std::to_string(element) + " " + std::to_string(1); });
  EXPECT_THAT(mappedStream.toVector(), ::testing::ElementsAre("101 1", "102 1", "103 1", "104 1", "105 1"));
}

TEST(UBStreamTestFixture, FilterTest) {
  std::vector data{1, 2, 3, 4, 5};
  streams::UBStream<int> stream(data.begin(), data.end());
  auto onlyEvenElements = stream
                              .filter([](auto element) { return element % 2 == 0; });
  EXPECT_THAT(onlyEvenElements.toVector(), ::testing::ElementsAre(2, 4));
}

TEST(UBStreamTestFixture, LimitTest) {
  std::vector data{1, 2, 3, 4, 5};
  streams::UBStream<int> stream(data.begin(), data.end());
  auto limitStream = stream.limit(3);
  EXPECT_THAT(limitStream.toVector(), ::testing::ElementsAre(1, 2, 3));

  auto remainingStream = limitStream.map([](auto element) { return element * 2; }).skip(1);
  EXPECT_THAT(remainingStream.toVector(), ::testing::ElementsAre(4, 6));
}

TEST(UBStreamTestFixture, SkipTest) {
  std::vector data{1, 2, 3, 4, 5};
  streams::UBStream<int> stream(data.begin(), data.end());
  auto remainingStream = stream.skip(3);
  EXPECT_THAT(remainingStream.toVector(), ::testing::ElementsAre(4, 5));

  auto remainingStream2 = remainingStream.map([](auto element) { return element * 2; }).skip(1);
  EXPECT_THAT(remainingStream2.toVector(), ::testing::ElementsAre(10));
}

TEST(UBStreamTestFixture, WindowingTest) {
  std::vector data{1, 2, 3, 4, 5};
  streams::UBStream<int> stream(data.begin(), data.end());
  auto windowedStream = stream.sliding(2);
  auto windows = windowedStream.toVector();
  EXPECT_EQ(4, windows.size());
  EXPECT_THAT(windows[0], ::testing::ElementsAre(1, 2));
  EXPECT_THAT(windows[1], ::testing::ElementsAre(2, 3));
  EXPECT_THAT(windows[2], ::testing::ElementsAre(3, 4));
  EXPECT_THAT(windows[3], ::testing::ElementsAre(4, 5));
}

TEST(UBStreamTestFixture, FixedWindowingTest) {
  std::vector data{1, 2, 3, 4, 5};
  streams::UBStream<int> stream(data.begin(), data.end());
  auto windowedStream = stream.fixed(2);
  auto windows = windowedStream.toVector();
  EXPECT_EQ(2, windows.size());
  EXPECT_THAT(windows[0], ::testing::ElementsAre(1, 2));
  EXPECT_THAT(windows[1], ::testing::ElementsAre(3, 4));
}

TEST(UBStreamTestFixture, FlatMapTest) {
  std::vector data{1, 2, 3, 4, 5, 6};
  streams::UBStream<int> stream(data.begin(), data.end());
  auto flatMappedStream = stream.fixed(2).flatten([](auto element) { return element; });
  auto elements = flatMappedStream.toVector();

  EXPECT_THAT(elements, ::testing::ElementsAre(1, 2, 3, 4, 5, 6));
}

TEST(UBStreamTestFixture, MapWithFlatMapTest) {
  std::vector data{1, 2, 3, 4, 5, 6};
  streams::UBStream<int> stream(data.begin(), data.end());
  auto flatMappedStream = stream.fixed(2).flatten([](auto element) { return element; }).map([](auto element) { return element * 10; });
  auto elements = flatMappedStream.toVector();

  EXPECT_THAT(elements, ::testing::ElementsAre(10, 20, 30, 40, 50, 60));
}

TEST(UBStreamTestFixture, OnStreamAggregationTest) {
  std::vector data{1, 2, 3, 4, 5, 6};
  streams::UBStream<int> stream(data.begin(), data.end());
  auto flatMappedStream = stream.sliding(2).map([](auto element) { return element.stream().sum(); });
  auto elements = flatMappedStream.toVector();
  EXPECT_THAT(elements, ::testing::ElementsAre(3, 5, 7, 9, 11));
}

TEST(UBStreamTestFixture, MovingAverageTest) {
  std::vector data{110.0, 213.90, 311.69, 412.23, 512.1, 610.03, 1000.0, 2102.12};
  streams::UBStream<double> stream(data.begin(), data.end());
  auto movingAverageStream = stream
                                 .sliding(2)
                                 .map([](auto element) { return element.stream().collect(streams::Collectors::averaging()); });
  auto elements = movingAverageStream.toVector();
  using namespace ::testing;
  EXPECT_THAT(elements, ::testing::ElementsAre(DoubleEq(161.95), DoubleEq(262.795), DoubleEq(361.96), DoubleEq(462.165), DoubleEq(561.065), DoubleEq(805.015), DoubleEq(1551.06)));
}

struct CountingSource final : public iterators::Iterator<int> {
  bool hasNext() override {
    ++read;
    return true;
  }
  std::optional<int> next() override { return read; }
  void reset() override { read = 0; }
  int read = 0;
};

TEST(UBStreamTestFixture, EndlessSourceIsReadOnlyAsFarAsNeeded) {
  auto source = std::make_shared<CountingSource>();
  streams::UBStream<int> stream{std::shared_ptr<iterators::Iterator<int>>(source)};
  auto even = stream.filter([](int element) { return element % 2 == 0; });

  EXPECT_THAT(even.limit(3).toVector(), ::testing::ElementsAre(2, 4, 6));
  EXPECT_EQ(source->read, 6);
  EXPECT_THAT(even.limit(3).toVector(), ::testing::ElementsAre(2, 4, 6));
  EXPECT_TRUE(stream.limit(0).toVector().empty());
  EXPECT_EQ(source->read, 0);
  EXPECT_THAT(stream.skip(5).limit(2).toVector(), ::testing::ElementsAre(6, 7));

  EXPECT_EQ(even.head(), 2);
  EXPECT_EQ(source->read, 2);
  EXPECT_EQ(even.find([](int element) { return element > 9; }), 10);
  EXPECT_TRUE(stream.anyMatch([](int element) { return element == 7; }));
  EXPECT_FALSE(stream.allMatch([](int element) { return element < 7; }));
  EXPECT_FALSE(stream.noneMatch([](int element) { return element == 7; }));

  auto flattened = stream.fixed(3).flatten([](int element) { return element * 10; }).limit(4);
  EXPECT_THAT(flattened.toVector(), ::testing::ElementsAre(10, 20, 30, 40));
  EXPECT_EQ(source->read, 6);
}

TEST(UBStreamTestFixture, ElementsPassOneAtATime) {
  std::vector data{1, 2};
  std::vector<std::string> log;
  streams::UBStream<int> stream(data.begin(), data.end());
  stream.map([&log](int element) { log.emplace_back("map " + std::to_string(element)); return element; })
      .forEach([&log](int element) { log.emplace_back("use " + std::to_string(element)); });
  EXPECT_THAT(log, ::testing::ElementsAre("map 1", "use 1", "map 2", "use 2"));
}

TEST(UBStreamTestFixture, StringsAndEmptyResults) {
  std::vector<std::string> data{"b", "c", "a", "c"};
  const auto original = data;
  streams::UBStream<std::string> stream(data.begin(), data.end());
  EXPECT_EQ(stream.toVector(), original);
  EXPECT_EQ(stream.max(), "c");
  EXPECT_EQ(stream.min(), "a");
  EXPECT_EQ(stream.tail(), "c");
  auto windows = stream.sliding(3);
  for (int i = 0; i < 2; i++) {
    auto result = windows.toVector();
    ASSERT_EQ(result.size(), 2);
    EXPECT_THAT(result[0], ::testing::ElementsAre("b", "c", "a"));
    EXPECT_THAT(result[1], ::testing::ElementsAre("c", "a", "c"));
  }
  EXPECT_EQ(data, original);

  auto nothing = stream.filter([](const std::string &) { return false; });
  EXPECT_FALSE(nothing.head().has_value());
  EXPECT_FALSE(nothing.tail().has_value());
  EXPECT_FALSE(nothing.max().has_value());
  EXPECT_FALSE(nothing.min().has_value());
}

TEST(UBStreamTestFixture, ReductionsAndContainersMatchStream) {
  for (const int size : {0, 1, 2, 5000}) {
    std::vector<int> data;
    for (int i = 0; i < size; i++) {
      data.push_back(i * 7919 % 1000);
    }
    const auto check = [&](const auto &operation) {
      const auto twice = [](int element) { return element * 2L; };
      const auto large = [](long element) { return element > 500; };
      auto bounded = streams::Stream<int>(data.begin(), data.end());
      auto unbounded = streams::UBStream<int>(data.begin(), data.end());
      auto boundedChain = bounded.map(twice).filter(large);
      auto unboundedChain = unbounded.map(twice).filter(large);
      for (int i = 0; i < 2; i++) {// streams can be used again
        EXPECT_EQ(operation(unbounded), operation(bounded));
        EXPECT_EQ(operation(unboundedChain), operation(boundedChain));
      }
    };
    check([](auto &stream) { return stream.count(); });
    check([](auto &stream) { return stream.sum(); });
    // depends on the order
    check([](auto &stream) { return stream.reduce(7, [](auto a, auto b) { return (a * 31 + b) % 1009; }); });
    check([](auto &stream) { return stream.toVector(); });
    check([](auto &stream) { return stream.toList(); });
    check([](auto &stream) { return stream.toDeque(); });
    check([](auto &stream) { return stream.toSet(); });
    check([](auto &stream) { return stream.toUnorderedSet(); });
  }
}

TEST(UBStreamTestFixture, ReductionsOfStringsAndWindows) {
  std::vector<std::string> data{"a", "b", "c", "b"};
  const auto original = data;
  streams::UBStream<std::string> stream(data.begin(), data.end());
  EXPECT_EQ(stream.sum(), "abcb");
  EXPECT_EQ(stream.reduce(">", [](const std::string &a, const std::string &b) { return a + b; }), ">abcb");
  EXPECT_THAT(stream.toSet(), ::testing::ElementsAre("a", "b", "c"));
  EXPECT_THAT(stream.toList(), ::testing::ElementsAre("a", "b", "c", "b"));
  EXPECT_EQ(data, original);

  EXPECT_EQ(stream.sliding(2).count(), 3);
  const auto windows = stream.sliding(2).toDeque();
  ASSERT_EQ(windows.size(), 3);
  EXPECT_THAT(windows[2], ::testing::ElementsAre("c", "b"));
  EXPECT_EQ(stream.fixed(2).toSet().size(), 2);
}

TEST(UBStreamTestFixture, ReductionsReadOnlyWhatLimitNeeds) {
  auto source = std::make_shared<CountingSource>();
  streams::UBStream<int> stream{std::shared_ptr<iterators::Iterator<int>>(source)};
  EXPECT_EQ(stream.limit(4).sum(), 10);
  EXPECT_EQ(source->read, 4);
  EXPECT_EQ(stream.limit(5).count(), 5);
  EXPECT_EQ(source->read, 5);
  EXPECT_EQ(stream.limit(5).reduce(1, [](int a, int b) { return a * b; }), 120);
  EXPECT_THAT(stream.map([](int element) { return element % 3; }).limit(6).toSet(), ::testing::ElementsAre(0, 1, 2));
  EXPECT_EQ(source->read, 6);
}

/// Runs a check with both kinds of streams, twice, as streams can be used again.
template<typename T, typename Check>
void withBothStreams(std::vector<T> data, const Check &check) {
  const auto original = data;
  auto bounded = streams::Stream<T>(data.begin(), data.end());
  auto unbounded = streams::UBStream<T>(data.begin(), data.end());
  for (int i = 0; i < 2; i++) {
    check(bounded);
    check(unbounded);
  }
  EXPECT_EQ(data, original);
}

TEST(UBStreamTestFixture, TakeAndSkipWhile) {
  withBothStreams<int>({1, 2, 5, 1, 7}, [](auto &stream) {
    const auto small = [](int element) { return element < 5; };
    EXPECT_THAT(stream.takeWhile(small).toVector(), ::testing::ElementsAre(1, 2));
    EXPECT_THAT(stream.skipWhile(small).toVector(), ::testing::ElementsAre(5, 1, 7));
    EXPECT_THAT(stream.skipWhile(small).takeWhile([](int element) { return element != 7; }).toVector(), ::testing::ElementsAre(5, 1));
    EXPECT_TRUE(stream.takeWhile([](int) { return false; }).toVector().empty());
    EXPECT_TRUE(stream.skipWhile([](int) { return true; }).toVector().empty());
    EXPECT_EQ(stream.takeWhile([](int) { return true; }).count(), 5);
    EXPECT_EQ(stream.skipWhile([](int) { return false; }).count(), 5);
  });
  withBothStreams<int>({}, [](auto &stream) {
    EXPECT_EQ(stream.takeWhile([](int) { return true; }).count(), 0);
    EXPECT_EQ(stream.skipWhile([](int) { return false; }).count(), 0);
  });
}

TEST(UBStreamTestFixture, Scan) {
  withBothStreams<int>({1, 2, 3}, [](auto &stream) {
    EXPECT_THAT(stream.scan(10, [](int a, int b) { return a + b; }).toVector(), ::testing::ElementsAre(11, 13, 16));
    const auto append = [](const std::string &text, int element) { return text + std::to_string(element); };
    EXPECT_THAT(stream.scan(std::string("n"), append).toVector(), ::testing::ElementsAre("n1", "n12", "n123"));
    EXPECT_EQ(stream.scan(std::string("n"), append).tail(), "n123");
    EXPECT_EQ(stream.filter([](int) { return false; }).scan(1, [](int a, int b) { return a + b; }).count(), 0);
  });
}

TEST(UBStreamTestFixture, DistinctUntilChanged) {
  withBothStreams<std::string>({"a", "a", "b", "b", "b", "a"}, [](auto &stream) {
    EXPECT_THAT(stream.distinctUntilChanged().toVector(), ::testing::ElementsAre("a", "b", "a"));
  });
  withBothStreams<int>({}, [](auto &stream) { EXPECT_EQ(stream.distinctUntilChanged().count(), 0); });
  withBothStreams<int>({4}, [](auto &stream) { EXPECT_THAT(stream.distinctUntilChanged().toVector(), ::testing::ElementsAre(4)); });
}

TEST(UBStreamTestFixture, Peek) {
  withBothStreams<std::string>({"a", "bb", "c"}, [](auto &stream) {
    std::vector<std::string> seen;
    auto short_ = stream.peek([&](const std::string &element) { seen.push_back(element); }).filter([](const std::string &element) { return element.size() == 1; });
    EXPECT_TRUE(seen.empty());// nothing happens before the result is needed
    EXPECT_THAT(short_.toVector(), ::testing::ElementsAre("a", "c"));
    EXPECT_THAT(seen, ::testing::ElementsAre("a", "bb", "c"));
  });
}

TEST(UBStreamTestFixture, NewOperationsAcrossChunks) {
  // Stream processes chunks of 2048 numbers, so cover changes right at, before and after their borders
  std::vector<int> data(6000);
  for (int i = 0; i < 6000; i++) {
    data[i] = i;
  }
  for (const int border : {0, 1, 2047, 2048, 2049, 4096, 5999, 6000}) {
    withBothStreams<int>(data, [border](auto &stream) {
      const auto before = [border](int element) { return element < border; };
      EXPECT_EQ(stream.takeWhile(before).count(), border);
      EXPECT_EQ(stream.skipWhile(before).count(), 6000 - border);
      EXPECT_EQ(stream.skipWhile(before).head().value_or(6000), border);
      EXPECT_EQ(stream.map(before).distinctUntilChanged().count(), border == 0 || border == 6000 ? 1 : 2);
    });
  }
  withBothStreams<int>(data, [](auto &stream) {
    EXPECT_EQ(stream.scan(0L, [](long a, int b) { return a + b; }).tail(), 17997000);
    EXPECT_EQ(stream.map([](int) { return 1; }).distinctUntilChanged().count(), 1);
  });
}

TEST(UBStreamTestFixture, NewOperationsOnEndlessSource) {
  auto source = std::make_shared<CountingSource>();
  streams::UBStream<int> stream{std::shared_ptr<iterators::Iterator<int>>(source)};
  EXPECT_THAT(stream.takeWhile([](int element) { return element < 4; }).toVector(), ::testing::ElementsAre(1, 2, 3));
  EXPECT_EQ(source->read, 4);// including the one that ends the stream
  EXPECT_THAT(stream.skipWhile([](int element) { return element < 4; }).limit(2).toVector(), ::testing::ElementsAre(4, 5));
  EXPECT_EQ(source->read, 5);
  EXPECT_THAT(stream.scan(0, [](int a, int b) { return a + b; }).takeWhile([](int total) { return total < 11; }).toVector(), ::testing::ElementsAre(1, 3, 6, 10));
  EXPECT_THAT(stream.map([](int element) { return element / 3; }).distinctUntilChanged().limit(3).toVector(), ::testing::ElementsAre(0, 1, 2));
  int seen = 0;
  EXPECT_EQ(stream.peek([&](int) { ++seen; }).limit(3).count(), 3);
  EXPECT_EQ(seen, 3);
}

struct RepeatProcessor final : public streams::Processor {
  void reset() override {}

 protected:
  void processImpl(const std::any &value) override {
    dListener_->process(std::any_cast<int>(value));
    dListener_->process(std::any_cast<int>(value));
  }
};

TEST(UBStreamTestFixture, CustomProcessors) {
  std::vector data{1, 2, 3};
  auto source = std::make_shared<iterators::ListIterator<std::vector<int>::iterator>>(data.begin(), data.end());
  auto name = [](int element) { return std::to_string(element); };
  std::vector<std::shared_ptr<streams::Processor>> processors{
      std::make_shared<RepeatProcessor>(),
      std::make_shared<streams::SkipProcessor<int>>(1),
      std::make_shared<streams::MapProcessor<decltype(name), int>>(std::move(name))};
  streams::UBStream<std::string, int, int> stream(processors, source);
  for (int i = 0; i < 2; i++) {
    EXPECT_THAT(stream.toVector(), ::testing::ElementsAre("1", "2", "2", "3", "3"));
    EXPECT_THAT(stream.map([](const std::string &element) { return element + "!"; }).limit(3).toVector(), ::testing::ElementsAre("1!", "2!", "2!"));
  }
}

}// namespace aalbatross::utils::test

// Vectors, ranges and other sources are read in different ways, which all have to give the same results.
namespace {
template<typename MakeStream>
void checkResults(const MakeStream &makeStream, const std::vector<long> &expected) {
  using Results = aalbatross::utils::streams::Collectors;
  const auto sum = std::accumulate(expected.begin(), expected.end(), 0L);
  EXPECT_EQ(makeStream().sum(), sum);
  EXPECT_EQ(makeStream().count(), expected.size());
  EXPECT_EQ(makeStream().toVector(), expected);
  EXPECT_EQ(makeStream().toSet(), std::set<long>(expected.begin(), expected.end()));
  EXPECT_EQ(makeStream().reduce(7, [](long left, long right) { return (left * 3 + right) % 1000003; }), std::accumulate(expected.begin(), expected.end(), 7L, [](long left, long right) { return (left * 3 + right) % 1000003; }));
  EXPECT_EQ(makeStream().collect(Results::summingLong([](long x) { return x; })), sum);
  EXPECT_EQ(makeStream().collect(Results::counting()), expected.size());
  const auto optional = [&](auto position) { return position == expected.end() ? std::optional<long>() : std::optional<long>(*position); };
  EXPECT_EQ(makeStream().max(), optional(std::max_element(expected.begin(), expected.end())));
  EXPECT_EQ(makeStream().min(), optional(std::min_element(expected.begin(), expected.end())));
  EXPECT_EQ(makeStream().head(), optional(expected.begin()));
  EXPECT_EQ(makeStream().tail(), expected.empty() ? std::optional<long>() : std::optional<long>(expected.back()));
  EXPECT_EQ(makeStream().find([](long x) { return x > 20; }), optional(std::find_if(expected.begin(), expected.end(), [](long x) { return x > 20; })));
  EXPECT_EQ(makeStream().anyMatch([](long x) { return x == 30; }), std::find(expected.begin(), expected.end(), 30) != expected.end());
  std::vector<long> visited;
  makeStream().forEach([&](long x) { visited.push_back(x); });
  EXPECT_EQ(visited, expected);
}

template<typename Source>
void checkOperations(const Source &source, const std::vector<long> &elements) {
  using aalbatross::utils::streams::UBStream;
  const auto triple = [](long x) { return x * 3; };
  const auto isEven = [](long x) { return x % 2 == 0; };
  std::vector<long> expected;
  for (const long element : elements) {
    if (isEven(triple(element))) {
      expected.push_back(triple(element) + 1);
    }
  }
  checkResults(source, elements);
  checkResults([&] { return source().map(triple).filter(isEven).map([](long x) { return x + 1; }); }, expected);
  checkResults([&] { return UBStream<long>(source().map(triple).filter(isEven)).map([](long x) { return x + 1; }); }, expected);
  checkResults([&] { return source().limit(0); }, {});
  const auto few = static_cast<std::ptrdiff_t>(std::min<size_t>(5, elements.size()));
  checkResults([&] { return source().limit(5); }, std::vector<long>(elements.begin(), elements.begin() + few));
  checkResults([&] { return source().skip(5); }, std::vector<long>(elements.begin() + few, elements.end()));
  checkResults([&] { return source().takeWhile([&](long x) { return x != 9; }); }, std::vector<long>(elements.begin(), std::find(elements.begin(), elements.end(), 9)));
  auto twice = elements;
  twice.insert(twice.end(), elements.begin(), elements.end());
  checkResults([&] { return source().concatWith(source()); }, twice);
  checkResults([&] { return source().repeat(1); }, twice);
  // a stream can be used again, also after stopping early
  auto stream = source().filter(isEven);
  const auto count = stream.count();
  stream.head();
  EXPECT_EQ(stream.count(), count);
}
}// namespace

TEST(UBStreamSources, giveTheSameResults) {
  using aalbatross::utils::streams::UBStream;
  for (const long size : {0, 1, 2, 9, 10, 1000}) {
    std::vector<long> ascending(static_cast<size_t>(size));
    std::iota(ascending.begin(), ascending.end(), 0L);
    checkOperations([&] { return UBStream<long>::range(0, size); }, ascending);
    auto shuffled = ascending;
    std::shuffle(shuffled.begin(), shuffled.end(), std::mt19937(1));
    checkOperations([&] { return UBStream<long>(shuffled.begin(), shuffled.end()); }, shuffled);
    const std::list<long> list(shuffled.begin(), shuffled.end());
    checkOperations([&] { return UBStream<long>(list.begin(), list.end()); }, shuffled);
  }
}

TEST(UBStreamSources, maxAndMinKeepTheFirstNumber) {
  using aalbatross::utils::streams::UBStream;
  const std::vector<double> zeros{0.0, -0.0};
  EXPECT_FALSE(std::signbit(*UBStream<double>(zeros.begin(), zeros.end()).max()));
  EXPECT_FALSE(std::signbit(*UBStream<double>(zeros.begin(), zeros.end()).min()));
  const std::vector<int> negative{-5, -3, -4};
  EXPECT_EQ(UBStream<int>(negative.begin(), negative.end()).max(), -3);
  EXPECT_EQ(UBStream<int>(negative.begin(), negative.end()).min(), -5);
}

// Filtered numbers are collected in blocks of 256.
TEST(UBStreamSources, filteredVectorsAreCompleteAroundBlocks) {
  using aalbatross::utils::streams::UBStream;
  for (const int size : {0, 1, 255, 256, 257, 511, 512, 513, 5000}) {
    std::vector<int> numbers(static_cast<size_t>(size));
    std::iota(numbers.begin(), numbers.end(), 0);
    const auto stream = [&] { return UBStream<int>(numbers.begin(), numbers.end()); };
    EXPECT_EQ(stream().filter([](int) { return true; }).toVector(), numbers);
    EXPECT_TRUE(stream().filter([](int) { return false; }).toVector().empty());
    std::vector<int> expected;
    std::copy_if(numbers.begin(), numbers.end(), std::back_inserter(expected), [](int x) { return x % 2 == 0 && x % 3 == 0; });
    int calls = 0;
    const auto isMultipleOf3 = [&calls](int x) {
      ++calls;
      return x % 3 == 0;
    };
    auto filtered = stream().filter([](int x) { return x % 2 == 0; }).filter(isMultipleOf3);
    EXPECT_EQ(filtered.toVector(), expected);
    EXPECT_EQ(calls, (size + 1) / 2);// only for elements that match the first filter
    EXPECT_EQ(filtered.toVector(), expected);
  }
}

TEST(UBStreamSources, filteredVectorsOfOtherTypes) {
  using aalbatross::utils::streams::UBStream;
  const std::vector<bool> flags{true, false, true};
  EXPECT_EQ(UBStream<bool>(flags.begin(), flags.end()).filter([](bool x) { return x; }).toVector(), (std::vector<bool>{true, true}));
  const std::vector<std::string> texts{"a", "bb", "cc"};
  EXPECT_EQ(UBStream<std::string>(texts.begin(), texts.end()).filter([](const std::string &x) { return x.size() == 2; }).toVector(), (std::vector<std::string>{"bb", "cc"}));
  const std::vector<std::pair<int, double>> pairs{{1, 2.0}, {2, 3.0}};
  EXPECT_EQ((UBStream<std::pair<int, double>>(pairs.begin(), pairs.end()).filter([](const auto &x) { return x.first == 2; }).toVector()), (std::vector<std::pair<int, double>>{{2, 3.0}}));
}

template<typename T>
void checkLimits() {
  using aalbatross::utils::streams::UBStream;
  constexpr T smallest = std::numeric_limits<T>::lowest();
  constexpr T largest = std::numeric_limits<T>::max();
  const std::vector<T> numbers{T(5), smallest, T(7), largest, T(6)};
  const auto stream = [&] { return UBStream<T>(numbers.begin(), numbers.end()); };
  EXPECT_EQ(stream().max(), largest);
  EXPECT_EQ(stream().min(), smallest);
  const auto between = [&] { return stream().filter([&](T x) { return x != smallest && x != largest; }); };
  EXPECT_EQ(between().max(), T(7));
  EXPECT_EQ(between().min(), T(5));
  // the largest element may be the smallest number, which differs from no element at all
  EXPECT_EQ(stream().filter([&](T x) { return x == smallest; }).max(), smallest);
  EXPECT_EQ(stream().filter([&](T x) { return x == largest; }).min(), largest);
  EXPECT_EQ(stream().filter([](T) { return false; }).max(), std::nullopt);
  EXPECT_EQ(stream().filter([](T) { return false; }).min(), std::nullopt);
}

TEST(UBStreamSources, maxAndMinOfAllIntegers) {
  checkLimits<signed char>();
  checkLimits<unsigned char>();
  checkLimits<char>();
  checkLimits<short>();
  checkLimits<int>();
  checkLimits<unsigned>();
  checkLimits<long>();
  checkLimits<unsigned long>();
  const std::vector<bool> flags{false, true, false};
  using aalbatross::utils::streams::UBStream;
  EXPECT_EQ(UBStream<bool>(flags.begin(), flags.end()).max(), true);
  EXPECT_EQ(UBStream<bool>(flags.begin(), flags.end()).min(), false);
}

// Sets skip integers that were added recently.
template<typename T>
void checkSets() {
  using aalbatross::utils::streams::Stream;
  using aalbatross::utils::streams::UBStream;
  std::mt19937_64 random(7);
  for (const std::uint64_t distinct : {1, 2, 3, 100, 5000, 100000}) {
    for (const size_t size : {1, 63, 64, 65, 66, 1000, 30000}) {
      std::vector<T> numbers(size);
      // also without 0 and 1, which the sets must not contain then
      for (const std::uint64_t first : {std::uint64_t{0}, std::uint64_t{2}, ~std::uint64_t{0} - 50}) {
        std::generate(numbers.begin(), numbers.end(), [&] { return static_cast<T>(first + random() % distinct); });
        const std::set<T> expected(numbers.begin(), numbers.end());
        EXPECT_EQ(Stream<T>(numbers.begin(), numbers.end()).toSet(), expected);
        EXPECT_EQ(Stream<T>(numbers.begin(), numbers.end()).parallel(4).toSet(), expected);
        EXPECT_EQ(UBStream<T>(numbers.begin(), numbers.end()).toSet(), expected);
      }
    }
  }
}

TEST(UBStreamSources, setsOfAllIntegers) {
  checkSets<signed char>();
  checkSets<unsigned char>();
  checkSets<char>();
  checkSets<unsigned short>();
  checkSets<int>();
  checkSets<long>();
  checkSets<unsigned long>();
}

TEST(UBStreamSources, setsOfStrings) {
  using aalbatross::utils::streams::UBStream;
  std::vector<std::string> texts;
  for (int i = 0; i < 1000; i++) {
    texts.push_back("text " + std::to_string(i * 7 % 300));
  }
  EXPECT_EQ(UBStream<std::string>(texts.begin(), texts.end()).toSet(), std::set<std::string>(texts.begin(), texts.end()));
}
