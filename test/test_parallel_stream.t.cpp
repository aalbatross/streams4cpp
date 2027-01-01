#include "aalbatross/utils/streams/collectors.h"
#include "aalbatross/utils/streams/stream.h"
#include "aalbatross/utils/streams/threadpool.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <functional>
#include <future>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include <limits>
#include <list>
#include <memory>
#include <mutex>
#include <numeric>
#include <random>
#include <set>
#include <stdexcept>
#include <string>
#include <thread>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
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

namespace {
/// Keeps the only worker of a pool busy until destroyed.
class BusyWorker {
 public:
  explicit BusyWorker(ThreadPool &pool) {
    dCaller_ = std::thread([this, &pool] {
      pool.run(2, 2, [this](size_t, const ThreadPool::Job &) {
        dMeeting_.meet();
        dReleased_.wait();
        return true;
      });
    });
    dMeeting_.meet();
  }

  ~BusyWorker() {
    dRelease_.set_value();
    dCaller_.join();
  }

 private:
  Meeting dMeeting_{3};// the caller, the worker and the thread creating this
  std::promise<void> dRelease_;
  std::shared_future<void> dReleased_ = dRelease_.get_future().share();
  std::thread dCaller_;
};

/// Collects the threads that call add().
class ThreadIds {
 public:
  void add() {
    const std::lock_guard<std::mutex> lock(dMutex_);
    dIds_.insert(std::this_thread::get_id());
  }

  const std::set<std::thread::id> &get() const { return dIds_; }

 private:
  std::set<std::thread::id> dIds_;
  std::mutex dMutex_;
};
}// namespace

TEST_P(ParallelStreamTest, ownPoolGivesTheSameResults) {
  ThreadPool pool(threads);
  auto sequential = Stream<int>(input.begin(), input.end());
  const auto check = [&](const auto &operation) { EXPECT_EQ(operation(sequential), operation(sequential.parallel(pool))); };
  const auto twice = [](int x) { return x * 2L; };
  const auto odd = [](long x) { return x % 4 == 2; };
  check([&](auto stream) { return stream.map(twice).filter(odd).toVector(); });
  check([&](auto stream) { return stream.map(twice).filter(odd).sum(); });
  check([&](auto stream) { return stream.map(twice).filter(odd).count(); });
  check([&](auto stream) { return stream.map(twice).find([](long x) { return x > 5000; }); });
  check([&](auto stream) { return stream.map(twice).allMatch([](long x) { return x < 5000; }); });
  check([&](auto stream) { return stream.map(twice).sorted(std::greater<>()).map(twice).toVector(); });
  check([&](auto stream) { return stream.map(twice).skip(3).limit(50).toVector(); });
  check([&](auto stream) { return stream.map(twice).collect(Collectors::toSet<long>()); });
  check([&](auto stream) { return stream.map(twice).collect(Collectors::groupingBy<long>([](long x) { return x % 7; }, Collectors::counting())); });
}

TEST(ParallelStream, usesTheThreadsOfItsPool) {
  ThreadPool pool(2);
  auto input = numbers(1000);
  Meeting meeting(3);
  ThreadIds ids;
  auto stream = Stream<int>(input.begin(), input.end());
  const auto record = [&](int x) {
    ids.add();
    return x;
  };
  // before and after the call, and within operations that need all elements
  EXPECT_EQ(stream.map([&](int x) {
                    meeting.meet();
                    return record(x);
                  })
                .parallel(pool)
                .sum(),
            499500);
  EXPECT_EQ(meeting.threads(), 3);
  for (int i = 0; i < 50; i++) {
    EXPECT_EQ(stream.parallel(pool).map(record).sorted(std::less<>()).map(record).count(), 1000);
    EXPECT_EQ(stream.parallel(pool).map(record).collect(Collectors::toSet<int>()).size(), 1000);
  }
  EXPECT_EQ(ids.get().size(), 3);
  EXPECT_EQ(ids.get().count(std::this_thread::get_id()), 1);
}

TEST(ParallelStream, streamsUsingTheSamePoolShareItsLimit) {
  ThreadPool pool(2);
  auto input = numbers(2000);
  ThreadIds ids;
  std::atomic<int> correct{0};
  std::vector<std::thread> callers;
  for (int caller = 0; caller < 5; caller++) {
    callers.emplace_back([&] {
      ids.add();
      for (int i = 0; i < 20; i++) {
        const auto count = Stream<int>(input.begin(), input.end()).parallel(pool).filter([&](int x) {
                                                                                   ids.add();
                                                                                   return x % 2 == 0;
                                                                                 })
                               .count();
        correct += count == 1000 ? 1 : 0;
      }
    });
  }
  for (auto &caller : callers) {
    caller.join();
  }
  EXPECT_EQ(correct, 100);
  EXPECT_LE(ids.get().size(), 5 + 2);
}

