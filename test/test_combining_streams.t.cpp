#include <aalbatross/utils/streams/collectors.h>
#include <aalbatross/utils/streams/processor.h>
#include <aalbatross/utils/streams/stream.h>
#include <aalbatross/utils/streams/ub_stream.h>

#include <algorithm>
#include <cstdint>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include <iterator>
#include <limits>
#include <list>
#include <memory>
#include <numeric>
#include <optional>
#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

using namespace aalbatross::utils;
using streams::Stream;
using streams::UBStream;
using ::testing::ElementsAre;
using ::testing::IsEmpty;
using ::testing::Pair;

namespace {
/// Endless numbers that cannot be read at two positions at the same time.
struct CountingSource final : public iterators::Iterator<int> {
  bool hasNext() override {
    ++read;
    return true;
  }
  std::optional<int> next() override { return read; }
  void reset() override { read = 0; }
  int read = 0;
};

std::vector<int> numbers(int count) {
  std::vector<int> result(count);
  std::iota(result.begin(), result.end(), 0);
  return result;
}

/// Runs a check with both kinds of streams, twice, as streams can be used again.
template<typename T, typename Check>
void withBothStreams(std::vector<T> data, const Check &check) {
  const auto original = data;
  auto bounded = Stream<T>(data.begin(), data.end());
  auto unbounded = UBStream<T>(data.begin(), data.end());
  for (int i = 0; i < 2; i++) {
    check(bounded);
    check(unbounded);
  }
  EXPECT_EQ(data, original);
}

/// Checks a stream twice.
template<typename AnyStream, typename Matcher>
void expectTwice(AnyStream stream, const Matcher &matcher) {
  EXPECT_THAT(stream.toVector(), matcher);
  EXPECT_THAT(stream.toVector(), matcher);
}

/// A stream whose elements are pulled one at a time, as the second stream of zipWith is.
template<typename AnyStream>
auto pulled(AnyStream stream) {
  return UBStream<int>::range(0).zipWith(stream, [](int, const auto &element) { return element; });
}
}// namespace

TEST(CombiningStreams, TakeUntil) {
  withBothStreams<int>({1, 2, 5, 1, 7}, [](auto &stream) {
    EXPECT_THAT(stream.takeUntil([](int x) { return x == 5; }).toVector(), ElementsAre(1, 2, 5));
    EXPECT_THAT(stream.takeUntil([](int) { return true; }).toVector(), ElementsAre(1));
    EXPECT_THAT(stream.takeUntil([](int) { return false; }).toVector(), ElementsAre(1, 2, 5, 1, 7));
  });
  withBothStreams<int>({}, [](auto &stream) { EXPECT_EQ(stream.takeUntil([](int) { return true; }).count(), 0); });
}

TEST(CombiningStreams, ConcatWithAndStartWith) {
  std::list<std::string> more{"x", "yy"};
  withBothStreams<std::string>({"a", "bb"}, [&](auto &stream) {
    using AnyStream = std::decay_t<decltype(stream)>;
    AnyStream other(more.begin(), more.end());
    EXPECT_THAT(stream.concatWith(other).toVector(), ElementsAre("a", "bb", "x", "yy"));
    EXPECT_THAT(stream.startWith(other).toVector(), ElementsAre("x", "yy", "a", "bb"));
    EXPECT_THAT(stream.startWith("n").toVector(), ElementsAre("n", "a", "bb"));
    EXPECT_THAT(stream.startWith("n", std::string("m")).toVector(), ElementsAre("n", "m", "a", "bb"));
    EXPECT_THAT(stream.startWith("n").startWith("m").limit(3).toVector(), ElementsAre("m", "n", "a"));
    // one that reads the same source, also in part
    EXPECT_THAT(stream.concatWith(stream).toVector(), ElementsAre("a", "bb", "a", "bb"));
    EXPECT_THAT(stream.startWith(stream.limit(1)).toVector(), ElementsAre("a", "a", "bb"));
    EXPECT_THAT(stream.limit(1).concatWith(stream.skip(1)).concatWith(stream).toVector(), ElementsAre("a", "bb", "a", "bb"));
    // different types of sources, and operations on both and the result
    const auto size = [](const std::string &text) { return static_cast<int>(text.size()); };
    std::vector<int> data{7, 8};
    auto sizes = stream.map(size);
    auto combined = sizes.concatWith(other.map(size).filter([](int x) { return x > 1; })).map([](int x) { return x * 10; });
    EXPECT_THAT(combined.toVector(), ElementsAre(10, 20, 20));
    EXPECT_THAT(combined.repeat(1).skip(2).toVector(), ElementsAre(20, 10, 20, 20));
    const auto nothing = stream.filter([](const std::string &) { return false; });
    EXPECT_THAT(stream.concatWith(nothing).toVector(), ElementsAre("a", "bb"));
    EXPECT_THAT(stream.startWith(nothing).toVector(), ElementsAre("a", "bb"));
    EXPECT_THAT(stream.limit(0).concatWith(nothing).toVector(), IsEmpty());
  });
}

