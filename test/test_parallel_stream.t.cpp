#include "aalbatross/utils/streams/collectors.h"
#include "aalbatross/utils/streams/stream.h"
#include "aalbatross/utils/streams/threadpool.h"

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include <list>
#include <mutex>
#include <numeric>
#include <set>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

using namespace aalbatross::utils::streams;
using namespace testing;

namespace {
std::vector<int> numbers(int count) {
  std::vector<int> result(count);
  std::iota(result.begin(), result.end(), 0);
  return result;
}

/// Lets the threads calling meet() wait for each other, or give up after a while.
class Meeting {
 public:
  explicit Meeting(size_t expected) : dExpected_(expected) {}

  void meet() {
    std::unique_lock<std::mutex> lock(dMutex_);
    if (std::find(dThreads_.begin(), dThreads_.end(), std::this_thread::get_id()) == dThreads_.end()) {
      dThreads_.push_back(std::this_thread::get_id());
      dArrived_.notify_all();
    }
    dArrived_.wait_for(lock, std::chrono::seconds(20), [this] { return dThreads_.size() >= dExpected_; });
  }

  size_t threads() const { return dThreads_.size(); }

 private:
  size_t dExpected_;
  std::vector<std::thread::id> dThreads_;
  std::mutex dMutex_;
  std::condition_variable dArrived_;
};

struct Unassignable {
  const int value;
  bool operator<(const Unassignable &other) const { return value < other.value; }
};
}// namespace

class ParallelStreamTest : public TestWithParam<std::tuple<int, size_t>> {
 protected:
  std::vector<int> input = numbers(std::get<0>(GetParam()));
  size_t threads = std::get<1>(GetParam());

  /// The same operations, sequentially and in parallel.
  template<typename Check>
  void compare(const Check &check) {
    auto sequential = Stream<int>(input.begin(), input.end());
    auto parallel = sequential.parallel(threads);
    EXPECT_EQ(check(sequential), check(parallel));
  }
};

INSTANTIATE_TEST_SUITE_P(SizesAndThreads, ParallelStreamTest, Combine(Values(0, 1, 2, 7, 100, 5000, 40001), Values(0, 1, 2, 3, 16)));

TEST_P(ParallelStreamTest, mapAndFilterKeepTheOrder) {
  compare([](auto stream) { return stream.map([](int x) { return x * 3; }).filter([](int x) { return x % 2 == 0; }).toVector(); });
  compare([](auto stream) { return stream.map([](int x) { return std::to_string(x); }).toVector(); });
  compare([](auto stream) { return stream.map([](int x) { return x % 3 == 0; }).toVector(); });
  compare([](auto stream) { return stream.toVector(); });
  compare([](auto stream) { return stream.filter([](int) { return false; }).toVector(); });
}

TEST_P(ParallelStreamTest, reductions) {
  compare([](auto stream) { return stream.count(); });
  compare([](auto stream) { return stream.filter([](int x) { return x % 7 == 3; }).count(); });
  compare([](auto stream) { return stream.map([](int x) { return static_cast<long>(x); }).sum(); });
  compare([](auto stream) { return stream.map([](int x) { return (x * 7919) % 1000; }).max(); });
  compare([](auto stream) { return stream.map([](int x) { return (x * 7919) % 1000; }).min(); });
  // not commutative, and the identity must be used exactly once
  compare([](auto stream) { return stream.map([](int x) { return std::to_string(x); }).reduce("start", [](const std::string &a, const std::string &b) { return a + b; }); });
}

TEST_P(ParallelStreamTest, searches) {
  const int size = static_cast<int>(input.size());
  for (const int wanted : {0, 1, size / 2, size - 1, size}) {
    compare([&](auto stream) { return stream.find([&](int x) { return x >= wanted; }); });
    compare([&](auto stream) { return stream.map([](int x) { return x + 1; }).anyMatch([&](int x) { return x == wanted; }); });
    compare([&](auto stream) { return stream.allMatch([&](int x) { return x < wanted; }); });
    compare([&](auto stream) { return stream.noneMatch([&](int x) { return x == wanted; }); });
    compare([&](auto stream) { return stream.filter([&](int x) { return x < wanted; }).tail(); });
    compare([&](auto stream) { return stream.filter([&](int x) { return x >= wanted; }).head(); });
  }
}

