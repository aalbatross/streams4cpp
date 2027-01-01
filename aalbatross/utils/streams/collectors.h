#ifndef INCLUDED_STREAMS4CPP_COLLECTORS_H_
#define INCLUDED_STREAMS4CPP_COLLECTORS_H_
#include "collector.h"
#include "grouptable.h"
#include "sortedvalues.h"

#include <algorithm>
#include <array>
#include <iterator>
#include <map>
#include <memory>
#include <numeric>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>
namespace aalbatross::utils::streams {
/**
 * \class Collectors
 * \brief Implementations of Collector that implement various useful reduction operations, such as accumulating elements into collections, summarizing elements according to various criteria, etc.
*
*    The following are examples of using the predefined collectors to perform common mutable reduction tasks:
*
*
*    // Accumulate names into a List <br/>
*    auto list = people.stream()
*                   .map([](auto people){return people.name;})
*                   .collect(Collectors::toVector<std::string>());
*
*    // Accumulate names into a TreeSet <br/>
*    auto set = people.stream()
*                      .map([](auto people){return people.name;})
*                      .collect(Collectors.toSet<std::string>());
*
*    // Convert elements to strings and concatenate them, separated by commas <br/>
*    auto joined = things.stream()
*                    .map([](auto thing){return toString(thing);})
*                    .collect(Collectors::joining(", "));
*
*    // Compute sum of salaries of employee <br/>
*    auto total = employees.stream()
*                .collect(Collectors::summingDouble([](auto emp){return emp.salary;}));
*
*    // Group employees by department <br/>
*    std::map<Department, std::vector<Employee>> byDept = employees.stream()
*                                             .collect(Collectors.groupingByOrdered<Employee>([](auto emp){return emp.dept;}));
*
*    // Compute sum of salaries by department <br/>
*    std::map<Department, double> totalByDept = employees.stream()
*                                           .collect(Collectors.groupingByOrdered<Employee>([](auto emp){return emp.dept;},
*                                                                          Collectors::summingDouble([](auto emp){return emp.salary;})));
*
*    // Partition students into passing and failing <br/>
*    std::map<bool, std::vector<Student>> passingFailing = students.stream()
*                                                 .collect(Collectors::partitioningBy<Student>([](auto student) {return s.getGrade() >= PASS_THRESHOLD}));
*
*
*/
struct Collectors final {
 private:
  template<typename Supplier>
  using StateOf = std::decay_t<std::invoke_result_t<const Supplier &>>;

  template<typename Allocator, typename Value>
  using Rebind = typename std::allocator_traits<Allocator>::template rebind_alloc<Value>;

  /// State of key in groups, created by supplier the first time the key is seen.
  template<typename Map, typename Key, typename Supplier>
  static auto &stateFor(Map &groups, Key &&key, const Supplier &supplier) {
    auto position = groups.find(key);
    if (position == groups.end()) {
      position = groups.emplace(std::forward<Key>(key), supplier()).first;
    }
    return position->second;
  }

  /// Collector around a downstream one. It can only combine its states if the downstream collector can.
  template<typename Downstream, typename Supplier, typename Accumulator, typename Finisher, typename Combiner>
  static auto nesting(Supplier supplier, Accumulator accumulator, Finisher finisher, Combiner combiner) {
    if constexpr (IsCombining<Downstream>::value) {
      return streams::Collector{std::move(supplier), std::move(accumulator), std::move(finisher), std::move(combiner)};
    } else {
      return streams::Collector{std::move(supplier), std::move(accumulator), std::move(finisher)};
    }
  }

  /// Lets lambdas that are only used with combining accumulators compile with the others.
  template<typename Accumulator, typename State>
  static void combineWith(const Accumulator &accumulate, State &state, State &&later) {
    accumulate.combine(state, std::move(later));// NOLINT(bugprone-move-forwarding-reference): state makes this an rvalue reference
  }

  /// The element that is better than all before it.
  template<typename T, typename Better>
  static auto selecting(Better isBetter) {
    const auto select = [isBetter](std::optional<T> &best, const T &candidate) {
      if (!best || isBetter(candidate, *best)) {
        best.emplace(candidate);
      }
    };
    return streams::Collector{[] { return std::optional<T>(); },
                              [select](std::optional<T> &best, const auto &element) { select(best, element); },
                              [](std::optional<T> &best) { return std::move(best); },
                              [select](std::optional<T> &best, std::optional<T> &&later) {
                                if (later) {
                                  select(best, *later);
                                }
                              }};
  }