TEST(CombiningStreams, ConcatDoesNotReadTheOtherStreamEarly) {
  auto first = std::make_shared<CountingSource>();
  auto second = std::make_shared<CountingSource>();
  auto stream = UBStream<int>{std::shared_ptr<iterators::Iterator<int>>(first)};
  auto other = UBStream<int>{std::shared_ptr<iterators::Iterator<int>>(second)};
  auto combined = stream.limit(3).concatWith(other);
  expectTwice(combined.limit(3), ElementsAre(1, 2, 3));
  EXPECT_EQ(second->read, 0);
  expectTwice(combined.limit(5), ElementsAre(1, 2, 3, 1, 2));
  EXPECT_EQ(second->read, 2);
  EXPECT_EQ(first->read, 3);
  // the same source one after the other needs no second position
  expectTwice(stream.limit(2).concatWith(stream.skip(5).limit(2)), ElementsAre(1, 2, 6, 7));
  expectTwice(stream.limit(2).startWith(stream.limit(1)), ElementsAre(1, 1, 2));
}

TEST(CombiningStreams, ZipWith) {
  std::list<int> more{10, 20, 30, 40};
  withBothStreams<std::string>({"a", "b", "c"}, [](auto &stream) {
    auto other = stream.filter([](const std::string &) { return false; });
    EXPECT_EQ(stream.zipWith(other).count(), 0);
    EXPECT_EQ(other.zipWith(stream).count(), 0);
  });
  std::vector<std::string> names{"a", "b", "c"};
  const auto check = [&](auto stream, auto other) {
    const auto join = [](const std::string &name, int x) { return name + std::to_string(x); };
    expectTwice(stream.zipWith(other), ElementsAre(Pair("a", 10), Pair("b", 20), Pair("c", 30)));
    expectTwice(other.zipWith(stream), ElementsAre(Pair(10, "a"), Pair(20, "b"), Pair(30, "c")));
    expectTwice(stream.zipWith(other, join), ElementsAre("a10", "b20", "c30"));
    expectTwice(stream.skip(1).zipWith(other.filter([](int x) { return x != 20; }).skip(1), join), ElementsAre("b30", "c40"));
    // the same source at different positions
    expectTwice(other.zipWith(other.skip(1), [](int a, int b) { return b - a; }), ElementsAre(10, 10, 10));
    expectTwice(other.skip(1).zipWith(other), ElementsAre(Pair(20, 10), Pair(30, 20), Pair(40, 30)));
    expectTwice(stream.zipWith(other).zipWith(stream).map([](const auto &x) { return x.first.first + x.second; }), ElementsAre("aa", "bb", "cc"));
    expectTwice(stream.zipWith(stream.zipWith(other, join)).map([](const auto &x) { return x.first + x.second; }), ElementsAre("aa10", "bb20", "cc30"));
    EXPECT_EQ(stream.zipWith(other).collect(streams::Collectors::counting()), 3);
  };
  check(Stream<std::string>(names.begin(), names.end()), Stream<int>(more.begin(), more.end()));
  check(UBStream<std::string>(names.begin(), names.end()), UBStream<int>(more.begin(), more.end()));
}

TEST(CombiningStreams, ZipReadsOnlyWhatIsNeeded) {
  auto first = std::make_shared<CountingSource>();
  auto second = std::make_shared<CountingSource>();
  auto stream = UBStream<int>{std::shared_ptr<iterators::Iterator<int>>(first)};
  auto other = UBStream<int>{std::shared_ptr<iterators::Iterator<int>>(second)};
  const auto add = [](int a, int b) { return a + b; };
  // both are endless, and the second one has operations with a state
  auto zipped = stream.zipWith(other.skip(2).filter([](int x) { return x % 2 == 0; }).scan(0, add), add);
  expectTwice(zipped.limit(3), ElementsAre(5, 12, 21));
  EXPECT_EQ(first->read, 3);
  EXPECT_EQ(second->read, 8);
  expectTwice(stream.zipWith(other.limit(2), add), ElementsAre(2, 4));
  EXPECT_EQ(first->read, 3);// one more, to see that the other stream has ended
  EXPECT_EQ(second->read, 2);
}

