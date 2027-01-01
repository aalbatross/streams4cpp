#include <aalbatross/utils/streams/collectors.h>
#include <aalbatross/utils/streams/stream.h>
#include <aalbatross/utils/streams/ub_stream.h>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <functional>
#include <gtest/gtest.h>
#include <list>
#include <memory>
#include <numeric>
#include <random>
#include <stdexcept>
#include <string>
#include <vector>

using namespace aalbatross::utils::streams;

// count and sum right after a filter or a map do not store the elements first, so they need tests of their own
namespace {
template<typename T>
std::vector<T> randomNumbers(size_t size) {
  std::mt19937 random(42);
  std::vector<T> result;
  for (size_t i = 0; i < size; i++) {
    result.push_back(static_cast<T>(random() % 100));
  }
  return result;
}

template<typename T>
Stream<T> streamOf(const std::vector<T> &data) { return Stream<T>(data.begin(), data.end()); }
}// namespace

template<typename T>
class FilteredReduction : public testing::Test {};
using Numbers = testing::Types<bool, std::int8_t, unsigned char, short, int, unsigned, std::int64_t, size_t, float, double>;
TYPED_TEST_SUITE(FilteredReduction, Numbers);

TYPED_TEST(FilteredReduction, isTheSameAsALoop) {
  // around the size of a chunk, and with several chunks
  for (const size_t size : {0, 1, 2, 15, 16, 17, 2047, 2048, 2049, 5000, 20000}) {
    const auto data = randomNumbers<TypeParam>(size);
    for (const int limit : {0, 1, 50, 100}) {
      const auto isBelow = [limit](TypeParam element) { return static_cast<int>(element) < limit; };
      size_t count = 0;
      TypeParam sum{};
      for (const TypeParam element : data) {
        if (isBelow(element)) {
          ++count;
          sum = static_cast<TypeParam>(sum + element);
        }
      }
      EXPECT_EQ(streamOf(data).filter(isBelow).count(), count) << size << " " << limit;
      EXPECT_EQ(streamOf(data).filter(isBelow).sum(), sum) << size << " " << limit;
      EXPECT_EQ(streamOf(data).parallel(3).filter(isBelow).count(), count) << size << " " << limit;
      EXPECT_EQ(streamOf(data).parallel(3).filter(isBelow).sum(), sum) << size << " " << limit;
      const Stream<TypeParam> stored = streamOf(data).filter(isBelow);
      EXPECT_EQ(Stream<TypeParam>(stored).count(), count) << size << " " << limit;
      EXPECT_EQ(Stream<TypeParam>(stored).sum(), sum) << size << " " << limit;
    }
  }
}

TEST(FilteredReduction, callsThePredicateOnceForEveryElementInOrder) {
  const auto data = randomNumbers<int>(5000);
  std::vector<int> seen;
  const auto isEven = [&seen](int element) {
    seen.push_back(element);
    return element % 2 == 0;
  };
  streamOf(data).filter(isEven).count();
  EXPECT_EQ(seen, data);
  seen.clear();
  streamOf(data).filter(isEven).sum();
  EXPECT_EQ(seen, data);
}

TEST(FilteredReduction, worksAfterOtherOperations) {
  const auto data = randomNumbers<int>(10000);
  const auto isEven = [](int element) { return element % 2 == 0; };
  const auto isLarge = [](int element) { return element > 100; };
  const auto twice = [](int element) { return element * 2; };
  const auto expected = streamOf(data).filter(isEven).map(twice).filter(isLarge).toVector();
  const auto chain = [&] { return streamOf(data).filter(isEven).map(twice).filter(isLarge); };
  EXPECT_EQ(chain().count(), expected.size());
  EXPECT_EQ(chain().sum(), std::accumulate(expected.begin(), expected.end(), 0));
  EXPECT_EQ(chain().limit(7).count(), 7);
  EXPECT_EQ(chain().limit(7).sum(), std::accumulate(expected.begin(), expected.begin() + 7, 0));
  EXPECT_EQ(streamOf(data).limit(3000).filter(isEven).count(), streamOf(data).limit(3000).filter(isEven).toVector().size());
  EXPECT_EQ(streamOf(data).sorted([](int a, int b) { return a < b; }).filter(isEven).sum(), streamOf(data).filter(isEven).sum());
}