 public:
  /**
  * \fn auto averaging(TypeToDouble &&mapper)
  * \brief Returns a Collector that produces the arithmetic mean of a double-valued function applied to the input elements. If no elements are present, the result is not a number (NaN).
  * @tparam TypeToDouble a function extracting the property to be averaged
  * @param mapper
  * @return a Collector that produces the arithmetic mean of a derived property
  */
  template<typename TypeToDouble>
  static auto averaging(TypeToDouble &&mapper) {
    using State = std::pair<double, size_t>;
    return streams::Collector{[] { return State{0, 0}; },
                              [mapper](State &state, const auto &element) {
                                state.first += static_cast<double>(mapper(element));
                                ++state.second;
                              },
                              [](State &state) -> double {
                                return state.first / static_cast<double>(state.second);
                              },
                              [](State &state, State &&later) {
                                state.first += later.first;
                                state.second += later.second;
                              }};
  }

  /**
  * \fn auto averaging()
  * \brief Returns a Collector that produces the arithmetic mean of the input elements. If no elements are present, the result is not a number (NaN).
  * @return a Collector that produces the arithmetic mean of a derived property
  */
  static auto averaging() {
    return averaging([](auto &element) { return element; });
  }

  /**
   * \fn auto counting()
   * \brief Returns a Collector accepting elements of type T that counts the number of input elements.
   * @return a Collector that counts the input elements
   */
  static auto counting() {
    return streams::Collector{[] { return size_t{0}; },
                              detail::CountElement{},
                              [](size_t &count) -> size_t { return count; },
                              [](size_t &count, size_t &&later) { count += later; }};
  }

  /**
   * \fn auto summingLong(TypeToLong &&mapper)
   * \brief Returns a Collector that produces the sum of a long-valued function applied to the input elements.
   * @tparam TypeToLong Type of function extracting the property to be summed
   * @param mapper
   * @return a Collector that produces the sum of a derived property
   */
  template<typename TypeToLong>
  static auto summingLong(TypeToLong &&mapper) {
    return streams::Collector{[] { return long{0}; },
                              [mapper](long &sum, const auto &element) {
                                sum += static_cast<long>(mapper(element));
                              },
                              [](long &sum) -> long { return sum; },
                              [](long &sum, long &&later) { sum += later; }};
  }

  /**
   * \fn auto summingDouble(TypeToDouble &&mapper)
   * \brief Returns a Collector that produces the sum of a double-valued function applied to the input elements.
   * @tparam TypeToDouble Type of function extracting the property to be summed
   * @param mapper
   * @return a Collector that produces the sum of a derived property
   */
  template<typename TypeToDouble>
  static auto summingDouble(TypeToDouble &&mapper) {
    return streams::Collector{[] { return double{0}; },
                              [mapper](double &sum, const auto &element) {
                                sum += static_cast<double>(mapper(element));
                              },
                              [](double &sum) -> double { return sum; },
                              [](double &sum, double &&later) { sum += later; }};
  }

  /**
   * \fn auto collectingAndThen(Collector<Supplier, Accumulator, Finisher> &&collector, Mapper &&mapper)
   * \brief Adapts a Collector to perform an additional finishing transformation.
   * @tparam Supplier Type of Supplier Function of the collector
   * @tparam Accumulator Type of Accumulator Function of the collector
   * @tparam Finisher Type of the Finisher Function of the collector
   * @tparam Mapper type of Finisher function to be applied to the final result of the downstream collector
   * @param collector
   * @param mapper
   * @return a collector which performs the action of the downstream collector, followed by an additional finishing step
   */
  template<typename Supplier, typename Accumulator, typename Finisher, typename Mapper>
  static auto collectingAndThen(Collector<Supplier, Accumulator, Finisher> &&collector, Mapper &&mapper) {
    return streams::Collector{collector.supplier(),
                              collector.accumulator(),
                              [finish = collector.finisher(), mapper](StateOf<Supplier> &intermediate) {
                                return mapper(finish(intermediate));
                              }};
  }