TEST(CombiningStreams, ZipRejectsASourceItCannotReadTwice) {
  auto source = std::make_shared<CountingSource>();
  auto stream = UBStream<int>{std::shared_ptr<iterators::Iterator<int>>(source)};
  auto other = UBStream<int>::range(0);
  EXPECT_THROW(stream.zipWith(stream), std::invalid_argument);
  EXPECT_THROW(stream.map([](int x) { return x; }).zipWith(stream.skip(1)), std::invalid_argument);
  EXPECT_THROW(stream.zipWith(other.concatWith(stream)), std::invalid_argument);
  EXPECT_THROW(other.zipWith(stream).index().zipWith(stream), std::invalid_argument);
  EXPECT_THROW(other.startWith(stream).limit(3).repeat().zipWith(stream), std::invalid_argument);
  EXPECT_NO_THROW(other.zipWith(other));

  std::istringstream text("a b c");
  std::istream_iterator<std::string> begin(text);
  std::istream_iterator<std::string> end;
  auto words = UBStream<std::string>(begin, end);
  EXPECT_THROW(words.zipWith(words), std::invalid_argument);
  EXPECT_THAT(words.zipWith(UBStream<int>::range(1)).toVector(), ElementsAre(Pair("a", 1), Pair("b", 2), Pair("c", 3)));
}

TEST(CombiningStreams, StreamsOfProcessorsCannotBePulled) {
  std::vector<int> data{1, 2, 3};
  auto source = std::make_shared<iterators::ListIterator<std::vector<int>::iterator>>(data.begin(), data.end());
  auto stream = UBStream<int, int, int>({std::make_shared<streams::SkipProcessor<int>>(1)}, source);
  EXPECT_THAT(stream.zipWith(UBStream<int>::range(0)).toVector(), ElementsAre(Pair(2, 0), Pair(3, 1)));
  EXPECT_THROW(UBStream<int>::range(0).zipWith(stream).toVector(), std::logic_error);
}

TEST(CombiningStreams, IndexAndDefaultIfEmpty) {
  withBothStreams<std::string>({"a", "b"}, [](auto &stream) {
    EXPECT_THAT(stream.index().toVector(), ElementsAre(Pair(0, "a"), Pair(1, "b")));
    EXPECT_THAT(stream.skip(1).index().toVector(), ElementsAre(Pair(0, "b")));
    EXPECT_THAT(stream.defaultIfEmpty("none").toVector(), ElementsAre("a", "b"));
    EXPECT_THAT(stream.limit(1).defaultIfEmpty("none").toVector(), ElementsAre("a"));
    EXPECT_THAT(stream.filter([](const std::string &) { return false; }).defaultIfEmpty("none").toVector(), ElementsAre("none"));
    EXPECT_THAT(stream.limit(0).defaultIfEmpty("none").map([](const std::string &x) { return x + "!"; }).toVector(), ElementsAre("none!"));
    EXPECT_THAT(stream.defaultIfEmpty("none").limit(0).toVector(), IsEmpty());
    EXPECT_EQ(stream.defaultIfEmpty("none").head(), "a");
  });
  withBothStreams<int>({}, [](auto &stream) {
    EXPECT_EQ(stream.index().count(), 0);
    EXPECT_THAT(stream.defaultIfEmpty(4).toVector(), ElementsAre(4));
  });
}

TEST(CombiningStreams, Repeat) {
  withBothStreams<int>({1, 2}, [](auto &stream) {
    EXPECT_THAT(stream.repeat(0).toVector(), ElementsAre(1, 2));
    EXPECT_THAT(stream.repeat(2).toVector(), ElementsAre(1, 2, 1, 2, 1, 2));
    EXPECT_THAT(stream.repeat().limit(5).toVector(), ElementsAre(1, 2, 1, 2, 1));
    EXPECT_THAT(stream.skip(1).repeat(1).repeat(1).toVector(), ElementsAre(2, 2, 2, 2));
    EXPECT_THAT(stream.concatWith(stream).repeat(1).count(), 8);
    EXPECT_EQ(stream.filter([](int) { return false; }).repeat().count(), 0);
  });
}

