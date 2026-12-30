#include <aalbatross/utils/collection/streamablevector.h>
#include <aalbatross/utils/streams/collectors.h>
#include <aalbatross/utils/streams/stream.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <deque>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include <list>
#include <memory>
#include <numeric>
#include <optional>
#include <ostream>
#include <set>
#include <string>
#include <unordered_map>
#include <vector>
namespace aalbatross::utils::test {
enum BlogPostType {
  NEWS,
  REVIEW,
  GUIDE
};

struct BlogPost {
  friend std::ostream &operator<<(std::ostream &os, const BlogPost &post) {
    os << "{title: " << post.title << " author: " << post.author << " type: " << post.type << " likes: " << post.likes << "}";
    return os;
  }
  bool operator==(const BlogPost &rhs) const {
    return title == rhs.title && author == rhs.author && type == rhs.type && likes == rhs.likes;
  }
  bool operator!=(const BlogPost &rhs) const {
    return !(rhs == *this);
  }
  std::string title;
  std::string author;
  BlogPostType type;
  int likes;
};

collection::SVector<BlogPost> getPosts() {
  return collection::SVector{
      BlogPost{"post1", "author-1", NEWS, 1},
      BlogPost{"post2", "author-2", NEWS, 12},
      BlogPost{"post3", "author-3", NEWS, 121},
      BlogPost{"post4", "author-1", REVIEW, 11},
      BlogPost{"post5", "author-2", REVIEW, 143},
      BlogPost{"post6", "author-2", GUIDE, 15},
      BlogPost{"post7", "author-2", NEWS, 10},
      BlogPost{"post8", "author-1", NEWS, 90},
      BlogPost{"post9", "author-3", GUIDE, 1004},
      BlogPost{"post10", "author-1", REVIEW, 1905}};
}

struct PostCountTitles {
  friend std::ostream &operator<<(std::ostream &ost, const PostCountTitles &titles) {
    ost << "postCount: " << titles.postCount << " titles: " << titles.titles;
    return ost;
  }
  long postCount = 0;
  std::string titles = "";
};

TEST(GroupingByFixture, GroupingBySingleColumn) {
  auto dataset = getPosts();
  auto groupedBy = dataset.stream().collect(streams::Collectors::groupingBy<BlogPost>([](auto post) { return post.type; }));
  EXPECT_EQ(groupedBy[GUIDE].size(), 2);
  EXPECT_EQ(groupedBy[REVIEW].size(), 3);
  EXPECT_EQ(groupedBy[NEWS].size(), 5);
}

struct PairHash {
  std::size_t operator()(const std::pair<BlogPostType, std::string> &k) const {
    return std::hash<std::string>()(std::to_string(k.first) + "," + k.second);
  }
};

struct TripletHash {
  std::size_t operator()(const std::tuple<BlogPostType, std::string, int> &k) const {
    auto [postType, author, likes] = k;
    return std::hash<std::string>()(std::to_string(postType) + "," + author + "," + std::to_string(likes));
  }
};

struct PairEqual {
  bool operator()(const std::pair<BlogPostType, std::string> &lhs, const std::pair<BlogPostType, std::string> &rhs) const {
    return lhs.first == rhs.first && lhs.second == rhs.second;
  }
};

struct TripletEqual {
  bool operator()(const std::tuple<BlogPostType, std::string, int> &lhs, const std::tuple<BlogPostType, std::string, int> &rhs) const {
    auto [postType1, author1, likes1] = lhs;
    auto [postType2, author2, likes2] = rhs;
    return postType1 == postType2 && author1 == author2 && likes1 == likes2;
  }
};

TEST(GroupingByFixture, GroupingBySingleColumnModifiedKeyType) {
  auto dataset = getPosts();

  auto groupedBy = dataset.stream().collect(
      streams::Collectors::groupingBy<BlogPost>([](auto post) { return std::pair{post.type, post.author}; }, PairHash(), PairEqual()));

  EXPECT_EQ(groupedBy.size(), 7);

  auto groupedBy2 = dataset.stream().collect(
      streams::Collectors::groupingBy<BlogPost>([](auto post) { return std::tuple{post.type, post.author, post.likes}; }, TripletHash(), TripletEqual()));

  EXPECT_EQ(groupedBy2.size(), 10);
}

TEST(GroupingByFixture, GroupingBySingleColumnModifiedValueType) {
  auto dataset = getPosts();

  auto comparator = [](auto a_1, auto a_2) {
    return a_1.likes < a_2.likes;
  };

  auto groupedBy = dataset.stream().collect(
      streams::Collectors::groupingBy<BlogPost>([](auto post) { return post.type; },
                                                streams::Collectors::toSet<BlogPost, decltype(comparator)>(comparator)));

  EXPECT_EQ(groupedBy.at(GUIDE).size(), 2);
  EXPECT_EQ(groupedBy.at(REVIEW).size(), 3);
  EXPECT_EQ(groupedBy.at(NEWS).size(), 5);
}

TEST(GroupingByFixture, GroupingByMultipleFields) {
  auto dataset = getPosts();

  auto groupedBy = dataset.stream().collect(
      streams::Collectors::groupingBy<BlogPost>([](auto post) { return post.author; },
                                                streams::Collectors::groupingBy<BlogPost>([](auto post) { return post.type; })));

  EXPECT_EQ(3, groupedBy.size());
}

TEST(GroupingByFixture, AggFromGroupedResult) {
  auto dataset = getPosts();

  auto groupedBy = dataset.stream().collect(
      streams::Collectors::groupingBy<BlogPost>([](auto post) { return post.type; },
                                                streams::Collectors::averaging([](auto post) { return post.likes; })));

  auto EPSILON = std::numeric_limits<double>::epsilon();
  EXPECT_TRUE((groupedBy[NEWS] - 46.8) <= EPSILON);
  EXPECT_TRUE((groupedBy[GUIDE] - 509.5) <= EPSILON);

  auto groupedBy2 = dataset.stream().collect(
      streams::Collectors::groupingBy<BlogPost>([](auto post) { return post.type; },
                                                streams::Collectors::summingLong([](auto post) { return post.likes; })));

  EXPECT_EQ(groupedBy2[NEWS], 234);
  EXPECT_EQ(groupedBy2[REVIEW], 2059);
  EXPECT_EQ(groupedBy2[GUIDE], 1019);
}

TEST(GroupingByFixture, MaxMinFromGroupedResult) {
  auto dataset = getPosts();

  auto groupedBy = dataset.stream().collect(
      streams::Collectors::groupingBy<BlogPost>([](auto post) { return post.type; },
                                                streams::Collectors::maxBy<BlogPost>([](auto post1, auto post2) { return post2.likes - post1.likes; })));
  EXPECT_TRUE(groupedBy[NEWS].has_value());
  EXPECT_TRUE(groupedBy[REVIEW].has_value());
  EXPECT_TRUE(groupedBy[GUIDE].has_value());

  EXPECT_EQ(groupedBy[NEWS].value().likes, 90);
  EXPECT_EQ(groupedBy[REVIEW].value().likes, 1905);
  EXPECT_EQ(groupedBy[GUIDE].value().likes, 1004);
}

TEST(GroupingByFixture, MappingGroupedResultToDifferentType) {
  auto dataset = getPosts();

  auto groupedBy = dataset.stream().collect(
      streams::Collectors::groupingBy<BlogPost>([](auto post) { return post.type; },
                                                streams::Collectors::mapping([](auto post) { return post.title; }, streams::Collectors::joining(", ", "Post titles: [", "]"))));

  EXPECT_STREQ(groupedBy[NEWS].c_str(), "Post titles: [post1, post2, post3, post7, post8]");
  EXPECT_STREQ(groupedBy[REVIEW].c_str(), "Post titles: [post4, post5, post10]");
  EXPECT_EQ(groupedBy[GUIDE], "Post titles: [post6, post9]");
}

TEST(GroupingByFixture, AggregatingMultipleAttributesGroupedResult) {
  auto dataset = getPosts();

  auto groupedBy = dataset.stream().collect(
      streams::Collectors::groupingBy<BlogPost>([](auto post) { return post.author; },
                                                streams::Collectors::collectingAndThen(streams::Collectors::toVector<BlogPost>(), [](auto posts) {
                                                  streams::Stream<BlogPost> postStream(posts.begin(), posts.end());
                                                  long count = postStream
                                                                   .map([](auto post) { return post.title; })
                                                                   .collect(streams::Collectors::counting());
                                                  std::string titles = postStream
                                                                           .map([](auto post) { return post.title; })
                                                                           .collect(streams::Collectors::joining(" : "));

                                                  return PostCountTitles{count, titles};
                                                })));

  EXPECT_EQ(groupedBy["author-1"].postCount, 4);
  EXPECT_EQ(groupedBy["author-2"].postCount, 4);
  EXPECT_EQ(groupedBy["author-3"].postCount, 2);
}

TEST(StreamCollectFixture, EmptySource) {
  std::vector<int> empty;
  streams::Stream<int> stream(empty.begin(), empty.end());
  auto isEven = [](int element) { return element % 2 == 0; };

  EXPECT_EQ(stream.collect(streams::Collectors::counting()), 0);
  EXPECT_EQ(stream.collect(streams::Collectors::summingLong([](int element) { return element; })), 0);
  EXPECT_TRUE(std::isnan(stream.collect(streams::Collectors::averaging())));
  EXPECT_TRUE(stream.collect(streams::Collectors::groupingBy<int>(isEven)).empty());
  EXPECT_TRUE(stream.collect(streams::Collectors::groupingBy<int>(isEven, streams::Collectors::counting())).empty());
  EXPECT_TRUE(stream.collect(streams::Collectors::groupingByOrdered<int>(isEven, streams::Collectors::counting())).empty());
  EXPECT_TRUE(stream.collect(streams::Collectors::partitioningBy<int>(isEven)).empty());
  EXPECT_TRUE(stream.collect(streams::Collectors::partitioningBy<int>(isEven, streams::Collectors::counting())).empty());

  std::vector<std::string> noStrings;
  EXPECT_EQ(streams::Stream<std::string>(noStrings.begin(), noStrings.end()).collect(streams::Collectors::joining(",", "[", "]")), "[]");
}

TEST(StreamCollectFixture, PartitionHasOnlySeenSides) {
  std::vector data{2, 4, 6};
  streams::Stream<int> stream(data.begin(), data.end());
  auto result = stream.collect(streams::Collectors::partitioningBy<int>([](int element) { return element % 2 == 0; }, streams::Collectors::counting()));
  EXPECT_THAT(result, ::testing::ElementsAre(::testing::Pair(true, 3)));
}

template<typename Container>
void expectRepeatableCollect(Container data) {
  const Container original = data;
  streams::Stream<int> stream(data.begin(), data.end());
  // twice: a terminal operation must rewind the source and leave it unchanged
  for (int i = 0; i < 2; i++) {
    EXPECT_THAT(stream.collect(streams::Collectors::toVector<int>()), ::testing::ElementsAre(3, 1, 2));
    EXPECT_EQ(stream.map([](int element) { return element * 2; }).collect(streams::Collectors::summingLong([](int element) { return element; })), 12);
    EXPECT_EQ(stream.count(), 3);
  }
  EXPECT_EQ(data, original);
}

TEST(StreamCollectFixture, CollectFromAnySource) {
  expectRepeatableCollect(std::vector{3, 1, 2});
  expectRepeatableCollect(std::array{3, 1, 2});
  expectRepeatableCollect(std::deque{3, 1, 2});
  expectRepeatableCollect(std::list{3, 1, 2});

  std::vector<bool> flags{true, false, true};
  EXPECT_EQ(streams::Stream<bool>(flags.begin(), flags.end()).collect(streams::Collectors::counting()), 3);
}

struct CollidingHash {
  std::size_t operator()(int) const { return 7; }
};

TEST(StreamCollectFixture, GroupingManyKeys) {
  std::vector<int> data;
  for (int i = 0; i < 3000; i++) {
    data.emplace_back((i * 7919) % 1000 - 500);
  }
  std::unordered_map<int, std::vector<int>> expected;
  std::unordered_map<int, size_t> expectedCounts;
  std::unordered_map<std::string, size_t> expectedNames;
  for (int element : data) {
    expected[element].emplace_back(element);
    expectedCounts[element]++;
    expectedNames[std::to_string(element)]++;
  }
  streams::Stream<int> stream(data.begin(), data.end());
  auto identity = [](int element) { return element; };

  EXPECT_EQ(stream.collect(streams::Collectors::groupingBy<int>(identity)), expected);
  EXPECT_EQ(stream.collect(streams::Collectors::groupingBy<int>(identity, streams::Collectors::counting())), expectedCounts);
  EXPECT_EQ(stream.collect(streams::Collectors::groupingBy<int>([](int element) { return std::to_string(element); }, streams::Collectors::counting())), expectedNames);

  auto colliding = stream.collect(streams::Collectors::groupingBy<int>(identity, streams::Collectors::counting(), CollidingHash()));
  EXPECT_EQ(colliding.size(), expectedCounts.size());
  for (const auto &[key, count] : expectedCounts) {
    EXPECT_EQ(colliding.at(key), count);
  }
}

TEST(StreamCollectFixture, SetsFromAnyOrder) {
  // long enough to give up on ascending input, which then follows
  std::vector<int> mixed;
  for (int i = 0; i < 2000; i++) {
    mixed.emplace_back(i < 1000 ? (i * 7919) % 1000 : i - 500);
  }
  EXPECT_EQ(streams::Stream<int>(mixed.begin(), mixed.end()).toSet(), std::set<int>(mixed.begin(), mixed.end()));

  for (auto data : {std::vector{1, 2, 3, 4}, std::vector{4, 3, 2, 1}, std::vector{3, 1, 4, 1, 2, 3, 2, 4}}) {
    streams::Stream<int> stream(data.begin(), data.end());
    EXPECT_THAT(stream.toSet(), ::testing::ElementsAre(1, 2, 3, 4));
    EXPECT_THAT(stream.distinct().toVector(), ::testing::ElementsAre(1, 2, 3, 4));
  }
}

// more elements than fit in one chunk, from sources with and without random access
template<typename Container>
void expectChainMatchesLoop() {
  Container data;
  for (int i = 0; i < 10000; i++) {
    data.emplace_back((i * 7919) % 10007);
  }
  std::vector<int> expected;
  for (int element : data) {
    if (element * 2 % 3 == 0) {
      expected.emplace_back(element * 2);
    }
  }
  streams::Stream<int> stream(data.begin(), data.end());
  auto chain = stream.map([](int element) { return element * 2; }).filter([](int element) { return element % 3 == 0; });

  EXPECT_EQ(chain.toVector(), expected);
  EXPECT_EQ(chain.count(), expected.size());
  EXPECT_EQ(chain.sum(), std::accumulate(expected.begin(), expected.end(), 0));
  EXPECT_EQ(chain.collect(streams::Collectors::toVector<int>()), expected);
  EXPECT_EQ(chain.skip(2500).limit(700).toVector(), std::vector<int>(expected.begin() + 2500, expected.begin() + 3200));
  EXPECT_EQ(chain.skip(expected.size() + 1).count(), 0);
  EXPECT_EQ(chain.reverse().toVector(), std::vector<int>(expected.rbegin(), expected.rend()));
  EXPECT_EQ(stream.count(), data.size());
}

TEST(StreamChainFixture, MatchesLoop) {
  expectChainMatchesLoop<std::vector<int>>();
  expectChainMatchesLoop<std::deque<int>>();
  expectChainMatchesLoop<std::list<int>>();
}

TEST(StreamChainFixture, MapsThroughSeveralTypes) {
  std::vector<std::string> data{"a", "bbb", "cc"};
  streams::Stream<std::string> stream(data.begin(), data.end());
  auto result = stream.map([](const std::string &element) { return element.size(); })
                    .map([](size_t element) { return element * 0.5; })
                    .filter([](double element) { return element > 0.5; })
                    .map([](double element) { return element > 1; })
                    .toVector();
  EXPECT_EQ(result, (std::vector<bool>{true, false}));
  EXPECT_EQ(data, (std::vector<std::string>{"a", "bbb", "cc"}));
}

struct Naturals final : public iterators::Iterator<int> {
  bool hasNext() override {
    ++current;
    return true;
  }
  std::optional<int> next() override { return current; }
  void reset() override { current = 0; }
  int current = 0;
};

TEST(StreamChainFixture, LimitStopsEndlessSource) {
  streams::Stream<int> stream(std::make_shared<Naturals>());
  auto squares = stream.map([](int element) { return element * element; }).limit(4);
  EXPECT_THAT(squares.toVector(), ::testing::ElementsAre(1, 4, 9, 16));
  EXPECT_THAT(squares.toVector(), ::testing::ElementsAre(1, 4, 9, 16));
  EXPECT_EQ(stream.limit(0).count(), 0);
}

TEST(StreamChainFixture, SearchesStopAtFirstAnswer) {
  // would never return if the whole source were read
  streams::Stream<int> stream(std::make_shared<Naturals>());
  auto odd = stream.filter([](int element) { return element % 2 == 1; });
  EXPECT_EQ(odd.head(), 1);
  EXPECT_EQ(odd.find([](int element) { return element > 5000; }), 5001);
  EXPECT_TRUE(odd.anyMatch([](int element) { return element == 7001; }));
  EXPECT_FALSE(odd.allMatch([](int element) { return element < 7001; }));
  EXPECT_FALSE(odd.noneMatch([](int element) { return element == 7001; }));
}

TEST(StreamChainFixture, SearchesReadEverythingWithoutAnswer) {
  std::vector<int> data(5000, 1);
  streams::Stream<int> stream(data.begin(), data.end());
  auto isTwo = [](int element) { return element == 2; };
  EXPECT_FALSE(stream.anyMatch(isTwo));
  EXPECT_TRUE(stream.noneMatch(isTwo));
  EXPECT_FALSE(stream.find(isTwo).has_value());
  EXPECT_TRUE(stream.allMatch([](int element) { return element == 1; }));
  data.back() = 2;
  EXPECT_TRUE(stream.anyMatch(isTwo));
  EXPECT_EQ(stream.find(isTwo), 2);

  auto nothing = stream.filter([](int element) { return element > 2; });
  EXPECT_FALSE(nothing.head().has_value());
  EXPECT_FALSE(nothing.sorted(std::less<>()).head().has_value());
  EXPECT_FALSE(nothing.anyMatch(isTwo));
  EXPECT_TRUE(nothing.allMatch(isTwo));
  EXPECT_TRUE(nothing.noneMatch(isTwo));

  std::vector<bool> flags{false, true};
  streams::Stream<bool> flagStream(flags.begin(), flags.end());
  EXPECT_EQ(flagStream.head(), false);
  EXPECT_TRUE(flagStream.anyMatch([](bool flag) { return flag; }));
}

TEST(StreamChainFixture, TailMinMaxAcrossChunks) {
  std::vector<int> data;
  for (int i = 0; i < 10000; i++) {
    data.emplace_back((i * 7919) % 10007 - 5000);
  }
  streams::Stream<int> stream(data.begin(), data.end());
  EXPECT_EQ(stream.tail(), data.back());
  EXPECT_EQ(stream.max(), *std::max_element(data.begin(), data.end()));
  EXPECT_EQ(stream.min(), *std::min_element(data.begin(), data.end()));

  auto nothing = stream.filter([](int) { return false; });
  EXPECT_FALSE(nothing.tail().has_value());
  EXPECT_FALSE(nothing.max().has_value());
  EXPECT_FALSE(nothing.min().has_value());
}

struct Ranked {
  bool operator<(const Ranked &other) const { return rank < other.rank; }
  int rank;
  std::string name;
};

TEST(StreamChainFixture, MinMaxKeepFirstOfEquals) {
  std::vector<Ranked> data{{1, "low"}, {2, "high"}, {1, "low again"}, {2, "high again"}};
  streams::Stream<Ranked> stream(data.begin(), data.end());
  EXPECT_EQ(stream.max()->name, "high");
  EXPECT_EQ(stream.min()->name, "low");
  EXPECT_EQ(stream.tail()->name, "high again");
  EXPECT_EQ(data[1].name, "high");
}

TEST(StreamChainFixture, CustomMapperConstructor) {
  auto doubled = [](iterators::Iterator<int> &source) -> std::unique_ptr<iterators::Iterator<int>> {
    std::vector<int> result;
    while (source.hasNext()) {
      result.emplace_back(source.next().value() * 2);
    }
    return std::make_unique<iterators::ListIteratorView<std::vector<int>>>(result);
  };
  std::vector data{1, 2, 3};
  auto source = std::make_shared<iterators::ListIterator<std::vector<int>::iterator>>(data.begin(), data.end());
  streams::Stream<int> stream(source, doubled);
  EXPECT_THAT(stream.filter([](int element) { return element > 2; }).toVector(), ::testing::ElementsAre(4, 6));
}

}// namespace aalbatross::utils::test