TEST(FilteredReduction, canRunAgain) {
  const auto data = randomNumbers<int>(3000);
  auto stream = streamOf(data).filter([](int element) { return element < 50; });
  EXPECT_EQ(stream.count(), stream.count());
  EXPECT_EQ(stream.sum(), stream.sum());
}

TEST(FilteredReduction, countsElementsThatAreNotNumbers) {
  const std::vector<std::string> words{"apple", "boy", "", "a long word that needs memory of its own"};
  EXPECT_EQ(streamOf(words).filter([](const std::string &word) { return word.size() > 3; }).count(), 2);
  EXPECT_EQ(streamOf(words).filter([](const std::string &word) { return word.size() > 3; }).sum(), "applea long word that needs memory of its own");
  EXPECT_EQ(words[0], "apple");
  // results of map that can only be moved
  const std::vector<int> data{1, 2, 3, 4, 5};
  EXPECT_EQ(streamOf(data).map([](int element) { return std::make_unique<int>(element); }).filter([](const std::unique_ptr<int> &element) { return *element > 2; }).count(), 3);
}

TEST(FilteredReduction, acceptsPredicatesThatDoNotReturnBool) {
  const std::vector<int> data{0, 1, 2, 3, 4, 5};
  EXPECT_EQ(streamOf(data).filter([](int element) { return element & 6; }).count(), 4);
  EXPECT_EQ(streamOf(data).filter([](int element) { return element & 6; }).sum(), 14);
}

TEST(FilteredReduction, passesOnExceptions) {
  const auto data = randomNumbers<int>(10000);
  const auto fails = [](int element) { return element == 99 ? throw std::runtime_error("failed") : true; };
  EXPECT_THROW(streamOf(data).filter(fails).count(), std::runtime_error);
  EXPECT_THROW(streamOf(data).parallel(4).filter(fails).sum(), std::runtime_error);
}

TYPED_TEST(FilteredReduction, collectsTheSameCount) {
  for (const size_t size : {0, 1, 2047, 2048, 2049, 20000}) {
    const auto data = randomNumbers<TypeParam>(size);
    const auto isBelow = [](TypeParam element) { return static_cast<int>(element) < 50; };
    const auto expected = static_cast<size_t>(std::count_if(data.begin(), data.end(), isBelow));
    EXPECT_EQ(streamOf(data).collect(Collectors::counting()), size);
    EXPECT_EQ(streamOf(data).filter(isBelow).collect(Collectors::counting()), expected);
    EXPECT_EQ(streamOf(data).parallel(3).filter(isBelow).collect(Collectors::counting()), expected);
  }
}

TYPED_TEST(FilteredReduction, addsUpResultsOfMapLikeALoop) {
  const auto change = [](int element) { return static_cast<TypeParam>(element % 100); };
  for (const size_t size : {0, 1, 2, 2047, 2048, 2049, 20000}) {
    const auto data = randomNumbers<int>(size);
    TypeParam sum{};
    for (const int element : data) {
      sum = static_cast<TypeParam>(sum + change(element));
    }
    EXPECT_EQ(streamOf(data).map(change).sum(), sum) << size;
    EXPECT_EQ(streamOf(data).parallel(3).map(change).sum(), sum) << size;
    EXPECT_EQ(streamOf(data).map([](int element) { return element; }).map(change).sum(), sum) << size;
    EXPECT_EQ((Stream<TypeParam, int>(streamOf(data).map(change)).sum()), sum) << size;
    EXPECT_EQ(streamOf(data).map(change).count(), size);
    EXPECT_EQ(streamOf(data).parallel(3).map(change).count(), size);
  }
}

TEST(MappedReduction, addsFloatingPointNumbersInOrder) {
  std::mt19937 random(42);
  std::vector<int> data(10000);
  std::generate(data.begin(), data.end(), [&] { return static_cast<int>(random() % 100000) - 50000; });
  const auto change = [](int element) { return element / 7.0; };
  const std::vector<double> stored = streamOf(data).map(change).toVector();
  double sum = 0;
  for (const double element : stored) {
    sum += element;
  }
  EXPECT_EQ(streamOf(data).map(change).sum(), sum);
  const auto alsoParallel = [&] { return streamOf(data).parallel(3).map(change).sum(); };
  EXPECT_EQ(alsoParallel(), alsoParallel());
  EXPECT_NEAR(alsoParallel(), sum, 1e-6);
  EXPECT_FALSE(std::signbit(streamOf(std::vector<double>{-0.0, -0.0}).sum()));
  EXPECT_TRUE(std::isnan(streamOf(data).map([](int element) { return element > 0 ? 0.0 : std::nan(""); }).sum()));
}

