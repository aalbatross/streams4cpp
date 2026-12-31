#ifndef INCLUDED_STREAMS4CPP_ITERATOR_H
#define INCLUDED_STREAMS4CPP_ITERATOR_H

#include <cstddef>
#include <functional>
#include <memory>
#include <optional>
#include <utility>
#include <vector>
namespace aalbatross::utils::iterators {
/**
 * \class Visitor
 * \brief Receives elements one at a time.
 * @tparam T
 */
template<typename T>
struct Visitor {
  virtual ~Visitor() = default;

  /**
   * \fn bool accept(const T &element)
   * \brief receive an element that stays owned by the caller.
   * @return false to receive no more elements
   */
  virtual bool accept(const T &element) = 0;

  /**
   * \fn bool accept(T &&element)
   * \brief receive an element that may be moved from.
   * @return false to receive no more elements
   */
  virtual bool accept(T &&element) = 0;
};

/**
 * \class Iterator
 * \brief Interface to traverse a bound or unbound source of data.
 * @tparam T
 */

template<typename T>
struct Iterator {
  virtual ~Iterator() = default;

  /**
   * \fn bool hasNext()
   * \brief check if source or container has more element.
   * @return true if element exist else false
   */
  virtual bool hasNext() = 0;
  /**
   * \fn T next()
   * \brief next element
   * @return element
   */
  virtual std::optional<T> next() = 0;

  /**
   * \fn void reset()
   * \brief reset the source to start from beginning again.
   */
  virtual void reset() = 0;

  /**
   * \fn void visitRemaining(Visitor<T> &visitor)
   * \brief pass the remaining elements to the visitor until it returns false. Elements after that are not consumed.
   */
  virtual void visitRemaining(Visitor<T> &visitor) {
    while (hasNext() && visitor.accept(next().value())) {}
  }

  /**
   * \fn std::vector<T> remaining()
   * \brief consume the remaining elements and return copies of them. The iterator can still be reset.
   * @return remaining elements in iteration order
   */
  virtual std::vector<T> remaining() {
    std::vector<T> result;
    while (hasNext()) {
      result.emplace_back(next().value());
    }
    return result;
  }

  /**
   * \fn bool nextChunk(std::vector<T> &chunk, std::size_t max)
   * \brief consume up to max elements, replacing the content of chunk with them.
   * @return false if there were no more elements
   */
  virtual bool nextChunk(std::vector<T> &chunk, std::size_t max) {
    chunk.clear();
    while (chunk.size() < max && hasNext()) {
      chunk.emplace_back(next().value());
    }
    return !chunk.empty();
  }

  /**
   * \fn std::pair<const T *, std::size_t> remainingSpan()
   * \brief consume the remaining elements and return a view of them, if they are contiguous in memory.
   * The view is valid as long as the underlying container is not modified.
   * @return first element and count, or a null pointer with nothing consumed if there is no such view
   */
  virtual std::pair<const T *, std::size_t> remainingSpan() { return {nullptr, 0}; }

  /**
   * \fn std::vector<T> release()
   * \brief consume the remaining elements, moving them out if the iterator owns them.
   * The iterator must not be used afterwards.
   * @return remaining elements in iteration order
   */
  virtual std::vector<T> release() { return remaining(); }

  /**
   * \fn std::unique_ptr<Iterator<T>> restarted()
   * \brief another iterator over the same source, which starts at the beginning and has its own position.
   * @return new iterator, or a null pointer if the source cannot be read by several iterators
   */
  virtual std::unique_ptr<Iterator<T>> restarted() const { return nullptr; }

  /**
   * \fn void forEachRemaining(std::function<void(T)> consumer)
   * \brief iterate over each remaining element and apply consumer on them.
   * @param consumer consumer function on every element of container until element exists.
   */
  inline void forEachRemaining(const std::function<void(T)> &consumer) {
    while (hasNext()) {
      consumer(next().value());
    }
  }
};
}// namespace aalbatross::utils::iterators

#endif// INCLUDED_STREAMS4CPP_ITERATOR_H
