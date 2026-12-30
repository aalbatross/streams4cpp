#include <array>
#include <iterator>
#include <list>
#include <memory>
#include <set>
#include <string>
#include <vector>

#include <aalbatross/utils/iterators/listiterator_view.h>

#include <gmock/gmock.h>
#include <gtest/gtest.h>

namespace aalbatross::utils::test {
TEST(ListIteratorViewFixture, ReturnListOfValues) {
  std::vector vec{1, 2, 3, 4, 5};
  iterators::ListIteratorView iter(vec);

  std::vector<int> out;
  while (iter.hasNext()) {
    auto next = iter.next();
    if (next.has_value()) {
      out.emplace_back(next.value());
    }
  }

  ASSERT_EQ(out.size(), vec.size());
  EXPECT_THAT(out, ::testing::ElementsAre(1, 2, 3, 4, 5));
}

TEST(ListIteratorViewFixture, ReturnListOfStrings) {
  std::vector vec{"one", "two", "three", "four", "five"};
  iterators::ListIteratorView iter(vec);

  std::vector<std::string> out;
  while (iter.hasNext()) {
    auto next = iter.next();
    if (next.has_value()) {
      out.emplace_back(next.value());
    }
  }

  ASSERT_EQ(out.size(), vec.size());
  EXPECT_THAT(out,
              ::testing::ElementsAre("one", "two", "three", "four", "five"));
}

TEST(ListIteratorViewFixture, ReturnListOfStringsWithReplay) {
  std::vector vec{"one", "two", "three", "four", "five"};
  iterators::ListIteratorView iter(vec);

  std::vector<std::string> out;
  while (iter.hasNext()) {
    auto next = iter.next();
    if (next.has_value()) {
      out.emplace_back(next.value());
    }
  }

  iter.reset();
  std::vector<std::string> out1;
  while (iter.hasNext()) {
    auto next = iter.next();
    if (next.has_value()) {
      out1.emplace_back(next.value());
    }
  }

  ASSERT_EQ(out.size(), vec.size());
  ASSERT_EQ(out1.size(), vec.size());

  EXPECT_THAT(out,
              ::testing::ElementsAre("one", "two", "three", "four", "five"));
  EXPECT_THAT(out1,
              ::testing::ElementsAre("one", "two", "three", "four", "five"));
}

TEST(ListIteratorViewFixture, ReturnListOfArraysWithReplay) {
  std::array<std::string, 5> arr{"one", "two", "three", "four", "five"};
  iterators::ListIteratorView iter(arr);

  std::vector<std::string> out;
  while (iter.hasNext()) {
    auto next = iter.next();
    if (next.has_value()) {
      out.emplace_back(next.value());
    }
  }

  iter.reset();
  std::vector<std::string> out1;
  while (iter.hasNext()) {
    auto next = iter.next();
    if (next.has_value()) {
      out1.emplace_back(next.value());
    }
  }

  ASSERT_EQ(out.size(), arr.size());
  ASSERT_EQ(out1.size(), arr.size());

  EXPECT_THAT(out,
              ::testing::ElementsAre("one", "two", "three", "four", "five"));
  EXPECT_THAT(out1,
              ::testing::ElementsAre("one", "two", "three", "four", "five"));
}

TEST(ListIteratorViewFixture, ReturnSetWithReplay) {
  std::set<std::string> set{"one", "two", "three", "four", "five"};
  iterators::ListIteratorView iter(set);

  std::vector<std::string> out;
  while (iter.hasNext()) {
    auto next = iter.next();
    if (next.has_value()) {
      out.emplace_back(next.value());
    }
  }

  iter.reset();
  std::vector<std::string> out1;
  while (iter.hasNext()) {
    auto next = iter.next();
    if (next.has_value()) {
      out1.emplace_back(next.value());
    }
  }

  ASSERT_EQ(out.size(), set.size());
  ASSERT_EQ(out1.size(), set.size());

  EXPECT_THAT(out,
              ::testing::UnorderedElementsAre("one", "two", "three", "four", "five"));
  EXPECT_THAT(out1,
              ::testing::UnorderedElementsAre("one", "two", "three", "four", "five"));
}

auto getIterator() {
  std::set<std::string> set{"one", "two", "three", "four", "five"};
  return iterators::ListIteratorView(set);
}

TEST(ListIteratorViewFixture, ReturnViewableIterator) {
  std::set<std::string> set{"one", "two", "three", "four", "five"};
  auto iter = getIterator();

  std::vector<std::string> out;
  while (iter.hasNext()) {
    auto next = iter.next();
    if (next.has_value()) {
      out.emplace_back(next.value());
    }
  }

  iter.reset();
  std::vector<std::string> out1;
  while (iter.hasNext()) {
    auto next = iter.next();
    if (next.has_value()) {
      out1.emplace_back(next.value());
    }
  }

  ASSERT_EQ(out.size(), set.size());
  ASSERT_EQ(out1.size(), set.size());

  EXPECT_THAT(out,
              ::testing::UnorderedElementsAre("one", "two", "three", "four", "five"));
  EXPECT_THAT(out1,
              ::testing::UnorderedElementsAre("one", "two", "three", "four", "five"));
}

TEST(ListIteratorViewFixture, ReturnEmptyListIterator) {
  std::set<std::string> emptySet{};
  iterators::ListIteratorView iter(emptySet);

  std::vector<std::string> out;
  while (iter.hasNext()) {
    auto next = iter.next();
    if (next.has_value()) {
      out.emplace_back(next.value());
    }
  }

  ASSERT_EQ(out.size(), emptySet.size());

  EXPECT_THAT(out,
              ::testing::UnorderedElementsAre());
}

// the original is destroyed before the copy is used, so sharing its elements would be detected by a sanitizer
template<typename Container>
void expectIndependentCopies(Container data) {
  using View = iterators::ListIteratorView<Container>;
  const std::vector<typename Container::value_type> all(data.begin(), data.end());
  const std::vector<typename Container::value_type> rest(std::next(all.begin()), all.end());

  auto original = std::make_unique<View>(data);
  ASSERT_TRUE(original->hasNext());
  auto copied = std::make_unique<View>(*original);
  Container other = data;
  View copyAssigned(other);
  copyAssigned = *original;
  EXPECT_EQ(original->remaining(), rest);
  original.reset();

  // the position is copied too, and consuming one does not affect the other
  EXPECT_EQ(copyAssigned.remaining(), rest);
  View moved(std::move(*copied));
  copied.reset();
  EXPECT_EQ(moved.next(), all.front());
  EXPECT_EQ(moved.remaining(), rest);
  moved.reset();
  EXPECT_EQ(moved.remaining(), all);

  auto source = std::make_unique<View>(data);
  View moveAssigned(other);
  moveAssigned = std::move(*source);
  source.reset();
  EXPECT_EQ(moveAssigned.remaining(), all);
}

TEST(ListIteratorViewFixture, CopiesAndMovesAreIndependent) {
  expectIndependentCopies(std::vector<int>{1, 2, 3});
  expectIndependentCopies(std::array<int, 3>{1, 2, 3});
  expectIndependentCopies(std::set<int>{1, 2, 3});
  expectIndependentCopies(std::list<std::string>{"a", "b", "c"});
}

}// namespace aalbatross::utils::test