TEST(ParallelStream, theLastCallOfParallelCounts) {
  ThreadPool none(0);
  ThreadPool pool(1);
  auto input = numbers(100);
  const auto threadsOf = [&](const auto &select, size_t expected) {
    Meeting meeting(expected);
    select(Stream<int>(input.begin(), input.end())).map([&](int x) {
                                                     meeting.meet();
                                                     return x;
                                                   })
        .count();
    return meeting.threads();
  };
  EXPECT_EQ(threadsOf([&](const auto &stream) { return stream.parallel(none); }, 1), 1);
  EXPECT_EQ(threadsOf([&](const auto &stream) { return stream.parallel(4).parallel(none); }, 1), 1);
  EXPECT_EQ(threadsOf([&](const auto &stream) { return stream.parallel(none).parallel(pool); }, 2), 2);
  EXPECT_EQ(threadsOf([&](const auto &stream) { return stream.parallel(none).parallel(3); }, 3), 3);
  EXPECT_EQ(threadsOf([&](const auto &stream) { return stream.parallel(pool).parallel(1); }, 1), 1);
}

TEST(ParallelStream, poolsAreIndependentOfEachOther) {
  ThreadPool busy(1);
  ThreadPool idle(1);
  const BusyWorker worker(busy);
  auto input = numbers(100);
  Meeting meeting(2);
  EXPECT_EQ(Stream<int>(input.begin(), input.end()).parallel(idle).map([&](int x) {
                                                                    meeting.meet();
                                                                    return x;
                                                                  })
                .sum(),
            4950);
  EXPECT_EQ(meeting.threads(), 2);
  // without a free worker, the calling thread does everything
  EXPECT_EQ(Stream<int>(input.begin(), input.end()).parallel(busy).sum(), 4950);
}

TEST(ParallelStream, canBeNestedInASmallPool) {
  ThreadPool pool(1);
  auto input = numbers(64);
  // every thread needs its own stream, as copies share the position in the source
  const auto makeStream = [&] { return Stream<int>(input.begin(), input.end()).parallel(pool); };
  EXPECT_EQ(makeStream().map([&](int x) { return x * makeStream().map([](int y) { return y; }).sum(); }).sum(), 2016 * 2016);
}

TEST(ParallelStream, ownPoolSurvivesExceptions) {
  ThreadPool pool(3);
  auto input = numbers(1000);
  auto stream = Stream<int>(input.begin(), input.end()).parallel(pool);
  auto failing = stream.map([](int x) { return x >= 10 ? throw std::runtime_error(std::to_string(x)) : x; });
  for (int i = 0; i < 20; i++) {
    try {
      failing.sum();
      FAIL();
    } catch (const std::runtime_error &error) {
      EXPECT_STREQ(error.what(), "10");
    }
  }
  EXPECT_EQ(stream.sum(), 499500);
}

TEST(ThreadPool, limitsItsThreads) {
  EXPECT_EQ(ThreadPool(0).maxThreads(), 1);
  EXPECT_EQ(ThreadPool(4).maxThreads(), 5);
  EXPECT_EQ(ThreadPool(std::numeric_limits<size_t>::max()).maxThreads(), 257);
  EXPECT_EQ(ThreadPool().maxThreads(), ThreadPool::hardwareThreads());

  ThreadPool pool(1);
  ThreadIds ids;
  pool.run(1000, 16, [&](size_t, const ThreadPool::Job &) {
    ids.add();
    return true;
  });
  EXPECT_LE(ids.get().size(), 2);
}

TEST(ThreadPool, forgetsFinishedJobsWhileItsThreadsAreBusy) {
  ThreadPool pool(1);
  const auto token = std::make_shared<int>(0);
  const BusyWorker worker(pool);
  for (int i = 0; i < 5000; i++) {
    pool.run(2, 2, [token](size_t, const ThreadPool::Job &) { return true; });
  }
  EXPECT_LT(token.use_count(), 2000);
}