TEST(CombiningStreams, Range) {
  const auto check = [](auto type) {
    using AnyStream = typename decltype(type)::type;
    expectTwice(AnyStream::range(3, 6), ElementsAre(3, 4, 5));
    expectTwice(AnyStream::range(-2, 1), ElementsAre(-2, -1, 0));
    expectTwice(AnyStream::range(3, 3), IsEmpty());
    expectTwice(AnyStream::range(3, 2), IsEmpty());
    expectTwice(AnyStream::range(5).limit(2), ElementsAre(5, 6));
    expectTwice(AnyStream::range(5).skip(5000).limit(2), ElementsAre(5005, 5006));
    expectTwice(AnyStream::range(std::numeric_limits<int>::max() - 1), ElementsAre(std::numeric_limits<int>::max() - 1, std::numeric_limits<int>::max()));
    EXPECT_EQ(AnyStream::range(std::numeric_limits<int>::min(), std::numeric_limits<int>::max()).head(), std::numeric_limits<int>::min());
    EXPECT_EQ(AnyStream::range(0, 5000).map([](int x) { return x * 2L; }).sum(), 24995000);
  };
  check(std::common_type<Stream<int>>());
  check(std::common_type<UBStream<int>>());
  using Limits = std::numeric_limits<std::uint64_t>;
  expectTwice(UBStream<std::uint64_t>::range(Limits::max()), ElementsAre(Limits::max()));
  EXPECT_EQ(UBStream<std::uint64_t>::range(0).head(), 0);
  expectTwice(UBStream<std::int64_t>::range(std::numeric_limits<std::int64_t>::min()).limit(1), ElementsAre(std::numeric_limits<std::int64_t>::min()));
  expectTwice(Stream<unsigned char>::range(254), ElementsAre(254, 255));

  iterators::RangeIterator<int> iterator(1, 3);
  EXPECT_TRUE(iterator.hasNext());
  EXPECT_EQ(iterator.next(), 1);
  EXPECT_TRUE(iterator.hasNext());
  EXPECT_EQ(iterator.next(), 2);
  EXPECT_FALSE(iterator.hasNext());
}

TEST(CombiningStreams, Generate) {
  const auto check = [](auto type) {
    using AnyStream = typename decltype(type)::type;
    // starts over with the initial values
    expectTwice(AnyStream::generate([a = 0U, b = 1U]() mutable {
                  const auto result = static_cast<int>(a);// Stream calculates more numbers than needed, which overflow
                  a = std::exchange(b, a + b);
                  return result;
                }).limit(8),
                ElementsAre(0, 1, 1, 2, 3, 5, 8, 13));
    expectTwice(AnyStream::generate([n = 3]() mutable { return n > 0 ? std::optional<int>(n--) : std::nullopt; }), ElementsAre(3, 2, 1));
    expectTwice(AnyStream::generate([]() -> std::optional<int> { return std::nullopt; }), IsEmpty());
    expectTwice(AnyStream::generate([] { return 7; }).limit(2), ElementsAre(7, 7));
  };
  check(std::common_type<Stream<int>>());
  check(std::common_type<UBStream<int>>());
  expectTwice(UBStream<std::string>::generate([] { return "a"; }).limit(2), ElementsAre("a", "a"));

  int calls = 0;
  auto counted = UBStream<int>::generate([&calls] { return ++calls; });
  EXPECT_THAT(counted.takeUntil([](int x) { return x == 3; }).toVector(), ElementsAre(1, 2, 3));
  EXPECT_EQ(calls, 3);
  // not called again after it has ended the stream
  calls = 0;
  auto ending = UBStream<int>::generate([&calls]() -> std::optional<int> { return ++calls == 2 ? std::nullopt : std::optional<int>(calls); });
  EXPECT_THAT(ending.concatWith(UBStream<int>::range(0, 1)).toVector(), ElementsAre(1, 0));
  EXPECT_EQ(calls, 2);
}

