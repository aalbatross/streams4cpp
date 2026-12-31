#include <aalbatross/utils/collection/streamablemap.h>
#include <aalbatross/utils/streams/collectors.h>
#include <aalbatross/utils/streams/stream.h>
#include <aalbatross/utils/streams/ub_stream.h>
#include <algorithm>
#include <functional>
#include <gtest/gtest.h>
#include <list>
#include <map>
#include <string>
#include <unordered_map>
#include <vector>

using namespace aalbatross::utils;
using namespace aalbatross::utils::streams;

// problems that comparing all operations with plain loops brought up
namespace {
struct Person {
  std::string name;
  int age;
};
const std::vector<Person> PEOPLE{{"Ada", 36}, {"Bob", 20}, {"Ada", 41}};

// a reference, as a getter of a class returns it
const std::string &nameOf(const Person &person) { return person.name; }
const int &ageOf(const Person &person) { return person.age; }

const auto firstDigit = [](int element) { return element / 10; };
const auto itself = [](int element) { return element; };

template<typename Merge>
std::map<int, int> merged(const std::vector<int> &data, Merge merge, size_t threads = 1) {
  return Stream<int>(data.begin(), data.end()).parallel(threads).collect(Collectors::toMap<int>(firstDigit, itself, merge));
}
}// namespace

TEST(ToMap, MergesOnlyValuesOfElements) {
  const std::vector<int> data{12, 21, 11, 13, 22};
  for (const size_t threads : {1, 4}) {
    EXPECT_EQ(merged(data, [](int first, int) { return first; }, threads), (std::map<int, int>{{1, 12}, {2, 21}}));
    EXPECT_EQ(merged(data, [](int, int later) { return later; }, threads), (std::map<int, int>{{1, 13}, {2, 22}}));
    EXPECT_EQ(merged(data, [](int a, int b) { return std::min(a, b); }, threads), (std::map<int, int>{{1, 11}, {2, 21}}));
    EXPECT_EQ(merged(data, [](int a, int b) { return a * b; }, threads), (std::map<int, int>{{1, 1716}, {2, 462}}));
    EXPECT_EQ(merged(data, [](int a, int b) { return a - b; }, threads), (std::map<int, int>{{1, -12}, {2, -1}}));
  }
  EXPECT_TRUE(merged({}, [](int a, int b) { return a + b; }).empty());
}

TEST(ToMap, DoesNotMergeSingleValues) {
  int calls = 0;
  const auto result = merged({11, 21, 31}, [&calls](int a, int b) {
    ++calls;
    return a + b;
  });
  EXPECT_EQ(result, (std::map<int, int>{{1, 11}, {2, 21}, {3, 31}}));
  EXPECT_EQ(calls, 0);
}

TEST(View, HasAllElementsOfAUsedStream) {
  const std::vector<int> data{1, 2, 3};
  const std::list<int> list(data.begin(), data.end());
  Stream<int> fromVector(data.begin(), data.end());
  Stream<int> fromList(list.begin(), list.end());
  for (auto *stream : {&fromVector, &fromList}) {
    EXPECT_EQ(stream->view().stream().toVector(), data);
    EXPECT_EQ(stream->view().stream().toVector(), data);
    EXPECT_EQ(stream->count(), 3);
    EXPECT_EQ(stream->view().stream().toVector(), data);
    EXPECT_EQ(stream->head(), 1);
    EXPECT_EQ(stream->view().stream().toVector(), data);
  }
}

TEST(SMap, CanHaveItsOwnOrder) {
  collection::SMap<int, int, std::greater<int>> map{{1, 10}, {3, 30}, {2, 20}};
  EXPECT_EQ(map.stream().map([](const auto &entry) { return entry.first; }).toVector(), (std::vector<int>{3, 2, 1}));
  const auto closer = [](int a, int b) { return std::abs(a - 5) < std::abs(b - 5); };
  collection::SMap<int, int, std::function<bool(int, int)>> custom({{1, 10}, {5, 50}, {8, 80}}, closer);
  EXPECT_EQ(custom.stream().map([](const auto &entry) { return entry.second; }).toVector(), (std::vector<int>{50, 80, 10}));
}

