#include <aalbatross/utils/collection/streamablevector.h>
#include <aalbatross/utils/streams/collectors.h>
#include <aalbatross/utils/streams/stream.h>

#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include <array>
#include <cmath>
#include <deque>
#include <list>
#include <set>
#include <ostream>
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

}// namespace aalbatross::utils::test