TEST_P(ParallelStreamTest, prefixesScansAndChanges) {
  compare([](auto stream) { return stream.map([](int x) { return x * 2; }).takeWhile([](int x) { return x < 9000; }).toVector(); });
  compare([](auto stream) { return stream.map([](int x) { return x * 2; }).skipWhile([](int x) { return x < 9000; }).toVector(); });
  compare([](auto stream) { return stream.map([](int x) { return x * 2; }).scan(5L, [](long a, int b) { return (a * 31 + b) % 1009; }).toVector(); });
  compare([](auto stream) { return stream.map([](int x) { return x / 3000; }).distinctUntilChanged().toVector(); });
  compare([](auto stream) { return stream.peek([](int) {}).filter([](int x) { return x % 2 == 0; }).toVector(); });
}

TEST(ParallelStream, peekRunsOnSeveralThreads) {
  auto input = numbers(1000);
  Meeting meeting(3);
  std::atomic<int> seen{0};
  const auto count = Stream<int>(input.begin(), input.end()).parallel(3).peek([&](int) {
                                                                          meeting.meet();
                                                                          ++seen;
                                                                        })
                         .count();
  EXPECT_EQ(count, 1000);
  EXPECT_EQ(seen, 1000);
  EXPECT_EQ(meeting.threads(), 3);
}

TEST_P(ParallelStreamTest, combinedStreams) {
  const auto twice = [](int x) { return x * 2; };
  const auto odd = [](int x) { return x % 2 == 1; };
  std::vector<int> others = numbers(3000);
  const auto other = Stream<int>(others.begin(), others.end()).filter(odd);
  compare([&](auto stream) { return stream.map(twice).takeUntil([](int x) { return x >= 9000; }).toVector(); });
  compare([&](auto stream) { return stream.map(twice).concatWith(other).filter([](int x) { return x % 3 == 0; }).toVector(); });
  compare([&](auto stream) { return stream.map(twice).startWith(other).startWith(1, 2).toVector(); });
  compare([&](auto stream) { return stream.map(twice).zipWith(other).toVector(); });
  compare([&](auto stream) { return stream.zipWith(stream.map(twice).sorted(std::greater<>()), [](int a, int b) { return a - b; }).toVector(); });
  compare([&](auto stream) { return stream.concatWith(stream.sorted(std::greater<>())).map(twice).toVector(); });
  compare([&](auto stream) { return stream.filter(odd).index().toVector(); });
  compare([&](auto stream) { return stream.filter(odd).defaultIfEmpty(-1).sum(); });
  compare([&](auto stream) { return stream.map(twice).repeat(2).collect(Collectors::counting()); });
}

TEST(ParallelStream, otherStreamsMayBeParallelToo) {
  auto input = numbers(20000);
  auto stream = Stream<int>(input.begin(), input.end());
  const auto parallel = stream.parallel(4).map([](int x) { return x + 1; });
  EXPECT_EQ(stream.concatWith(parallel).count(), 40000);
  EXPECT_TRUE(stream.zipWith(parallel).allMatch([](const auto &x) { return x.second == x.first + 1; }));
  EXPECT_TRUE(stream.parallel(4).zipWith(parallel).allMatch([](const auto &x) { return x.second == x.first + 1; }));
  // sources that are calculated stay on the calling thread
  EXPECT_EQ(Stream<int>::range(0, 20000).parallel(4).map([](int x) { return x % 2; }).sum(), 10000);
}

namespace {
template<typename T, typename Comparator>
void compareSorting(const std::vector<T> &data, const Comparator &comparator) {
  auto expected = data;
  std::sort(expected.begin(), expected.end(), comparator);
  for (const size_t threads : {2, 3, 4, 5, 7, 8, 16}) {
    EXPECT_EQ(Stream<T>(data.begin(), data.end()).parallel(threads).sorted(comparator).toVector(), expected) << data.size() << " " << threads;
  }
}
}// namespace

TEST(ParallelSort, isTheSameAsSortingOnOneThread) {
  for (const int size : {0, 1, 8191, 8192, 8193, 20001, 70000}) {
    for (const int distinct : {1, 2, 1000, 1 << 30}) {
      std::mt19937 random(size + distinct);
      std::vector<int> data(size);
      std::generate(data.begin(), data.end(), [&] { return static_cast<int>(random() % distinct); });
      compareSorting(data, std::less<>());
      compareSorting(data, std::greater<>());
      compareSorting(data, std::function<int(int, int)>([](int left, int right) { return left < right ? 1 : 0; }));
      std::sort(data.begin(), data.end());
      compareSorting(data, std::less<>());
      compareSorting(data, std::greater<>());
    }
  }
}