TEST(Iterator, ForEachRemainingPassesTheElements) {
  const std::vector<int> data{1, 2, 3};
  iterators::ListIterator iterator(data.begin(), data.end());
  iterator.hasNext();
  std::vector<int> seen;
  iterator.forEachRemaining([&seen](int element) { seen.push_back(element); });
  EXPECT_EQ(seen, (std::vector<int>{2, 3}));
}

TEST(FunctionsReturningReferences, WorkForGroupsAndMaps) {
  const auto people = [] { return Stream<Person>(PEOPLE.begin(), PEOPLE.end()); };
  EXPECT_EQ(people().groupedBy(nameOf).at("Ada").size(), 2);
  EXPECT_EQ(people().collect(Collectors::groupingBy<Person>(nameOf)).at("Ada").size(), 2);
  EXPECT_EQ(people().collect(Collectors::groupingByOrdered<Person>(nameOf)).at("Ada").size(), 2);
  EXPECT_EQ(people().collect(Collectors::groupingBy<Person>(nameOf, Collectors::counting())), (std::unordered_map<std::string, size_t>{{"Ada", 2}, {"Bob", 1}}));
  EXPECT_EQ(people().collect(Collectors::groupingByOrdered<Person>(nameOf, Collectors::summingLong(ageOf))), (std::map<std::string, long>{{"Ada", 77}, {"Bob", 20}}));
  EXPECT_EQ(people().parallel(3).collect(Collectors::groupingBy<Person>(nameOf, Collectors::counting())).at("Ada"), 2);
  EXPECT_EQ(people().collect(Collectors::toMap<Person>(nameOf, ageOf)), (std::map<std::string, int>{{"Ada", 41}, {"Bob", 20}}));
  EXPECT_EQ(people().collect(Collectors::toMap<Person>(nameOf, ageOf, [](int a, int b) { return a + b; })), (std::map<std::string, int>{{"Ada", 77}, {"Bob", 20}}));
  // the source keeps its elements
  EXPECT_EQ(PEOPLE[0].name, "Ada");
}

TEST(FunctionsReturningReferences, WorkForUBStream) {
  UBStream<Person> people(PEOPLE.begin(), PEOPLE.end());
  EXPECT_EQ(people.map(nameOf).toVector(), (std::vector<std::string>{"Ada", "Bob", "Ada"}));
  EXPECT_EQ(people.map(ageOf).filter([](int age) { return age > 30; }).sum(), 77);
  const std::vector<std::vector<Person>> groups{PEOPLE, {}, PEOPLE};
  EXPECT_EQ(UBStream<std::vector<Person>>(groups.begin(), groups.end()).flatten(nameOf).collect(Collectors::joining()), "Ada Bob Ada Ada Bob Ada");
}

template<typename AnyStream>
class IteratorsInVariables : public testing::Test {};
using Streams = testing::Types<Stream<int>, UBStream<int>>;
TYPED_TEST_SUITE(IteratorsInVariables, Streams);

TYPED_TEST(IteratorsInVariables, CanBePassed) {
  std::vector<int> data{1, 2, 3, 4};
  auto begin = data.begin();
  auto end = data.end();
  const auto constBegin = data.cbegin();
  EXPECT_EQ(TypeParam(begin, end).sum(), 10);
  EXPECT_EQ(TypeParam(begin, data.end()).sum(), 10);
  EXPECT_EQ(TypeParam(data.begin(), end).sum(), 10);
  EXPECT_EQ(TypeParam(constBegin, data.cend()).sum(), 10);
  EXPECT_EQ(TypeParam(std::next(begin), end).sum(), 9);
  // the variables are copied, not used up
  EXPECT_EQ(TypeParam(begin, end).count(), 4);
  EXPECT_EQ(begin, data.begin());
  const int array[] = {1, 2, 3};
  EXPECT_EQ(TypeParam(array, array + 3).sum(), 6);
  const std::list<int> list{5, 6};
  const auto first = list.begin();
  const auto last = list.end();
  EXPECT_EQ(TypeParam(first, last).toVector(), (std::vector<int>{5, 6}));
}