  /**
   * \fn auto groupingByOrdered(Classifier &&mapper, Compare cmp = Compare(), Allocator allocator = Allocator())
   * \brief Returns a Collector implementing a "group by" operation on input elements of type T, grouping elements according to a classification function, and returning the results in a Map.
   * @tparam T input element type
   * @tparam Classifier the type of classifier function mapping input elements to keys
   * @tparam K Key type
   * @tparam Compare Comparator for resulting map
   * @tparam Allocator Allocator for resulting map
   * @param mapper
   * @param cmp
   * @param allocator
   * @return a Collector implementing the group-by operation
   */
  template<typename T, typename Classifier, typename K = std::decay_t<std::invoke_result_t<Classifier, T>>, typename Compare = std::less<K>,
           class Allocator = std::allocator<std::pair<const K, std::vector<T>>>>
  static auto groupingByOrdered(Classifier &&mapper, Compare cmp = Compare(), Allocator allocator = Allocator()) {
    using Groups = std::map<K, std::vector<T>, Compare, Allocator>;
    return streams::Collector{[cmp, allocator] { return Groups(cmp, allocator); },
                              [mapper](Groups &groups, const T &element) {
                                groups.try_emplace(mapper(element)).first->second.emplace_back(element);
                              },
                              [](Groups &groups) { return std::move(groups); },
                              [](Groups &groups, Groups &&later) {
                                groups.merge(later);// leaves the groups that exist in both
                                for (auto &group : later) {
                                  detail::append(groups.find(group.first)->second, group.second);
                                }
                              }};
  }

  /**
   * \fn auto groupingBy(Classifier &&mapper, Hash hash = Hash(), KeyEqual keyEqual = KeyEqual(), Allocator allocator = Allocator())
   * \brief Returns a Collector implementing a "group by" operation on input elements of type T, grouping elements according to a classification function, and returning the results in a Unordered Map.
   * @tparam T input elements type
   * @tparam Classifier the type of classifier function mapping input elements to keys
   * @tparam K Key type
   * @tparam Hash Hash of Key
   * @tparam KeyEqual Equals for Key
   * @tparam Allocator Allocator for resulting map
   * @param mapper
   * @param hash
   * @param keyEqual
   * @param allocator
   * @return
   */
  template<typename T, typename Classifier, typename K = std::decay_t<std::invoke_result_t<Classifier, T>>, class Hash = std::hash<K>,
           class KeyEqual = std::equal_to<K>,
           class Allocator = std::allocator<std::pair<const K, std::vector<T>>>>
  static auto groupingBy(Classifier &&mapper, const Hash &hash = Hash(), const KeyEqual &keyEqual = KeyEqual(), const Allocator &allocator = Allocator()) {
    using Groups = GroupTable<K, std::vector<T>, Hash, KeyEqual, Allocator>;
    return streams::Collector{[hash, keyEqual, allocator] { return Groups(hash, keyEqual, allocator); },
                              [mapper](Groups &groups, const T &element) {
                                groups.stateFor(mapper(element), [] { return std::vector<T>(); }).emplace_back(element);
                              },
                              [hash, keyEqual, allocator](Groups &groups) {
                                std::unordered_map<K, std::vector<T>, Hash, KeyEqual, Allocator> result(groups.size(), hash, keyEqual, allocator);
                                for (auto &group : groups) {
                                  result.emplace(std::move(group.first), std::move(group.second));
                                }
                                return result;
                              },
                              [](Groups &groups, Groups &&later) {
                                for (auto &group : later) {
                                  detail::append(groups.stateFor(std::move(group.first), [] { return std::vector<T>(); }), group.second);
                                }
                              }};
  }

