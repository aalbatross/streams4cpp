#include <aalbatross/utils/streams/collectors.h>
#include <aalbatross/utils/streams/stream.h>
#include <aalbatross/utils/streams/ub_stream.h>

#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include <list>
#include <memory>
#include <numeric>
#include <string>
#include <type_traits>
#include <vector>

using namespace aalbatross::utils::streams;
using ::testing::ElementsAre;

namespace {
constexpr auto increment = [](int x) { return x + 1; };
constexpr auto isEven = [](int x) { return x % 2 == 0; };

std::vector<int> numbers(int first, int count) {
  std::vector<int> result(count);
  std::iota(result.begin(), result.end(), first);
  return result;
}

template<typename AnyStream>
struct TypedPipelines : public ::testing::Test {
  static AnyStream streamOf(std::vector<int> &data) { return AnyStream(data.begin(), data.end()); }
};
using BothStreams = ::testing::Types<Stream<int>, UBStream<int>>;
TYPED_TEST_SUITE(TypedPipelines, BothStreams);
}// namespace

TYPED_TEST(TypedPipelines, chainAllOperationsInOneExpression) {
  // more elements than a chunk has
  auto data = numbers(0, 5000);
  auto some = numbers(5, 50);
  const auto add = [](int a, int b) { return a + b; };
  size_t peeked = 0;
  auto result = this->streamOf(data)
                    .map(increment)
                    .filter([](int x) { return x % 3 != 0; })
                    .peek([&peeked](int) { ++peeked; })
                    .skip(2)
                    .skipWhile([](int x) { return x < 8; })
                    .takeWhile([](int x) { return x < 4500; })
                    .scan(0, [](int a, int b) { return (a + b) % 1000; })
                    .distinctUntilChanged()
                    .concatWith(this->streamOf(some))
                    .startWith(this->streamOf(some))
                    .zipWith(this->streamOf(some).repeat(100), add)
                    .index()
                    .map([](const auto &numbered) { return static_cast<int>(numbered.first) + numbered.second; })
                    .filter(isEven)
                    .defaultIfEmpty(7)
                    .takeUntil([](int x) { return x > 100000; })
                    .limit(1500)
                    .map([](int x) { return std::to_string(x); })
                    .filter([](const std::string &x) { return x.size() > 2; })
                    .toVector();

  // the same with loops
  std::vector<int> scanned;
  int total = 0;
  size_t position = 0;
  for (int x = 1; x < 4500; x++) {
    if (x % 3 != 0 && position++ >= 2 && x >= 8) {
      total = (total + x) % 1000;
      if (scanned.empty() || scanned.back() != total) {
        scanned.push_back(total);
      }
    }
  }
  std::vector<int> all(some);
  all.insert(all.end(), scanned.begin(), scanned.end());
  all.insert(all.end(), some.begin(), some.end());
  std::vector<std::string> expected;
  size_t kept = 0;
  for (size_t i = 0; i < all.size() && kept < 1500; i++) {
    const int x = all[i] + some[i % some.size()] + static_cast<int>(i);
    if (x % 2 == 0) {
      ++kept;
      if (std::to_string(x).size() > 2) {
        expected.push_back(std::to_string(x));
      }
    }
  }
  EXPECT_EQ(result, expected);
  EXPECT_GT(result.size(), 500);
  EXPECT_GT(peeked, 1000);
}

TYPED_TEST(TypedPipelines, storeAnyChainWithASimpleType) {
  struct Holder {
    TypeParam stream;
  };
  auto data = numbers(1, 6);
  auto stream = this->streamOf(data);
  Holder holder{stream.map(increment)};
  EXPECT_THAT(holder.stream.toVector(), ElementsAre(2, 3, 4, 5, 6, 7));
  holder.stream = holder.stream.filter(isEven);
  EXPECT_THAT(holder.stream.toVector(), ElementsAre(2, 4, 6));
  for (int i = 0; i < 3; i++) {
    holder.stream = holder.stream.map(increment);
  }
  EXPECT_THAT(holder.stream.toVector(), ElementsAre(5, 7, 9));

  std::vector<TypeParam> streams{stream.map(increment), stream.filter(isEven), stream};
  EXPECT_EQ(streams[0].sum() + streams[1].sum() + streams[2].sum(), 27 + 12 + 21);
  const auto choose = [&](bool isMapped) -> TypeParam {
    if (isMapped) {
      return stream.map(increment);
    }
    return stream.filter(isEven);
  };
  EXPECT_EQ(choose(true).count(), 6);
  EXPECT_EQ(choose(false).count(), 3);
}

TYPED_TEST(TypedPipelines, continueAndRepeatStoredChains) {
  auto data = numbers(1, 6);
  auto mapped = this->streamOf(data).map(increment);
  auto even = mapped.filter(isEven);
  EXPECT_EQ(even.count(), 3);
  EXPECT_EQ(mapped.count(), 6);
  EXPECT_THAT(even.toVector(), ElementsAre(2, 4, 6));
  EXPECT_THAT(even.toVector(), ElementsAre(2, 4, 6));
}

TEST(StreamInPlace, operationsDoNotModifyTheSource) {
  auto data = numbers(0, 5000);
  const auto original = data;
  auto stream = Stream<int>(data.begin(), data.end());
  stream.filter(isEven).map(increment).map(increment).toVector();
  stream.skip(3).limit(4000).map(increment).sum();
  stream.takeWhile([](int x) { return x < 3000; }).reverse().toVector();
  stream.sorted([](int a, int b) { return b < a; }).toVector();
  stream.forEach([](int x) { ++x; });
  EXPECT_EQ(data, original);

  std::vector<std::string> texts{"a", "bb", "a string too long to be stored in place", "c"};
  const auto originalTexts = texts;
  auto strings = Stream<std::string>(texts.begin(), texts.end());
  EXPECT_EQ(strings.filter([](const std::string &x) { return x.size() > 1; }).map([](std::string x) { return x + "!"; }).toVector().size(), 2);
  EXPECT_EQ(strings.toVector(), originalTexts);
  EXPECT_EQ(strings.toList().size(), 4);
  EXPECT_EQ(strings.max().value(), "c");
  EXPECT_EQ(strings.tail().value(), "c");
  strings.forEach([](std::string x) { x.clear(); });
  strings.skip(1).distinct().reverse().toVector();
  strings.parallel(2).filter([](const std::string &) { return true; }).toVector();
  EXPECT_EQ(texts, originalTexts);
}

TEST(StreamInPlace, keepTheParallelSetting) {
  auto data = numbers(0, 100000);
  Stream<int> stored = Stream<int>(data.begin(), data.end()).parallel(4).map(increment).filter(isEven);
  EXPECT_EQ(stored.count(), 50000);
  EXPECT_EQ(stored.map([](int x) { return static_cast<long long>(x); }).sum(), 2500050000LL);
  EXPECT_EQ(stored.toVector(), Stream<int>(data.begin(), data.end()).map(increment).filter(isEven).toVector());
}