TEST(MappedReduction, callsTheFunctionOnceForEveryElementInOrder) {
  const auto data = randomNumbers<int>(5000);
  std::vector<int> seen;
  const auto twice = [&seen](int element) {
    seen.push_back(element);
    return element * 2;
  };
  const int sum = std::accumulate(data.begin(), data.end(), 0) * 2;
  EXPECT_EQ(streamOf(data).map(twice).sum(), sum);
  EXPECT_EQ(seen, data);
  seen.clear();
  EXPECT_EQ(streamOf(data).map(twice).count(), data.size());
  EXPECT_EQ(seen, data);
  seen.clear();
  EXPECT_EQ(streamOf(data).map(twice).collect(Collectors::counting()), data.size());
  EXPECT_EQ(seen, data);
}

int threeTimes(int element) { return element * 3; }

TEST(MappedReduction, acceptsNamesOfFunctionsAndFunctionObjects) {
  const auto data = randomNumbers<int>(5000);
  const int sum = std::accumulate(data.begin(), data.end(), 0) * 3;
  int (*const pointer)(int) = threeTimes;
  const std::function<int(int)> function = threeTimes;
  EXPECT_EQ(streamOf(data).map(threeTimes).sum(), sum);
  EXPECT_EQ(streamOf(data).map(&threeTimes).sum(), sum);
  EXPECT_EQ(streamOf(data).map(pointer).sum(), sum);
  EXPECT_EQ(streamOf(data).map(function).sum(), sum);
  EXPECT_EQ(streamOf(data).parallel(3).map(threeTimes).sum(), sum);
  EXPECT_EQ(streamOf(data).map(threeTimes).count(), data.size());
}

TEST(MappedReduction, onlyCallsTheFunctionForMatches) {
  const std::vector<int> data{4, 0, 2, 0, 1};
  const auto divide = [](int element) { return element == 0 ? throw std::runtime_error("division by zero") : 4 / element; };
  EXPECT_EQ(streamOf(data).filter([](int element) { return element != 0; }).map(divide).sum(), 7);
  EXPECT_EQ(streamOf(data).filter([](int element) { return element != 0; }).map(divide).count(), 3);
  EXPECT_THROW(streamOf(data).map(divide).sum(), std::runtime_error);
  EXPECT_THROW(streamOf(data).parallel(2).map(divide).sum(), std::runtime_error);
}

TEST(MappedReduction, worksForOtherElementsAndLimits) {
  const std::vector<std::string> words{"apple", "boy", "", "a long word that needs memory of its own"};
  EXPECT_EQ(streamOf(words).map([](const std::string &word) { return word.size(); }).sum(), 48);
  EXPECT_EQ(streamOf(words).map([](std::string word) { return std::move(word).size(); }).sum(), 48);
  EXPECT_EQ(words[0], "apple");
  EXPECT_EQ(streamOf(words).map([](const std::string &word) { return word + "!"; }).map([](std::string word) { return word.size(); }).sum(), 52);
  EXPECT_EQ(streamOf(words).map([](const std::string &word) { return word + "!"; }).sum(), "apple!boy!!a long word that needs memory of its own!");
  EXPECT_EQ(streamOf(words).limit(2).map([](const std::string &word) { return word.size(); }).sum(), 8);
  EXPECT_EQ(streamOf(words).map([](const std::string &word) { return word.size(); }).limit(2).sum(), 8);
  EXPECT_EQ(streamOf(words).filter([](const std::string &word) { return !word.empty(); }).collect(Collectors::counting()), 3);
}

template<typename T>
class UBFilteredReduction : public testing::Test {};
TYPED_TEST_SUITE(UBFilteredReduction, Numbers);