  /**
   * \fn auto groupingByOrdered(Classifier &&mapper, Collector<Supplier, Accumulator, Finisher> &&collector, Compare cmp = Compare(), Allocator allocator = Allocator())
   * \brief Returns a Collector implementing a cascaded "group by" operation on input elements of type T, grouping elements according to a classification function, and then performing a reduction operation on the values associated with a given key using the specified downstream Collector.
   *
   * There are no guarantees on the type, mutability, serializability, or thread-safety of the Map returned.
   * // Compute sum of salaries by department <br/>
   *    std::map<Department, double> totalByDept = employees.stream()
   *                                           .collect(Collectors.groupingByOrdered<Employee>([](auto emp){return emp.dept;},
   *                                                                          Collectors::summingDouble([](auto emp){return emp.salary;})));
   * @tparam T type of input element
   * @tparam Classifier type of classifier function mapping input elements to keys
   * @tparam K type of keys
   * @tparam Supplier type of Supplier of downstream collector
   * @tparam Accumulator type of Accumulator of downstream collector
   * @tparam Finisher type of Finisher of downstream collector
   * @tparam Compare type of Comparator for returning map
   * @tparam Allocator type of Allocator for returning map
   * @param mapper
   * @param collector
   * @param cmp
   * @param allocator
   * @return a Collector implementing the cascaded group-by operation
   */
  template<typename T, typename Classifier, typename K = std::decay_t<std::invoke_result_t<Classifier, T>>, typename Supplier, typename Accumulator, typename Finisher, typename Compare = std::less<K>,
           class Allocator = std::allocator<std::pair<const K, std::vector<T>>>>
  static auto groupingByOrdered(Classifier &&mapper, Collector<Supplier, Accumulator, Finisher> &&collector, Compare cmp = Compare(), Allocator allocator = Allocator()) {
    using State = StateOf<Supplier>;
    using GroupAllocator = Rebind<Allocator, std::pair<const K, State>>;
    using Groups = std::map<K, State, Compare, GroupAllocator>;
    return nesting<Accumulator>([cmp, allocator] { return Groups(cmp, GroupAllocator(allocator)); },
                                [mapper, supply = collector.supplier(), accumulate = collector.accumulator()](Groups &groups, const T &element) {
                                  accumulate(stateFor(groups, mapper(element), supply), element);
                                },
                                [cmp, finish = collector.finisher()](Groups &groups) {
                                  using X = std::decay_t<decltype(finish(std::declval<State &>()))>;
                                  std::map<K, X, Compare> result(cmp);
                                  for (auto &group : groups) {
                                    result.emplace_hint(result.end(), group.first, finish(group.second));
                                  }
                                  return result;
                                },
                                [accumulate = collector.accumulator()](Groups &groups, auto &&later) {
                                  groups.merge(later);// leaves the groups that exist in both
                                  for (auto &group : later) {
                                    combineWith(accumulate, groups.find(group.first)->second, std::move(group.second));
                                  }
                                });
  }

  /**
   * \fn auto groupingByOrdered(Classifier &&mapper, Collector<Supplier, Accumulator, Finisher> &&collector, Compare cmp = Compare(), Allocator allocator = Allocator())
   * \brief Returns a Collector implementing a cascaded "group by" operation on input elements of type T, grouping elements according to a classification function, and then performing a reduction operation on the values associated with a given key using the specified downstream Collector.
   *
   * There are no guarantees on the type, mutability, serializability, or thread-safety of the Map returned.
   * // Compute sum of salaries by department <br/>
   *    std::unordered_map<Department, double> totalByDept = employees.stream()
   *                                           .collect(Collectors.groupingByOrdered<Employee>([](auto emp){return emp.dept;},
   *                                                                          Collectors::summingDouble([](auto emp){return emp.salary;})));
   * @tparam T type of input element
   * @tparam Classifier type of classifier function mapping input elements to keys
   * @tparam K type of keys
   * @tparam Supplier type of Supplier of downstream collector
   * @tparam Accumulator type of Accumulator of downstream collector
   * @tparam Finisher type of Finisher of downstream collector
   * @tparam Hash Hash function of key of resulting map
   * @tparam KeyEqual Key Equals function of key of resulting map
   * @tparam Allocator Allocator for the resulting map
   * @param mapper
   * @param collector
   * @param hash
   * @param keyEqual
   * @param allocator
   * @return
   */
  template<typename T, typename Classifier, typename K = std::decay_t<std::invoke_result_t<Classifier, T>>, typename Supplier, typename Accumulator, typename Finisher, class Hash = std::hash<K>,
           class KeyEqual = std::equal_to<K>,
           class Allocator = std::allocator<std::pair<const K, std::vector<T>>>>
  static auto groupingBy(Classifier &&mapper, Collector<Supplier, Accumulator, Finisher> &&collector, const Hash &hash = Hash(), const KeyEqual &keyEqual = KeyEqual(), const Allocator &allocator = Allocator()) {
    using State = StateOf<Supplier>;
    using Groups = GroupTable<K, State, Hash, KeyEqual, Allocator>;
    return nesting<Accumulator>([hash, keyEqual, allocator] { return Groups(hash, keyEqual, allocator); },
                                [mapper, supply = collector.supplier(), accumulate = collector.accumulator()](Groups &groups, const T &element) {
                                  accumulate(groups.stateFor(mapper(element), supply), element);
                                },
                                [hash, keyEqual, finish = collector.finisher()](Groups &groups) {
                                  using X = std::decay_t<decltype(finish(std::declval<State &>()))>;
                                  std::unordered_map<K, X, Hash, KeyEqual> result(groups.size(), hash, keyEqual);
                                  for (auto &group : groups) {
                                    result.emplace(std::move(group.first), finish(group.second));
                                  }
                                  return result;
                                },
                                [accumulate = collector.accumulator()](Groups &groups, auto &&later) {
                                  for (auto &group : later) {
                                    bool added = false;
                                    State &state = groups.stateFor(std::move(group.first), [&] {
                                      added = true;
                                      return std::move(group.second);
                                    });
                                    if (!added) {
                                      combineWith(accumulate, state, std::move(group.second));
                                    }
                                  }
                                });
  }