TEST(ParallelSort, comparatorsTakingValuesDoNotMoveFromTheElements) {
  std::mt19937 random(1);
  std::vector<std::string> data(20000);
  std::generate(data.begin(), data.end(), [&] { return "a text that is allocated " + std::to_string(random()); });
  compareSorting(data, [](auto left, auto right) { return left < right; });
  compareSorting(data, [](std::string &left, std::string &right) { return right < left; });
}

TEST(ParallelSort, usesSeveralThreadsAlsoAfterOperationsThatDependOnTheOrder) {
  ThreadPool pool(2);
  auto input = numbers(20000);
  for (const bool limited : {false, true}) {
    Meeting meeting(3);
    std::atomic<bool> met = false;
    const auto compare = [&](int left, int right) {
      if (!met) {
        meeting.meet();
        met = true;
      }
      return right < left;
    };
    auto stream = Stream<int>(input.begin(), input.end()).parallel(pool);
    EXPECT_EQ(limited ? stream.limit(15000).sorted(compare).toVector().front() : stream.sorted(compare).toVector().front(), limited ? 14999 : 19999);
    EXPECT_EQ(meeting.threads(), 3);
  }
}

TEST(ParallelSort, otherTypesAndFailures) {
  std::vector<bool> flags(20000);
  for (size_t i = 0; i < flags.size(); i += 3) {
    flags[i] = true;
  }
  EXPECT_EQ(Stream<bool>(flags.begin(), flags.end()).parallel(4).sorted().count(), flags.size());

  auto input = numbers(40000);
  auto stream = Stream<int>(input.begin(), input.end()).parallel(4);
  EXPECT_THROW(stream.sorted([](int left, int right) {
                       if (left == 30000 || right == 30000) {
                         throw std::runtime_error("cannot compare");
                       }
                       return left < right;
                     })
                   .toVector(),
               std::runtime_error);
  EXPECT_EQ(stream.sorted(std::greater<>()).head(), 39999);
}

namespace {
template<typename T>
std::vector<T> withDuplicates(int size, int distinct) {
  std::mt19937 random(size + distinct);
  std::vector<T> result;
  for (int i = 0; i < size; i++) {
    const int value = static_cast<int>(random() % distinct) - distinct / 2;
    if constexpr (std::is_same_v<T, std::string>) {
      result.push_back("a text that is allocated " + std::to_string(value));
    } else {
      result.push_back(static_cast<T>(value));
    }
  }
  return result;
}

/// Equal to others with the same key, but different.
struct Keyed {
  int key;
  int position;
  bool operator<(const Keyed &other) const { return key < other.key; }
  bool operator==(const Keyed &other) const { return key == other.key && position == other.position; }
};

/// A hash that puts many keys in the same slots and partitions.
struct PoorHash {
  size_t operator()(int value) const { return static_cast<size_t>(value % 7); }
};
}// namespace

template<typename T>
class ParallelSets : public Test {};
using SetElements = Types<signed char, int, std::uint64_t, double, std::string>;
TYPED_TEST_SUITE(ParallelSets, SetElements);

TYPED_TEST(ParallelSets, containTheSameAsSetsFilledOneByOne) {
  for (const int size : {0, 1, 63, 64, 65, 66, 1000, 30000}) {
    for (const int distinct : {1, 50, 5000, 1000000}) {
      auto data = withDuplicates<TypeParam>(size, distinct);
      for (const bool inOrder : {false, true}) {
        if (inOrder) {
          std::sort(data.begin(), data.end());
        }
        const std::set<TypeParam> expected(data.begin(), data.end());
        const std::unordered_set<TypeParam> unordered(data.begin(), data.end());
        for (const size_t threads : {1, 2, 5}) {
          const auto stream = Stream<TypeParam>(data.begin(), data.end()).parallel(threads);
          const auto copy = [](const TypeParam &element) { return element; };
          EXPECT_EQ(Stream<TypeParam>(stream).toSet(), expected);
          EXPECT_EQ(Stream<TypeParam>(stream).map(copy).toSet(), expected);
          EXPECT_EQ(Stream<TypeParam>(stream).toUnorderedSet(), unordered);
          EXPECT_EQ(Stream<TypeParam>(stream).map(copy).toUnorderedSet(), unordered);
          EXPECT_EQ(Stream<TypeParam>(stream).collect(Collectors::toSet<TypeParam>()), expected);
          EXPECT_THAT(Stream<TypeParam>(stream).distinct().toVector(), ElementsAreArray(expected));
        }
      }
    }
  }
}