TYPED_TEST(UBFilteredReduction, isTheSameAsALoop) {
  const auto isOdd = [](TypeParam element) { return static_cast<int>(element) % 2 != 0; };
  for (const size_t size : {0, 1, 2, 1000}) {
    const auto data = randomNumbers<TypeParam>(size);
    const std::list<TypeParam> list(data.begin(), data.end());
    for (const int limit : {0, 1, 50, 100}) {
      const auto isBelow = [limit](TypeParam element) { return static_cast<int>(element) < limit; };
      size_t count = 0;
      size_t countOdd = 0;
      TypeParam sum{};
      TypeParam sumOdd{};
      for (const TypeParam element : data) {
        if (isBelow(element)) {
          ++count;
          sum = static_cast<TypeParam>(sum + element);
          if (isOdd(element)) {
            ++countOdd;
            sumOdd = static_cast<TypeParam>(sumOdd + element);
          }
        }
      }
      for (UBStream<TypeParam> stream : {UBStream<TypeParam>(data.begin(), data.end()), UBStream<TypeParam>(list.begin(), list.end())}) {
        EXPECT_EQ(stream.filter(isBelow).count(), count) << size << " " << limit;
        EXPECT_EQ(stream.filter(isBelow).sum(), sum) << size << " " << limit;
        EXPECT_EQ(stream.filter(isBelow).collect(Collectors::counting()), count) << size << " " << limit;
        EXPECT_EQ(stream.filter(isBelow).filter(isOdd).count(), countOdd) << size << " " << limit;
        EXPECT_EQ(stream.filter(isBelow).filter(isOdd).sum(), sumOdd) << size << " " << limit;
        EXPECT_EQ(UBStream<TypeParam>(stream.filter(isBelow)).filter(isOdd).sum(), sumOdd) << size << " " << limit;
      }
    }
  }
}

TEST(UBFilteredReduction, onlyAsksLaterFiltersAboutMatches) {
  const std::vector<int> data{4, 0, 2, 0, 1};
  UBStream<int> stream(data.begin(), data.end());
  std::vector<int> first;
  std::vector<int> second;
  const auto filtered = [&] {
    return stream.filter([&first](int element) { first.push_back(element); return element != 0; }).filter([&second](int element) { second.push_back(element); return 4 / element > 1; });
  };
  EXPECT_EQ(filtered().count(), 2);
  EXPECT_EQ(first, data);
  EXPECT_EQ(second, (std::vector<int>{4, 2, 1}));
  EXPECT_EQ(filtered().sum(), 3);
  EXPECT_THROW(stream.filter([](int element) { return element != 0 ? true : throw std::runtime_error("failed"); }).count(), std::runtime_error);
}

TEST(UBFilteredReduction, worksWithOtherOperations) {
  const auto isEven = [](int element) { return element % 2 == 0; };
  auto numbers = UBStream<int>::range(0);
  EXPECT_EQ(numbers.limit(10).filter(isEven).sum(), 20);
  EXPECT_EQ(numbers.filter(isEven).limit(10).sum(), 90);
  EXPECT_EQ(numbers.filter(isEven).takeWhile([](int element) { return element < 9; }).filter([](int element) { return element > 2; }).count(), 3);
  EXPECT_EQ(numbers.limit(5).filter(isEven).repeat(1).filter(isEven).count(), 6);
  EXPECT_EQ(numbers.limit(5).concatWith(numbers.limit(3)).filter(isEven).count(), 5);
  EXPECT_EQ(numbers.limit(5).filter([](int element) { return element > 9; }).defaultIfEmpty(7).filter([](int element) { return element == 7; }).sum(), 7);
  EXPECT_EQ(numbers.limit(6).zipWith(numbers.skip(1), [](int a, int b) { return a * b; }).filter([](int element) { return element > 2; }).sum(), 68);
}

TEST(UBFilteredReduction, acceptsFunctionsWithAState) {
  const std::vector<int> data{1, 2, 3, 4, 5, 6};
  UBStream<int> stream(data.begin(), data.end());
  EXPECT_EQ(stream.filter([position = 0](int) mutable { return position++ % 2 == 0; }).sum(), 9);
  EXPECT_EQ(stream.filter([](int element) { return element & 4; }).count(), 3);
  EXPECT_EQ(stream.filter([](int element) { return element & 4; }).toVector(), (std::vector<int>{4, 5, 6}));
  const std::vector<std::string> words{"apple", "boy", ""};
  EXPECT_EQ(UBStream<std::string>(words.begin(), words.end()).filter([](const std::string &word) { return !word.empty(); }).count(), 2);
  EXPECT_EQ(UBStream<std::string>(words.begin(), words.end()).filter([](const std::string &word) { return !word.empty(); }).sum(), "appleboy");
}