  /**
   * \fn auto joining(std::string delimiter = " ", std::string prefix = "", std::string suffix = "")
   * Returns a Collector that concatenates the input elements, separated by the specified delimiter, with the specified prefix and suffix, in encounter order.
   * @param delimiter the delimiter to be used between each element
   * @param prefix the sequence of characters to be used at the beginning of the joined result
   * @param suffix the sequence of characters to be used at the end of the joined result
   * @return A Collector which concatenates CharSequence elements, separated by the specified delimiter, in encounter order
   */
  static auto joining(std::string delimiter = " ", std::string prefix = "", std::string suffix = "") {
    // second is true once an element has been appended
    using State = std::pair<std::string, bool>;
    const size_t prefixSize = prefix.size();
    return streams::Collector{[prefix = std::move(prefix)] { return State{prefix, false}; },
                              [delimiter](State &state, const auto &element) {
                                if (state.second) {
                                  state.first += delimiter;
                                }
                                state.second = true;
                                if constexpr (std::is_convertible_v<decltype(element), std::string_view>) {
                                  state.first += std::string_view(element);
                                } else {
                                  state.first += std::string(element);
                                }
                              },
                              [suffix = std::move(suffix)](State &state) -> std::string {
                                state.first += suffix;
                                return std::move(state.first);
                              },
                              [delimiter, prefixSize](State &state, State &&later) {
                                if (!state.second) {
                                  state = std::move(later);
                                } else if (later.second) {
                                  state.first += delimiter;
                                  state.first.append(later.first, prefixSize);
                                }
                              }};
  }

  /**
   * \fn auto maxBy(Comparator &&comp)
   * \brief Returns a Collector that produces the maximal element according to a given Comparator, described as an std::optional<T>.
   * @tparam T type of input elements
   * @tparam Comparator Type of Comparator for comparing elements
   * @param comp
   * @return a Collector that produces the maximal value
   */
  template<typename T, typename Comparator>
  static auto maxBy(Comparator &&comp) {
    return selecting<T>([comp](const T &candidate, const T &best) { return comp(best, candidate); });
  }
  /**
   * \fn auto minBy(Comparator &&comp)
   * \brief Returns a Collector that produces the minimal element according to a given Comparator, described as an std::optional<T>.
   * @tparam T type of input elements
   * @tparam Comparator Type of Comparator for comparing elements
   * @param comp
   * @return a Collector that produces the minimal value
   */
  template<typename T, typename Comparator>
  static auto minBy(Comparator &&comp) {
    return selecting<T>([comp](const T &candidate, const T &best) { return comp(candidate, best); });
  }