TEST(CombiningStreams, Buffer) {
  auto stream = UBStream<int>::range(1, 6);
  expectTwice(stream.buffer(2), ElementsAre(ElementsAre(1, 2), ElementsAre(3, 4), ElementsAre(5)));
  expectTwice(stream.buffer(5), ElementsAre(ElementsAre(1, 2, 3, 4, 5)));
  expectTwice(stream.buffer(9), ElementsAre(ElementsAre(1, 2, 3, 4, 5)));
  expectTwice(stream.buffer(3, 2), ElementsAre(ElementsAre(1, 2, 3), ElementsAre(3, 4, 5), ElementsAre(5)));
  expectTwice(stream.buffer(3, 1), ElementsAre(ElementsAre(1, 2, 3), ElementsAre(2, 3, 4), ElementsAre(3, 4, 5), ElementsAre(4, 5), ElementsAre(5)));
  expectTwice(stream.buffer(1, 2), ElementsAre(ElementsAre(1), ElementsAre(3), ElementsAre(5)));
  expectTwice(stream.buffer(2, 3), ElementsAre(ElementsAre(1, 2), ElementsAre(4, 5)));
  expectTwice(stream.limit(0).buffer(2), IsEmpty());
  EXPECT_THROW(stream.buffer(0), std::invalid_argument);
  EXPECT_THROW(stream.buffer(2, 0), std::invalid_argument);
  EXPECT_THROW(stream.sliding(0), std::invalid_argument);
  EXPECT_THROW(stream.fixed(0), std::invalid_argument);
  EXPECT_THROW(streams::SlidingWindowProcessor<int>(0), std::invalid_argument);
  EXPECT_THROW(streams::FixedWindowProcessor<int>(0), std::invalid_argument);

  auto source = std::make_shared<CountingSource>();
  auto endless = UBStream<int>{std::shared_ptr<iterators::Iterator<int>>(source)};
  expectTwice(endless.buffer(3).limit(1), ElementsAre(ElementsAre(1, 2, 3)));
  EXPECT_EQ(source->read, 3);
  // the rest is passed on if an operation before it ends the stream
  expectTwice(endless.limit(4).buffer(3).map([](const auto &block) { return block.size(); }), ElementsAre(3, 1));
}

TEST(CombiningStreams, BufferUntilAndWhile) {
  std::vector<std::string> lines{"", "a", "b", "", "", "c"};
  auto stream = UBStream<std::string>(lines.begin(), lines.end());
  const auto blank = [](const std::string &line) { return line.empty(); };
  const auto text = [](const std::string &line) { return !line.empty(); };
  expectTwice(stream.bufferUntil(blank), ElementsAre(ElementsAre(""), ElementsAre("a", "b", ""), ElementsAre(""), ElementsAre("c")));
  expectTwice(stream.bufferUntil(blank, true), ElementsAre(ElementsAre("", "a", "b"), ElementsAre(""), ElementsAre("", "c")));
  expectTwice(stream.bufferWhile(text), ElementsAre(ElementsAre("a", "b"), ElementsAre("c")));
  expectTwice(stream.bufferWhile(blank), ElementsAre(ElementsAre(""), ElementsAre("", "")));
  expectTwice(stream.bufferWhile(text).limit(1), ElementsAre(ElementsAre("a", "b")));
  expectTwice(stream.limit(0).bufferUntil(blank), IsEmpty());
  expectTwice(stream.limit(0).bufferWhile(blank), IsEmpty());

  auto source = std::make_shared<CountingSource>();
  auto endless = UBStream<int>{std::shared_ptr<iterators::Iterator<int>>(source)};
  expectTwice(endless.bufferUntil([](int x) { return x % 3 == 0; }).limit(2), ElementsAre(ElementsAre(1, 2, 3), ElementsAre(4, 5, 6)));
  EXPECT_EQ(source->read, 6);
}