TEST(UBRange, readsNoMoreThanNeeded) {
  std::vector<int> seen;
  auto numbers = UBStream<int>::range(5).peek([&seen](int element) { seen.push_back(element); });
  EXPECT_EQ(numbers.limit(3).sum(), 18);
  EXPECT_EQ(seen, (std::vector<int>{5, 6, 7}));
  seen.clear();
  EXPECT_EQ(numbers.find([](int element) { return element > 6; }), 7);
  EXPECT_EQ(seen, (std::vector<int>{5, 6, 7}));
}

TEST(UBRange, knowsItsPositionAfterStopping) {
  aalbatross::utils::iterators::RangeIterator<int> range(0, 6);
  int sum = 0;
  const auto untilThree = [&sum](int element) {
    sum += element;
    return element < 3;
  };
  range.passRemaining(untilThree);
  EXPECT_EQ(sum, 6);
  EXPECT_EQ(range.remaining(), (std::vector<int>{4, 5}));
  range.reset();
  const auto fails = [](int element) { return element < 2 ? true : throw std::runtime_error("failed"); };
  EXPECT_THROW(range.passRemaining(fails), std::runtime_error);
  EXPECT_EQ(range.remaining(), (std::vector<int>{3, 4, 5}));
  EXPECT_EQ(UBStream<signed char>::range(-128).count(), 256);
  EXPECT_EQ(UBStream<signed char>::range(100).sum(), static_cast<signed char>(3178));
}

// maps before a map or a filter do not store their results either
TYPED_TEST(FilteredReduction, chainsOfMapsAndFiltersAreTheSameAsALoop) {
  const auto add = [](TypeParam element) { return static_cast<TypeParam>(element + 1); };
  const auto half = [](TypeParam element) { return static_cast<double>(element) / 2; };
  const auto shorten = [](double element) { return static_cast<short>(element * 3); };
  const auto isOdd = [](auto element) { return static_cast<int>(element) % 2 != 0; };
  // around the size of a block and of a chunk
  for (const size_t size : {0, 1, 31, 32, 33, 64, 65, 2047, 2048, 2049, 5000}) {
    const auto data = randomNumbers<TypeParam>(size);
    std::vector<TypeParam> added;
    std::vector<short> shortened;
    std::vector<double> halvesOfOdd;
    double sumOfHalves = 0;
    for (const TypeParam element : data) {
      added.push_back(add(add(element)));
      shortened.push_back(shorten(half(element)));
      sumOfHalves += half(element);
      if (isOdd(add(element))) {
        halvesOfOdd.push_back(half(add(element)));
      }
    }
    const auto oddShorts = static_cast<size_t>(std::count_if(shortened.begin(), shortened.end(), isOdd));
    for (const size_t threads : {1, 3}) {
      const auto stream = streamOf(data).parallel(threads);
      EXPECT_EQ(Stream<TypeParam>(stream).map(add).map(add).toVector(), added) << size;
      EXPECT_EQ(Stream<TypeParam>(stream).map(half).map(shorten).toVector(), shortened) << size;
      EXPECT_EQ(Stream<TypeParam>(stream).map(half).map(shorten).filter(isOdd).count(), oddShorts) << size;
      EXPECT_EQ(Stream<TypeParam>(stream).map(add).filter(isOdd).map(half).toVector(), halvesOfOdd) << size;
      EXPECT_EQ(Stream<TypeParam>(stream).map(half).sum(), sumOfHalves) << size;// exact for halves of small numbers
    }
  }
}

TEST(MappedChunks, functionsAreCalledOncePerElementAndOnlyForMatches) {
  const auto data = randomNumbers<std::int64_t>(5000);
  const auto matches = std::count_if(data.begin(), data.end(), [](auto element) { return element >= 50; });
  size_t first = 0;
  size_t second = 0;
  size_t tested = 0;
  size_t last = 0;
  auto stream = streamOf(data)
                    .map([&](std::int64_t element) { ++first; return element; })
                    .map([&](std::int64_t element) { ++second; return static_cast<double>(element); })
                    .filter([&](double element) { ++tested; return element >= 50; })
                    .map([&](double element) { ++last; return element; });
  for (size_t use = 1; use <= 3; use++) {
    if (use == 1) {
      stream.sum();
    } else if (use == 2) {
      EXPECT_EQ(stream.count(), matches);
    } else {
      EXPECT_EQ(stream.toVector().size(), matches);
    }
    EXPECT_EQ(first, use * data.size());
    EXPECT_EQ(second, use * data.size());
    EXPECT_EQ(tested, use * data.size());
    EXPECT_EQ(last, use * matches);
  }
}