  /**
   * \fn auto partitioningBy(Predicate &&predicate)
   * \brief Returns a Collector which partitions the input elements according to a Predicate, and organizes them into a std::unordered_map<bool, std::vector<T>>. There are no guarantees on the type, mutability, serializability, or thread-safety of the Map returned.
   * @tparam T type of input element
   * @tparam Predicate type of predicate used for classifying input elements
   * @param predicate
   * @return a Collector implementing the partitioning operation
   */
  template<typename T, typename Predicate>
  static auto partitioningBy(Predicate &&predicate) {
    // index 0 holds the elements failing the predicate, index 1 those matching it
    using Parts = std::array<std::vector<T>, 2>;
    return streams::Collector{[] { return Parts{}; },
                              [predicate](Parts &parts, const auto &element) {
                                parts[predicate(element) ? 1 : 0].emplace_back(element);
                              },
                              [](Parts &parts) {
                                std::unordered_map<bool, std::vector<T>> result;
                                for (size_t i = 0; i < parts.size(); i++) {
                                  if (!parts[i].empty()) {
                                    result.emplace(i == 1, std::move(parts[i]));
                                  }
                                }
                                return result;
                              },
                              [](Parts &parts, Parts &&later) {
                                for (size_t i = 0; i < parts.size(); i++) {
                                  detail::append(parts[i], later[i]);
                                }
                              }};
  }

  /**
   * \fn auto partitioningBy(Predicate &&predicate, Collector<Supplier, Accumulator, Finisher> &&downstream)
   * \brief Returns a Collector which partitions the input elements according to a Predicate, reduces the values in each partition according to another Collector, and organizes them into a UnorderedMap<Boolean, D> whose values are the result of the downstream reduction.
   * There are no guarantees on the type, mutability, serializability, or thread-safety of the Map returned.
   * @tparam T type of input elements
   * @tparam Predicate type of predicate function used for classifying input elements
   * @tparam Supplier type of Supplier function of downstream collector
   * @tparam Accumulator type of Accumulator function of downstream collector
   * @tparam Finisher type of Finisher function of downstream collector
   * @param predicate
   * @param downstream
   * @return a Collector implementing the cascaded partitioning operation
   */
  template<typename T, typename Predicate, typename Supplier, typename Accumulator, typename Finisher>
  static auto partitioningBy(Predicate &&predicate, Collector<Supplier, Accumulator, Finisher> &&downstream) {
    // a side stays empty until an element belongs to it, so the result only has the sides that were seen
    using State = StateOf<Supplier>;
    using Parts = std::array<std::optional<State>, 2>;
    return nesting<Accumulator>([] { return Parts{}; },
                                [predicate, supply = downstream.supplier(), accumulate = downstream.accumulator()](Parts &parts, const auto &element) {
                                  auto &part = parts[predicate(element) ? 1 : 0];
                                  if (!part) {
                                    part.emplace(supply());
                                  }
                                  accumulate(*part, element);
                                },
                                [finish = downstream.finisher()](Parts &parts) {
                                  using X = std::decay_t<decltype(finish(std::declval<State &>()))>;
                                  std::unordered_map<bool, X> result;
                                  for (size_t i = 0; i < parts.size(); i++) {
                                    if (parts[i]) {
                                      result.emplace(i == 1, finish(*parts[i]));
                                    }
                                  }
                                  return result;
                                },
                                [accumulate = downstream.accumulator()](Parts &parts, auto &&later) {
                                  for (size_t i = 0; i < parts.size(); i++) {
                                    if (!later[i]) {
                                      continue;
                                    }
                                    if (parts[i]) {
                                      combineWith(accumulate, *parts[i], std::move(*later[i]));
                                    } else {
                                      parts[i].emplace(std::move(*later[i]));
                                    }
                                  }
                                });
  }
  /**
   * \fn auto mapping(Mapper &&mapper, Collector<Supplier, Accumulator, Finisher> &&downstream)
   * \brief Adapts a downstream collector accepting elements of say type U to one accepting elements of input element by applying a mapping function to each input element before accumulation.
   * std::map<City, std::set<std::string>> lastNamesByCity = people.stream().collect(groupingByOrdered<Person>([](auto person){return person.city;},
   *                                  mapping([](auto person){return person.city;}, toSet<std::string>())));
   *
   * @tparam Mapper type of function to be applied to the input elements
   * @tparam Supplier type of supplier function to be applied to downstream collector
   * @tparam Accumulator type of accumulator function to be applied to downstream collector
   * @tparam Finisher type of finisher function to be applied to downstream collector
   * @param mapper
   * @param downstream
   * @return a collector which applies the mapping function to the input elements and provides the mapped results to the downstream collector
   */
  template<typename Mapper, typename Supplier, typename Accumulator, typename Finisher>
  static auto mapping(Mapper &&mapper, Collector<Supplier, Accumulator, Finisher> &&downstream) {
    return nesting<Accumulator>(downstream.supplier(), [mapper, accumulate = downstream.accumulator()](StateOf<Supplier> &intermediate, const auto &element) { accumulate(intermediate, mapper(element)); }, downstream.finisher(), [accumulate = downstream.accumulator()](StateOf<Supplier> &intermediate, StateOf<Supplier> &&later) { combineWith(accumulate, intermediate, std::move(later)); });
  }

