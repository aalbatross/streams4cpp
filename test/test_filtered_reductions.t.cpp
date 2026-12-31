#include <aalbatross/utils/streams/collectors.h>
#include <aalbatross/utils/streams/stream.h>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <functional>
#include <gtest/gtest.h>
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
  const auto change = [](int element) { return static_cast<TypeParam>(element / 3); };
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