TEST_P(ParallelStreamTest, operationsNeedingAllElements) {
  compare([](auto stream) { return stream.map([](int x) { return (x * 7919) % 1000; }).sorted([](int a, int b) { return a < b; }).map([](int x) { return x + 1; }).toVector(); });
  compare([](auto stream) { return stream.map([](int x) { return x % 10; }).distinct().toVector(); });
  compare([](auto stream) { return stream.filter([](int x) { return x % 2 == 0; }).reverse().filter([](int x) { return x % 3 == 0; }).toVector(); });
  compare([](auto stream) { return stream.map([](int x) { return x + 1; }).skip(3).limit(3000).sum(); });
}

TEST_P(ParallelStreamTest, containersAndCollectors) {
  compare([](auto stream) { return stream.map([](int x) { return x % 100; }).toSet(); });
  compare([](auto stream) { return stream.map([](int x) { return x + 1; }).toList(); });
  compare([](auto stream) { return stream.map([](int x) { return x + 1; }).groupedBy([](int x) { return x % 10; }); });
  compare([](auto stream) { return stream.map([](int x) { return std::to_string(x); }).collect(Collectors::joining(",")); });
  compare([](auto stream) { return stream.collect(Collectors::summingLong([](int x) { return x; })); });
  compare([](auto stream) { return stream.map([](int x) { return x + 1; }).collect(Collectors::groupingBy<int>([](int x) { return x % 10; })); });
}

TEST(ParallelStream, usesSeveralThreadsWhereverItIsCalled) {
  auto input = numbers(100);
  const auto meetIn = [](Meeting &meeting) { return [&meeting](int x) { meeting.meet(); return x; }; };
  Meeting before(3);
  Stream<int>(input.begin(), input.end()).parallel(3).map(meetIn(before)).count();
  EXPECT_EQ(before.threads(), 3);
  Meeting after(3);
  Stream<int>(input.begin(), input.end()).map(meetIn(after)).parallel(3).count();
  EXPECT_EQ(after.threads(), 3);
  Meeting sorted(3);
  Stream<int>(input.begin(), input.end()).map(meetIn(sorted)).sorted([](int a, int b) { return a < b; }).map([](int x) { return x; }).parallel(3).count();
  EXPECT_EQ(sorted.threads(), 3);
}

TEST(ParallelStream, leavesTheOriginalStreamSequential) {
  auto input = numbers(1000);
  Meeting meeting(1);
  auto stream = Stream<int>(input.begin(), input.end()).map([&](int x) { meeting.meet(); return x; });
  const auto parallel = stream.parallel(4);
  EXPECT_EQ(stream.count(), 1000);
  EXPECT_EQ(meeting.threads(), 1);
}

TEST(ParallelStream, consumersRunInOrderOnTheCallingThread) {
  auto input = numbers(20000);
  std::vector<int> seen;
  bool sameThread = true;
  Stream<int>(input.begin(), input.end()).parallel(4).map([](int x) { return x; }).forEach([&, caller = std::this_thread::get_id()](int x) {
    sameThread = sameThread && std::this_thread::get_id() == caller;
    seen.push_back(x);
  });
  EXPECT_TRUE(sameThread);
  EXPECT_EQ(seen, input);
}

TEST(ParallelStream, sourcesThatAreNotContiguousStaySequential) {
  std::list<int> list{1, 2, 3, 4, 5};
  Meeting meeting(1);
  EXPECT_THAT(Stream<int>(list.begin(), list.end()).parallel(4).map([&](int x) { meeting.meet(); return x * 2; }).toVector(), ElementsAre(2, 4, 6, 8, 10));
  EXPECT_EQ(meeting.threads(), 1);
  std::vector<bool> flags{true, false, true};
  EXPECT_THAT(Stream<bool>(flags.begin(), flags.end()).parallel(4).map([](bool x) { return !x; }).toVector(), ElementsAre(false, true, false));
}

