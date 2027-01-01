#ifndef INCLUDED_STREAMS4CPP_SORTEDVALUES_H_
#define INCLUDED_STREAMS4CPP_SORTEDVALUES_H_
#include "collector.h"

#include <algorithm>
#include <cstddef>
#include <functional>
#include <iterator>
#include <limits>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
namespace aalbatross::utils::streams::detail {
/// Whether sorting gives the same set as inserting the elements one by one. Sets keep the first of several equal elements, which
/// makes no difference for these types, as equal elements are the same.
template<typename T, typename Compare = std::less<T>>
struct IsSortable : std::bool_constant<std::is_integral_v<T> && !std::is_same_v<T, bool> && std::is_same_v<Compare, std::less<T>>> {};
template<typename Char, typename Allocator>
struct IsSortable<std::basic_string<Char, std::char_traits<Char>, Allocator>> : std::true_type {};

/**
 * Collects the distinct values of elements. Sorting them now and then is much faster than searching a std::set for each of them,
 * and keeps the memory in proportion to the number of distinct values.
 */
template<typename T>
class SortedValues {
 public:
  template<typename Element>
  void add(Element &&element) {
    if (dValues_.size() == dLimit_) {
      compact();
    }
    dValues_.emplace_back(std::forward<Element>(element));
  }

  /// Add the values of another object, which are moved from.
  void merge(SortedValues &&other) {
    compact();
    other.compact();
    if (dValues_.empty()) {
      dValues_.swap(other.dValues_);
    } else if (!other.dValues_.empty()) {
      std::vector<T> merged;
      merged.reserve(dValues_.size() + other.dValues_.size());
      std::set_union(std::make_move_iterator(dValues_.begin()), std::make_move_iterator(dValues_.end()),
                     std::make_move_iterator(other.dValues_.begin()), std::make_move_iterator(other.dValues_.end()), std::back_inserter(merged));
      dValues_ = std::move(merged);
    }
    dSorted_ = dValues_.size();
    dLimit_ = dSorted_ + std::max(4 * dSorted_, MIN_UNSORTED);
  }

  /// The distinct values in ascending order.
  std::vector<T> &values() {
    compact();
    return dValues_;
  }

  /// Number of stored values, some of which may be equal.
  std::size_t size() const { return dValues_.size(); }

 private:
  static constexpr std::size_t MIN_UNSORTED = 64;

  void compact() {
    const auto middle = dValues_.begin() + static_cast<std::ptrdiff_t>(dSorted_);
    if (middle != dValues_.end()) {
      if (!std::is_sorted(middle, dValues_.end())) {
        std::sort(middle, dValues_.end());
      }
      dValues_.erase(std::unique(middle, dValues_.end()), dValues_.end());
      if (dSorted_ > 0 && !(dValues_[dSorted_ - 1] < dValues_[dSorted_])) {
        std::inplace_merge(dValues_.begin(), dValues_.begin() + static_cast<std::ptrdiff_t>(dSorted_), dValues_.end());
        dValues_.erase(std::unique(dValues_.begin(), dValues_.end()), dValues_.end());
      }
      dSorted_ = dValues_.size();
    }
    dLimit_ = dSorted_ + std::max(4 * dSorted_, MIN_UNSORTED);// about as much memory as a std::set of numbers
  }

  std::vector<T> dValues_;
  std::size_t dSorted_ = 0;// so many values at the front are sorted and distinct
  std::size_t dLimit_ = MIN_UNSORTED;
};

template<typename T>
struct MaxCombinedByWorkers<SortedValues<T>> : std::integral_constant<std::size_t, std::numeric_limits<std::size_t>::max()> {};
}// namespace aalbatross::utils::streams::detail
#endif// INCLUDED_STREAMS4CPP_SORTEDVALUES_H_