  /**
   * \fn auto toVector()
   * Returns a Collector that accumulates the input elements into a new List. There are no guarantees on the type, mutability, serializability, or thread-safety of the List returned;
   * @tparam T type of input elements
   * @return a Collector which collects all the input elements into a List, in encounter order
   */
  template<typename T>
  static auto toVector() {
    return streams::Collector{[] { return std::vector<T>(); },
                              [](std::vector<T> &intermediate, const auto &element) {
                                intermediate.emplace_back(element);
                              },
                              [](std::vector<T> &intermediate) {
                                return std::move(intermediate);
                              },
                              [](std::vector<T> &intermediate, std::vector<T> &&later) { detail::append(intermediate, later); }};
  }

  /**
   * \fn auto toSet(Compare cmp = Compare(), Allocator allocator = Allocator())
   * \brief Returns a Collector that accumulates the input elements into a new Set. There are no guarantees on the type, mutability, serializability, or thread-safety of the Set returned;
   * @tparam T type of input element
   * @tparam Compare type of comparator for input element
   * @tparam Allocator type of allocator for input element
   * @param cmp
   * @param allocator
   * @return a Collector which collects all the input elements into a Set
   */
  template<typename T, typename Compare = std::less<T>,
           typename Allocator = std::allocator<T>>
  static auto toSet(Compare cmp = Compare(), Allocator allocator = Allocator()) {
    if constexpr (detail::IsSortable<T, Compare>::value) {
      return streams::Collector{[] { return detail::SortedValues<T>(); },
                                [](detail::SortedValues<T> &intermediate, const auto &element) { intermediate.add(element); },
                                [cmp, allocator](detail::SortedValues<T> &intermediate) {
                                  auto &values = intermediate.values();
                                  return std::set<T, Compare, Allocator>(std::make_move_iterator(values.begin()), std::make_move_iterator(values.end()), cmp, allocator);
                                },
                                [](detail::SortedValues<T> &intermediate, detail::SortedValues<T> &&later) { intermediate.merge(std::move(later)); }};
    } else {
      return streams::Collector{[cmp, allocator] { return std::set<T, Compare, Allocator>(cmp, allocator); },
                                [](std::set<T, Compare, Allocator> &intermediate, const auto &element) {
                                  intermediate.emplace(element);
                                },
                                [](std::set<T, Compare, Allocator> &intermediate) {
                                  return std::move(intermediate);
                                },
                                [](std::set<T, Compare, Allocator> &intermediate, std::set<T, Compare, Allocator> &&later) { intermediate.merge(later); }};
    }
  }

  /**
   * \fn auto toContainer(Container &&container)
   * \brief Returns a Collector that accumulates the input elements into a desired container.
   * @tparam Container type of Container with input elements
   * @param container
   * @return
   */
  template<typename Container>
  static auto toContainer(Container &&container) {
    using Result = std::decay_t<Container>;
    return streams::Collector{[initial = Result(std::forward<Container>(container))] { return initial; },
                              [](Result &intermediate, const auto &element) {
                                intermediate.insert(intermediate.end(), element);
                              },
                              [](Result &intermediate) {
                                return std::move(intermediate);
                              }};
  }