TEST(ParallelStream, supportsArraysAndViews) {
  const int array[] = {1, 2, 3, 4, 5};
  EXPECT_EQ(Stream<int>(std::begin(array), std::end(array)).parallel(2).map([](int x) { return x * x; }).sum(), 55);
  auto input = numbers(5000);
  auto view = Stream<int>(input.begin(), input.end()).view();
  EXPECT_EQ(view.stream().parallel(4).filter([](int x) { return x % 2 == 0; }).count(), 2500);
}

TEST(ParallelStream, supportsTypesThatCannotBeAssigned) {
  auto input = numbers(5000);
  auto stream = Stream<int>(input.begin(), input.end()).map([](int x) { return Unassignable{x}; }).parallel(4);
  EXPECT_EQ(stream.toVector().size(), 5000);
  EXPECT_EQ(stream.max()->value, 4999);
  EXPECT_EQ(stream.min()->value, 0);
  EXPECT_EQ(stream.tail()->value, 4999);
  EXPECT_EQ(stream.find([](const Unassignable &x) { return x.value > 4000; })->value, 4001);
}

TEST(ParallelStream, throwsTheFirstException) {
  auto input = numbers(40000);
  auto stream = Stream<int>(input.begin(), input.end()).parallel(4).map([](int x) {
    if (x % 10000 == 9999) {
      throw std::runtime_error(std::to_string(x));
    }
    return x;
  });
  for (int attempt = 0; attempt < 20; attempt++) {
    try {
      stream.count();
      FAIL() << "nothing thrown";
    } catch (const std::runtime_error &error) {
      EXPECT_STREQ(error.what(), "9999");
    }
  }
  // the pool still works, and a match before the exception wins as it does sequentially
  EXPECT_EQ(stream.find([](int x) { return x == 10; }), 10);
}

TEST(ParallelStream, canBeNested) {
  auto input = numbers(64);
  const auto total = Stream<int>(input.begin(), input.end()).parallel(8).map([&](int x) {
                                                                          return x * Stream<int>(input.begin(), input.end()).parallel(8).map([](int y) { return y; }).sum();
                                                                        })
                         .sum();
  EXPECT_EQ(total, 2016 * 2016);
}

TEST(ParallelStream, canRunFromSeveralThreadsAtTheSameTime) {
  auto input = numbers(20000);
  std::atomic<int> correct{0};
  std::vector<std::thread> callers;
  for (int caller = 0; caller < 6; caller++) {
    callers.emplace_back([&] {
      for (int i = 0; i < 20; i++) {
        correct += Stream<int>(input.begin(), input.end()).parallel(4).filter([](int x) { return x % 2 == 0; }).count() == 10000 ? 1 : 0;
      }
    });
  }
  for (auto &caller : callers) {
    caller.join();
  }
  EXPECT_EQ(correct, 120);
}

TEST(ThreadPool, skipsTasksThatAreNotNeeded) {
  ThreadPool pool;
  std::vector<int> ran(1000);
  EXPECT_TRUE(pool.run(ran.size(), 1, [&](size_t index, const ThreadPool::Job &) {
    ran[index] = 1;
    return index != 10;
  }));
  EXPECT_EQ(std::accumulate(ran.begin(), ran.end(), 0), 11);
  EXPECT_FALSE(pool.run(100, 4, [](size_t, const ThreadPool::Job &) { return true; }));
  EXPECT_FALSE(pool.run(0, 4, [](size_t, const ThreadPool::Job &) { return false; }));
}

TEST(ThreadPool, reportsTheLowestIndexToRunningTasks) {
  ThreadPool pool;
  std::atomic<bool> started{false};
  bool stillNeeded = true;
  EXPECT_TRUE(pool.run(2, 2, [&](size_t index, const ThreadPool::Job &job) {
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(20);
    if (index == 0) {
      while (!started && std::chrono::steady_clock::now() < deadline) {
        std::this_thread::yield();
      }
      return false;
    }
    started = true;
    while (job.isNeeded(index) && std::chrono::steady_clock::now() < deadline) {
      std::this_thread::yield();
    }
    stillNeeded = job.isNeeded(index);
    return true;
  }));
  EXPECT_FALSE(stillNeeded);
}