TEST(ParallelSet, keepsTheFirstOfSeveralEqualElements) {
  std::vector<Keyed> data;
  for (int i = 0; i < 20000; i++) {
    data.push_back({i * 7919 % 100, i});
  }
  const std::set<Keyed> expected(data.begin(), data.end());
  for (const size_t threads : {1, 4}) {
    const auto stream = Stream<Keyed>(data.begin(), data.end()).parallel(threads);
    EXPECT_EQ(Stream<Keyed>(stream).toSet(), expected);
    EXPECT_EQ(Stream<Keyed>(stream).collect(Collectors::toSet<Keyed>()), expected);
    EXPECT_THAT(Stream<Keyed>(stream).distinct().toVector(), ElementsAreArray(expected));
  }
}

TEST(ParallelSet, elementsThatCanOnlyBeMoved) {
  const auto positive = [] { return Stream<int>::range(1, 5000).map([](int x) { return std::make_unique<int>(x); }); };
  EXPECT_EQ(positive().toSet().size(), 4999);
  EXPECT_EQ(positive().toUnorderedSet().size(), 4999);
}

TEST(ParallelGroups, manyGroupsAreTheSameAsOnOneThread) {
  for (const int distinct : {3, 5000, 20000, 1000000}) {
    const auto data = withDuplicates<int>(60000, distinct);
    std::unordered_map<int, std::vector<int>> positions;
    std::unordered_map<std::string, long> sums;
    std::unordered_map<int, std::vector<int>> poor;
    for (size_t i = 0; i < data.size(); i++) {
      positions[data[i]].push_back(static_cast<int>(i));
      sums["key " + std::to_string(data[i])] += static_cast<long>(i);
      poor[data[i] % 300].push_back(static_cast<int>(i));
    }
    const auto indices = numbers(60000);
    const auto keyOf = [&](int i) { return data[i]; };
    const auto poorKeyOf = [&](int i) { return data[i] % 300; };
    for (const size_t threads : {1, 2, 3, 16, 100}) {
      const auto stream = Stream<int>(indices.begin(), indices.end()).parallel(threads);
      EXPECT_EQ(Stream<int>(stream).groupedBy(keyOf), positions) << distinct << " " << threads;
      EXPECT_EQ(Stream<int>(stream).collect(Collectors::groupingBy<int>(keyOf)), positions) << distinct << " " << threads;
      EXPECT_EQ(Stream<int>(stream).collect(Collectors::groupingBy<int>([&](int i) { return "key " + std::to_string(data[i]); }, Collectors::summingLong([](int i) { return i; }))), sums) << distinct << " " << threads;
      const auto groups = Stream<int>(stream).collect(Collectors::groupingBy<int, decltype(poorKeyOf) &, int, PoorHash>(poorKeyOf));
      EXPECT_EQ(groups.size(), poor.size());
      for (const auto &[key, group] : poor) {
        EXPECT_EQ(groups.at(key), group) << distinct << " " << threads;
      }
    }
  }
}

TEST(ParallelGroups, resultsThatCannotBeAssigned) {
  auto input = numbers(40000);
  const auto greater = [](int left, int right) { return right < left; };
  auto stream = Stream<int>(input.begin(), input.end());
  for (const size_t threads : {1, 4}) {
    const auto groups = stream.parallel(threads).collect(Collectors::groupingBy<int>([](int x) { return x % 20000; }, Collectors::toSet<int, decltype(greater)>(greater)));
    ASSERT_EQ(groups.size(), 20000);
    EXPECT_THAT(groups.at(5), ElementsAre(20005, 5));
  }
}

TEST(ParallelGroups, failuresWhileCombiningReachTheCaller) {
  auto input = numbers(40000);
  const auto failing = [] {
    return Collector{[] { return 0; }, [](int &sum, int) { ++sum; }, [](int &sum) { return sum; },
                     [](int &, int &&) { throw std::runtime_error("cannot combine"); }};
  };
  auto stream = Stream<int>(input.begin(), input.end()).parallel(4);
  EXPECT_THROW(stream.collect(Collectors::groupingBy<int>([](int x) { return x % 20000; }, failing())), std::runtime_error);
  EXPECT_EQ(stream.count(), 40000);
}