  /**
   * \fn auto toMap(KeyMapper &&keyMapper, ValueMapper &&valueMapper)
   * \brief Returns a Collector that accumulates elements into a Map whose keys and values are the result of applying the provided mapping functions to the input elements. If map has duplicates use toMap(KeyMapper &&keyMapper, ValueMapper &&valueMapper, MergeFunction &&mergeFunction)
   * @tparam T type of input elements
   * @tparam KeyMapper type of the key mapping function
   * @tparam ValueMapper type of the value mapping function
   * @param keyMapper
   * @param valueMapper
   * @return a Collector which collects elements into a Map whose keys and values are the result of applying mapping functions to the input elements
   */
  template<typename T, typename KeyMapper, typename ValueMapper>
  static auto toMap(KeyMapper &&keyMapper, ValueMapper &&valueMapper) {
    return streams::Collector{[] { return std::vector<T>(); },
                              [](std::vector<T> &intermediate, const auto &element) {
                                intermediate.emplace_back(element);
                              },
                              [keyMapper, valueMapper](std::vector<T> &intermediate) {
                                using K = std::decay_t<std::invoke_result_t<KeyMapper, T>>;
                                using V = std::decay_t<std::invoke_result_t<ValueMapper, T>>;

                                std::map<K, V, std::less<K>, std::allocator<std::pair<const K, V>>> result;
                                for (const T &item : intermediate) {
                                  result[keyMapper(item)] = valueMapper(item);
                                }
                                return result;
                              },
                              [](std::vector<T> &intermediate, std::vector<T> &&later) { detail::append(intermediate, later); }};
  }

  /**
   * \fn auto toMap(KeyMapper &&keyMapper, ValueMapper &&valueMapper, MergeFunction &&mergeFunction)
   * \brief Returns a Collector that accumulates elements into a Map whose keys and values are the result of applying the provided mapping functions to the input elements.
   * @tparam T type of input element
   * @tparam KeyMapper type of the key mapping function
   * @tparam ValueMapper type of the value mapping function
   * @tparam MergeFunction type of merge function, called with the value so far and a later one with the same key, in the order of the elements
   * @param keyMapper
   * @param valueMapper
   * @param mergeFunction
   * @return a Collector which collects elements into a Map whose keys are the result of applying a key mapping function to the input elements, and whose values are the result of applying a value mapping function to all input elements equal to the key and combining them using the merge function
   */
  template<typename T, typename KeyMapper, typename ValueMapper, typename MergeFunction>
  static auto toMap(KeyMapper &&keyMapper, ValueMapper &&valueMapper, MergeFunction &&mergeFunction) {
    return streams::Collector{[] { return std::vector<T>(); },
                              [](std::vector<T> &intermediate, const auto &element) {
                                intermediate.emplace_back(element);
                              },
                              [keyMapper, valueMapper, mergeFunction](std::vector<T> &intermediate) {
                                using K = std::decay_t<std::invoke_result_t<KeyMapper, T>>;
                                using V = std::decay_t<std::invoke_result_t<ValueMapper, T>>;

                                std::map<K, V> result;
                                for (const T &item : intermediate) {
                                  K key = keyMapper(item);
                                  if (const auto position = result.find(key); position != result.end()) {
                                    position->second = mergeFunction(std::as_const(position->second), V(valueMapper(item)));
                                  } else {
                                    result.emplace(std::move(key), valueMapper(item));
                                  }
                                }
                                return result;
                              },
                              [](std::vector<T> &intermediate, std::vector<T> &&later) { detail::append(intermediate, later); }};
  }

  /**
   * \fn auto reducing(BinaryOp &&binaryOp)
   * \brief Returns a Collector which performs a reduction of its input elements under a specified BinaryOperator. The result is described as an Optional<T>.
   * @tparam T type of input element
   * @tparam BinaryOp type a BinaryOperator<T> used to reduce the input elements
   * @param binaryOp
   * @return
   */
  template<typename T, typename BinaryOp>
  static auto reducing(BinaryOp &&binaryOp) {
    return reducing<T>(T{}, std::forward<BinaryOp>(binaryOp));
  }

  template<typename T, typename BinaryOp>
  static auto reducing(T identity, BinaryOp &&binaryOp) {
    // empty until there is an element, as the identity must only be used once
    using State = std::optional<T>;
    const auto add = [binaryOp](State &state, const T &element) {
      if (state) {
        T result = binaryOp(*state, element);
        state.emplace(std::move(result));
      } else {
        state.emplace(element);
      }
    };
    return streams::Collector{[] { return State(); },
                              [add](State &state, const auto &element) { add(state, element); },
                              [identity, binaryOp](State &state) -> T { return state ? T(binaryOp(identity, *state)) : identity; },
                              [add](State &state, State &&later) {
                                if (later) {
                                  add(state, *later);
                                }
                              }};
  }
};
}// namespace aalbatross::utils::streams
#endif