TEST_P(ParallelStreamTest, everyCollector) {
  // once in place and once after an operation
  const auto collect = [this](const auto &makeCollector) {
    compare([&](auto stream) { return stream.collect(makeCollector()); });
    compare([&](auto stream) { return stream.map([](int x) { return (x * 7919) % 1009; }).collect(makeCollector()); });
  };
  const auto lastDigit = [](int x) { return x % 10; };
  const auto toLong = [](int x) { return static_cast<long>(x); };
  const auto less = [](int a, int b) { return a / 5 < b / 5; };// many elements are equal: the first has to win
  const auto text = [](int x) { return std::to_string(x); };

  collect([&] { return Collectors::counting(); });
  collect([&] { return Collectors::summingLong(toLong); });
  collect([&] { return Collectors::summingDouble(toLong); });
  collect([&] { return Collectors::minBy<int>(less); });
  collect([&] { return Collectors::maxBy<int>(less); });
  collect([&] { return Collectors::reducing<int>([](int a, int b) { return std::max(a, b); }); });
  collect([&] { return Collectors::reducing<int>(100, [](int a, int b) { return static_cast<int>(static_cast<unsigned>(a) + static_cast<unsigned>(b)); }); });
  collect([&] { return Collectors::toVector<int>(); });
  collect([&] { return Collectors::toSet<int>(); });
  collect([&] { return Collectors::toContainer(std::list<int>{-1, -2}); });
  collect([&] { return Collectors::toMap<int>(lastDigit, text); });
  collect([&] { return Collectors::toMap<int>(lastDigit, toLong, [](long a, long b) { return a + b; }); });
  collect([&] { return Collectors::mapping(text, Collectors::joining(", ", "[", "]")); });
  collect([&] { return Collectors::collectingAndThen(Collectors::counting(), [](size_t count) { return count * 2; }); });
  collect([&] { return Collectors::groupingBy<int>(lastDigit); });
  collect([&] { return Collectors::groupingBy<int>([](int x) { return x; }); });
  collect([&] { return Collectors::groupingByOrdered<int>(lastDigit); });
  collect([&] { return Collectors::groupingBy<int>(lastDigit, Collectors::mapping(text, Collectors::joining(",", "<", ">"))); });
  collect([&] { return Collectors::groupingByOrdered<int>(lastDigit, Collectors::groupingBy<int>([](int x) { return x % 3; }, Collectors::counting())); });
  collect([&] { return Collectors::groupingBy<int>(lastDigit, Collectors::toContainer(std::list<int>{-1})); });
  collect([&] { return Collectors::partitioningBy<int>([](int x) { return x > 500; }); });
  collect([&] { return Collectors::partitioningBy<int>([](int x) { return x > 500; }, Collectors::toSet<int>()); });
  collect([&] { return Collectors::partitioningBy<int>([](int x) { return x > 500; }, Collectors::toContainer(std::list<int>{-1})); });
}

TEST_P(ParallelStreamTest, averaging) {
  if (!input.empty()) {
    compare([](auto stream) { return stream.collect(Collectors::averaging([](int x) { return x; })); });
    compare([](auto stream) { return stream.collect(Collectors::groupingBy<int>([](int x) { return x % 10; }, Collectors::averaging())); });
  }
}

TEST(ParallelStream, collectorsUseSeveralThreads) {
  auto input = numbers(100);
  Meeting plain(3);
  Stream<int>(input.begin(), input.end()).parallel(3).collect(Collectors::summingLong([&](int x) { plain.meet(); return x; }));
  EXPECT_EQ(plain.threads(), 3);
  Meeting nested(3);
  Stream<int>(input.begin(), input.end()).parallel(3).collect(Collectors::groupingBy<int>([&](int x) { nested.meet(); return x % 2; }, Collectors::mapping([](int x) { return x; }, Collectors::collectingAndThen(Collectors::counting(), [](size_t count) { return count; }))));
  EXPECT_EQ(nested.threads(), 3);
}