TEST(CombiningStreams, PulledStreamsGiveTheSameResults) {
  const auto data = numbers(50);
  UBStream<int> stream(data.begin(), data.end());
  const auto check = [](auto tested) {
    const auto expected = tested.toVector();
    expectTwice(pulled(tested), ::testing::ContainerEq(expected));
    expectTwice(pulled(tested.limit(3)), ::testing::ContainerEq(tested.limit(3).toVector()));
  };
  const auto low = [](int x) { return x % 20 < 7; };
  const auto add = [](int a, int b) { return a + b; };
  check(stream);
  check(stream.map([](int x) { return std::to_string(x); }));
  check(stream.filter(low));
  check(stream.limit(0));
  check(stream.limit(7));
  check(stream.skip(45));
  check(stream.skip(60));
  check(stream.takeWhile(low));
  check(stream.takeUntil([](int x) { return x == 9; }));
  check(stream.skipWhile(low));
  check(stream.scan(3, add));
  check(stream.map([](int x) { return x / 7; }).distinctUntilChanged());
  check(stream.peek([](int) {}));
  check(stream.sliding(4));
  check(stream.fixed(4));
  check(stream.fixed(4).flatten([](int x) { return x + 1; }));
  check(stream.buffer(4));
  check(stream.buffer(4, 3));
  check(stream.buffer(2, 5));
  check(stream.bufferUntil(low));
  check(stream.bufferUntil(low, true));
  check(stream.bufferWhile(low));
  check(stream.index());
  check(stream.defaultIfEmpty(1));
  check(stream.limit(0).defaultIfEmpty(1));
  check(stream.concatWith(stream.skip(10)));
  check(stream.startWith(stream.skip(48)));
  check(stream.startWith(1, 2));
  check(stream.zipWith(stream.skip(3), add));
  check(stream.limit(3).repeat(2));
  check(stream.limit(0).repeat());
  check(stream.buffer(7).flatten([](int x) { return x; }).concatWith(stream).filter(low).index());
}

TEST(CombiningStreams, OperationsAcrossChunks) {
  // Stream processes chunks of 2048 numbers, so cover changes right at, before and after their borders
  const auto data = numbers(6000);
  for (const int border : {0, 1, 2047, 2048, 2049, 4096, 5999, 6000}) {
    withBothStreams<int>(data, [border](auto &stream) {
      const auto first = stream.limit(border);
      const auto rest = stream.skip(border);
      auto joined = stream.limit(border).concatWith(rest);
      EXPECT_EQ(joined.toVector(), stream.toVector());
      EXPECT_EQ(stream.skip(border).startWith(first).toVector(), stream.toVector());
      EXPECT_EQ(stream.takeUntil([border](int x) { return x == border; }).count(), std::min(border + 1, 6000));
      EXPECT_EQ(stream.zipWith(first).count(), border);
      EXPECT_EQ(stream.limit(border).zipWith(stream).count(), border);
      const auto distance = [](int a, int b) { return b - a; };
      EXPECT_TRUE(stream.zipWith(rest, distance).allMatch([border](int x) { return x == border; }));
      EXPECT_EQ(stream.zipWith(rest, distance).count(), 6000 - border);
      EXPECT_EQ(stream.limit(border).defaultIfEmpty(-1).count(), std::max(border, 1));
      EXPECT_EQ(stream.limit(border).repeat(2).count(), 3 * border);
    });
  }
  withBothStreams<int>(data, [](auto &stream) {
    EXPECT_TRUE(stream.index().allMatch([](const auto &x) { return static_cast<int>(x.first) == x.second; }));
    EXPECT_EQ(stream.repeat().limit(13000).tail(), 999);
  });
}

TEST(CombiningStreams, ElementsWithoutAssignmentAndBool) {
  struct Fixed {
    const int value;
  };
  std::vector<Fixed> data{{1}, {2}, {3}};
  const auto value = [](const Fixed &x) { return x.value; };
  const auto check = [&](auto stream) {
    EXPECT_THAT(stream.takeUntil([](const Fixed &x) { return x.value == 2; }).concatWith(stream).startWith(Fixed{9}).map(value).toVector(), ElementsAre(9, 1, 2, 1, 2, 3));
    EXPECT_THAT(stream.limit(0).defaultIfEmpty(Fixed{4}).repeat(1).map(value).toVector(), ElementsAre(4, 4));
    EXPECT_EQ(stream.zipWith(stream).index().count(), 3);
  };
  check(Stream<Fixed>(data.begin(), data.end()));
  check(UBStream<Fixed>(data.begin(), data.end()));
  withBothStreams<int>({1, 2}, [](auto &stream) {
    const auto odd = stream.map([](int x) { return x % 2 == 1; });
    auto flags = stream.map([](int x) { return x == 2; });
    EXPECT_THAT(flags.startWith(true).concatWith(odd).defaultIfEmpty(false).toVector(), ElementsAre(true, false, true, true, false));
    EXPECT_THAT(flags.zipWith(odd, [](bool a, bool b) { return a != b; }).toVector(), ElementsAre(true, true));
  });
}
