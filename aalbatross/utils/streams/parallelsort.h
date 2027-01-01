#ifndef INCLUDED_STREAMS4CPP_PARALLELSORT_H_
#define INCLUDED_STREAMS4CPP_PARALLELSORT_H_
#include "threadpool.h"

#include <algorithm>
#include <cstddef>
#include <memory>
#include <type_traits>
#include <utility>
#include <vector>
namespace aalbatross::utils::streams::detail {
/// Number of elements of the first range among the first count elements of both sorted ranges together.
template<typename T, typename Comparator>
std::size_t countFromFirst(T *first, std::size_t firstSize, T *second, std::size_t secondSize, std::size_t count, Comparator &comparator) {
  std::size_t low = count > secondSize ? count - secondSize : 0;
  std::size_t high = std::min(count, firstSize);
  while (low < high) {
    const std::size_t middle = low + (high - low) / 2;
    if (comparator(second[count - 1 - middle], first[middle])) {
      high = middle;
    } else {
      low = middle + 1;
    }
  }
  return low;
}

/// Two neighbouring sorted ranges, and where to move their elements in sorted order.
template<typename T>
struct Merge {
  T *first;
  T *firstEnd;
  T *second;
  T *secondEnd;
  T *to;

  template<typename Comparator>
  void operator()(Comparator comparator) const {
    T *left = first;
    T *right = second;
    T *result = to;
    // unlike std::merge with move iterators, this never lets the comparator move from an element
    while (left != firstEnd && right != secondEnd) {
      if (comparator(*right, *left)) {
        *result++ = std::move(*right++);
      } else {
        *result++ = std::move(*left++);
      }
    }
    std::move(right, secondEnd, std::move(left, firstEnd, result));
  }
};

/// Sort with several threads: each of them sorts a part, then neighbouring parts are merged until one is left.
template<typename T, typename Comparator>
void sortParts(std::vector<T> &elements, const Comparator &comparator, ThreadPool &pool, std::size_t threads, std::size_t parts) {
  const std::size_t size = elements.size();
  const std::unique_ptr<T[]> buffer(new T[size]);// without values for numbers, so that the threads are the first to write to it
  T *from = elements.data();
  T *to = buffer.get();
  std::size_t rounds = 0;
  while ((std::size_t{1} << rounds) < parts) {
    ++rounds;
  }
  std::vector<std::size_t> starts;
  for (std::size_t i = 0; i <= parts; i++) {
    starts.push_back(size / parts * i + std::min(i, size % parts));
  }
  // every round moves the elements to the other array, and the last one has to end in the vector
  const bool startsInBuffer = rounds % 2 == 1;
  pool.run(parts, threads, [&](std::size_t index, const ThreadPool::Job &) {
    T *first = from + starts[index];
    T *last = from + starts[index + 1];
    if (startsInBuffer) {
      last = std::move(first, last, to + starts[index]);
      first = to + starts[index];
    }
    std::sort(first, last, comparator);
    return true;
  });
  if (startsInBuffer) {
    std::swap(from, to);
  }
  const std::size_t mergeSize = size / threads + 1;
  while (starts.size() > 2) {
    std::vector<Merge<T>> merges;
    std::vector<std::size_t> nextStarts;
    Comparator compare = comparator;
    for (std::size_t i = 0; i + 1 < starts.size(); i += 2) {
      const std::size_t start = starts[i];
      const std::size_t middle = starts[i + 1];
      const std::size_t end = i + 2 < starts.size() ? starts[i + 2] : middle;// the last part may have no neighbour
      nextStarts.push_back(start);
      T *first = from + start;
      T *second = from + middle;
      // split large merges, before any of them moves elements
      const std::size_t pieces = (end - start + mergeSize - 1) / mergeSize;
      std::size_t taken = 0;
      std::size_t takenFirst = 0;
      for (std::size_t piece = 1; piece <= pieces; piece++) {
        const std::size_t count = std::min(end - start, piece * mergeSize);
        const std::size_t fromFirst = countFromFirst(first, middle - start, second, end - middle, count, compare);
        merges.push_back({first + takenFirst, first + fromFirst, second + (taken - takenFirst), second + (count - fromFirst), to + start + taken});
        taken = count;
        takenFirst = fromFirst;
      }
    }
    nextStarts.push_back(size);
    pool.run(merges.size(), threads, [&](std::size_t index, const ThreadPool::Job &) {
      merges[index](comparator);
      return true;
    });
    starts = std::move(nextStarts);
    std::swap(from, to);
  }
}

/// Sort the elements, using several threads if there are enough elements for them.
template<typename T, typename Comparator>
void sortElements(std::vector<T> &elements, const Comparator &comparator, const Workers &workers) {
  if constexpr (std::is_default_constructible_v<T> && std::is_move_assignable_v<T> && !std::is_same_v<T, bool>) {
    constexpr std::size_t MIN_PART_SIZE = 4096;// smaller parts take less time than waking up a thread
    if (const std::size_t parts = std::min(workers.threads, elements.size() / MIN_PART_SIZE); parts > 1) {
      sortParts(elements, comparator, workers.pool != nullptr ? *workers.pool : ThreadPool::shared(), parts, parts);
      return;
    }
  }
  std::sort(elements.begin(), elements.end(), comparator);
}
}// namespace aalbatross::utils::streams::detail
#endif// INCLUDED_STREAMS4CPP_PARALLELSORT_H_
