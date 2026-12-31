#ifndef INCLUDED_STREAMS4CPP_LISTITERATOR_H
#define INCLUDED_STREAMS4CPP_LISTITERATOR_H

#include "iterator.h"

#include <algorithm>
#include <iterator>
#include <memory>
#include <optional>
#include <type_traits>
#include <utility>
#include <vector>

namespace aalbatross::utils::iterators {
/**
 * \class ListIterator
 * \brief Concrete Class implementation of Iterator to iterate over a sequential list of elements.
 *
 * The class uses the reference of the source container, ensure the source container is in the scope of call
 * @tparam Iter iterator of container
 * @tparam T element of container
 */
template<typename Iter,
         typename T = typename std::iterator_traits<Iter>::value_type>
struct ListIterator : public Iterator<T> {
  ListIterator(Iter begin, Iter end)
      : dBegin_(begin), dEnd_(std::move(end)), dCurrent_(std::move(begin)), dLast_(dBegin_ != dEnd_ ? std::optional<T>{*dBegin_} : std::optional<T>{}) {
  }

  ListIterator(ListIterator &) = default;
  ListIterator(ListIterator &&) noexcept = default;

  ListIterator &operator=(const ListIterator &) = default;
  ListIterator &operator=(ListIterator &&) noexcept = default;
  ~ListIterator() = default;

  /**
   * \fn bool hasNext()
   * \brief check if list has more element.
   * @return true if element exist else false
   */
  inline bool hasNext() override {
    bool hasMore = dCurrent_ != dEnd_;
    if (hasMore) {
      dLast_.emplace(*dCurrent_);
      std::advance(dCurrent_, 1);
    }
    return hasMore;
  }
  /**
   * \fn T next()
   * \brief next element in the list
   * @return element
   */
  inline std::optional<T> next() override {
    return dLast_;
  }

  /**
   * \fn void reset()
   * \brief reset the source to start from beginning again.
   */
  inline void reset() override { dCurrent_ = dBegin_; }

  /**
   * \fn void visitRemaining(Visitor<T> &visitor)
   * \brief pass the remaining elements to the visitor in place, until it returns false.
   */
  void visitRemaining(Visitor<T> &visitor) override {
    bool more = true;
    while (more && dCurrent_ != dEnd_) {
      more = visitor.accept(static_cast<const T &>(*dCurrent_));
      ++dCurrent_;
    }
  }

  /**
   * \fn std::vector<T> remaining()
   * \brief copy the remaining elements in bulk.
   * @return remaining elements in iteration order
   */
  std::vector<T> remaining() override {
    std::vector<T> result(dCurrent_, dEnd_);
    dCurrent_ = dEnd_;
    return result;
  }

  /**
   * \fn bool nextChunk(std::vector<T> &chunk, std::size_t max)
   * \brief copy up to max elements into chunk, replacing its content.
   * @return false if there were no more elements
   */
  bool nextChunk(std::vector<T> &chunk, std::size_t max) override {
    using Category = typename std::iterator_traits<Iter>::iterator_category;
    if constexpr (std::is_base_of_v<std::random_access_iterator_tag, Category> && std::is_copy_assignable_v<T>) {
      const auto count = std::min(max, static_cast<std::size_t>(dEnd_ - dCurrent_));
      const auto last = std::next(dCurrent_, count);
      chunk.assign(dCurrent_, last);
      dCurrent_ = last;
    } else {
      chunk.clear();
      for (; chunk.size() < max && dCurrent_ != dEnd_; ++dCurrent_) {
        chunk.emplace_back(*dCurrent_);
      }
    }
    return !chunk.empty();
  }

  /**
   * \fn std::pair<const T *, std::size_t> remainingSpan()
   * \brief view the remaining elements in place when iterating over an array or vector.
   * @return first element and count, or a null pointer if empty or not contiguous
   */
  std::pair<const T *, std::size_t> remainingSpan() override {
    if constexpr (IS_CONTIGUOUS) {
      if (dCurrent_ != dEnd_) {
        const std::pair<const T *, std::size_t> span{std::addressof(*dCurrent_), static_cast<std::size_t>(dEnd_ - dCurrent_)};
        dCurrent_ = dEnd_;
        return span;
      }
    }
    return {nullptr, 0};
  }

  /**
   * \fn std::unique_ptr<Iterator<T>> restarted()
   * \brief another iterator over the same container.
   * @return new iterator, or a null pointer if the elements can only be read once, as with std::istream_iterator
   */
  std::unique_ptr<Iterator<T>> restarted() const override {
    if constexpr (std::is_base_of_v<std::forward_iterator_tag, typename std::iterator_traits<Iter>::iterator_category>) {
      return std::make_unique<ListIterator>(Iter(dBegin_), Iter(dEnd_));
    } else {
      return nullptr;
    }
  }

 private:
  // vector<bool> packs its elements, so there is no bool to point to
  static constexpr bool IS_CONTIGUOUS = std::is_same_v<Iter, T *> || std::is_same_v<Iter, const T *>
      || (!std::is_same_v<T, bool> && (std::is_same_v<Iter, typename std::vector<T>::iterator> || std::is_same_v<Iter, typename std::vector<T>::const_iterator>) );

  Iter dBegin_;
  Iter dEnd_;
  Iter dCurrent_;
  std::optional<T> dLast_;
};

template<typename Iter,
         typename T = typename std::iterator_traits<Iter>::value_type>
ListIterator(Iter, Iter) -> ListIterator<Iter, T>;

}// namespace aalbatross::utils::iterators

#endif// INCLUDED_STREAMS4CPP_LISTITERATOR_H