TEST(ParallelStream, customCollectorsMayCombine) {
  auto input = numbers(20000);
  auto stream = Stream<int>(input.begin(), input.end()).parallel(4);
  // three functions: the calling thread accumulates
  const auto caller = std::this_thread::get_id();
  bool sameThread = true;
  const auto sequential = stream.map([](int x) { return x; }).collect(Collector{[] { return std::vector<int>(); }, [&](std::vector<int> &state, int x) {
                                                                                  sameThread = sameThread && std::this_thread::get_id() == caller;
                                                                                  state.push_back(x); }, [](std::vector<int> &state) { return state; }});
  EXPECT_TRUE(sameThread);
  EXPECT_EQ(sequential, input);
  // four functions: combined in order
  const auto combined = stream.collect(Collector{[] { return std::vector<int>(); },
                                                 [](std::vector<int> &state, int x) { state.push_back(x); },
                                                 [](std::vector<int> &state) { return state; },
                                                 [](std::vector<int> &state, std::vector<int> &&later) { state.insert(state.end(), later.begin(), later.end()); }});
  EXPECT_EQ(combined, input);
}

TEST(ParallelStream, collectorsSupportTypesThatCannotBeAssigned) {
  auto input = numbers(5000);
  auto stream = Stream<int>(input.begin(), input.end()).map([](int x) { return Unassignable{x}; }).parallel(4);
  const auto less = [](const Unassignable &a, const Unassignable &b) { return a.value < b.value; };
  EXPECT_EQ(stream.collect(Collectors::maxBy<Unassignable>(less))->value, 4999);
  EXPECT_EQ(stream.collect(Collectors::toVector<Unassignable>()).size(), 5000);
  EXPECT_EQ(stream.collect(Collectors::groupingBy<Unassignable>([](const Unassignable &x) { return x.value % 2; }))[1].size(), 2500);
}

TEST(ParallelStream, customCollectorsMayHaveAStateThatCannotBeMoved) {
  auto input = numbers(5000);
  const auto count = [] {
    return Collector{[] { return std::atomic<int>(0); },
                     [](std::atomic<int> &state, int) { ++state; },
                     [](std::atomic<int> &state) { return state.load(); }};
  };
  auto stream = Stream<int>(input.begin(), input.end());
  EXPECT_EQ(stream.collect(count()), 5000);
  EXPECT_EQ(stream.map([](int x) { return x; }).collect(count()), 5000);
  EXPECT_EQ(stream.map([](int x) { return x; }).parallel(4).collect(count()), 5000);
}

TEST_P(ParallelStreamTest, combiningSetsAndGroupsOfAnySize) {
  // from a few small partial results to many that are too large for the worker threads
  for (const int distinct : {3, 1000, 7000, 40001}) {
    const auto collect = [&](const auto &makeCollector) {
      compare([&](auto stream) { return stream.map([=](int x) { return static_cast<int>((x * 7919L) % distinct); }).collect(makeCollector()); });
    };
    const auto same = [](int x) { return x; };
    // equal by their last digits, so the first one has to be kept
    const auto less = [](int a, int b) { return a % 1000 < b % 1000; };
    collect([&] { return Collectors::toSet<int>(); });
    collect([&] { return Collectors::collectingAndThen(Collectors::toSet<int, decltype(less)>(less), [](const auto &set) { return std::vector<int>(set.begin(), set.end()); }); });
    collect([&] { return Collectors::groupingBy<int>(same, Collectors::counting()); });
    collect([&] { return Collectors::groupingBy<int>(same, Collectors::toVector<int>()); });
    collect([&] { return Collectors::groupingByOrdered<int>(same, Collectors::summingLong(same)); });
    collect([&] { return Collectors::groupingByOrdered<int>(same, Collectors::maxBy<int>(std::less<>())); });
  }
}

TEST(ParallelStream, exceptionsWhileCombiningReachTheCaller) {
  auto input = numbers(20000);
  const auto failing = [] {
    return Collector{[] { return std::set<int>(); },
                     [](std::set<int> &state, int x) { state.insert(x); },
                     [](std::set<int> &state) { return state.size(); },
                     [](std::set<int> &, std::set<int> &&) { throw std::runtime_error("combine"); }};
  };
  auto stream = Stream<int>(input.begin(), input.end()).parallel(4);
  EXPECT_THROW(stream.collect(failing()), std::runtime_error);
  EXPECT_EQ(stream.collect(Collectors::toSet<int>()).size(), 20000);
}
