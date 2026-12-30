#ifndef INCLUDED_STREAMS4CPP_LISTITERATOR_VIEW_H_
#define INCLUDED_STREAMS4CPP_LISTITERATOR_VIEW_H_
#include "iterator.h"

#include <cstddef>
#include <iterator>
#include <memory>
#include <optional>
#include <type_traits>
#include <utility>
#include <vector>
namespace aalbatross::utils::iterators {
/**
 * \class ListIteratorView
 * \brief Concrete Class implementation of Iterator to iterate over a sequential list of elements.
 *
 * The difference between ListIterator and ListIteratorView is, that ListIteratorView class maintains the copy of data locally hence the presence of source container in scope is not essential.
 *
 * @tparam Container Sequential Container type
 * @tparam T type of element
 */
template<typename Container,
         typename T = typename Container::value_type>
struct ListIteratorView : public Iterator<T> {
  explicit ListIteratorView(Container &storage)
      : dData_(storage), dBegin_(dData_.begin()), dEnd_(dData_.end()), dCurrent_(dData_.begin()), dLast_((dBegin_ != dEnd_) ? std::optional<T>{*(dData_.begin())} : std::optional<T>{}) {
  }

  explicit ListIteratorView(Container &&storage)
      : dData_(std::move(storage)), dBegin_(dData_.begin()), dEnd_(dData_.end()), dCurrent_(dData_.begin()), dLast_((dBegin_ != dEnd_) ? std::optional<T>{*(dData_.begin())} : std::optional<T>{}) {
  }

  // the iterators must refer to the elements of this object, so they cannot be copied or moved along
  ListIteratorView(const ListIteratorView &other)
      : dData_(other.dData_), dBegin_(dData_.begin()), dEnd_(dData_.end()), dCurrent_(std::next(dBegin_, other.position())), dLast_(other.dLast_) {}
  ListIteratorView(ListIteratorView &&other) noexcept : ListIteratorView(std::move(other), other.position()) {}

  auto operator=(const ListIteratorView &other) -> ListIteratorView & {
    return *this = ListIteratorView(other);
  }
  auto operator=(ListIteratorView &&other) noexcept -> ListIteratorView & {
    if (this != &other) {
      const auto position = other.position();
      dData_ = std::move(other.dData_);
      dBegin_ = dData_.begin();
      dEnd_ = dData_.end();
      dCurrent_ = std::next(dBegin_, position);
      dLast_ = std::move(other.dLast_);
    }
    return *this;
  }

  ~ListIteratorView() = default;

  /**
   * \fn bool hasNext()
   * \brief check if list has more element.
   * @return true if element exist else false
   */
  inline auto hasNext() -> bool override {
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
  inline void reset() override {
    dBegin_ = dData_.begin();
    dCurrent_ = dData_.begin();
    dEnd_ = dData_.end();
    if (dBegin_ != dEnd_) {
      dLast_.emplace(*(dData_.begin()));
    }
  }

  /**
   * \fn std::vector<T> release()
   * \brief hand over the owned elements, without copying if nothing was consumed from a vector.
   * @return remaining elements in iteration order
   */
  std::vector<T> release() override {
    if constexpr (std::is_same_v<Container, std::vector<T>>) {
      if (dCurrent_ == dBegin_) {
        return std::move(dData_);
      }
    }
    return this->remaining();
  }

  /**
   * \fn std::unique_ptr<Iterator<T>> restarted()
   * \brief another iterator with its own copy of the elements.
   * @return new iterator
   */
  std::unique_ptr<Iterator<T>> restarted() const override {
    auto result = std::make_unique<ListIteratorView>(*this);
    result->reset();
    return result;
  }

 private:
  ListIteratorView(ListIteratorView &&other, std::ptrdiff_t position) noexcept
      : dData_(std::move(other.dData_)), dBegin_(dData_.begin()), dEnd_(dData_.end()), dCurrent_(std::next(dBegin_, position)), dLast_(std::move(other.dLast_)) {}

  /// Number of elements consumed so far.
  std::ptrdiff_t position() const { return std::distance(dBegin_, dCurrent_); }

  Container dData_;
  decltype(dData_.begin()) dBegin_;
  decltype(dData_.end()) dEnd_;
  decltype(dData_.begin()) dCurrent_;
  std::optional<T> dLast_;
};

template<typename Container,
         typename T = typename Container::value_type>
ListIteratorView(Container &) -> ListIteratorView<Container, T>;
}// namespace aalbatross::utils::iterators

#endif//INCLUDED_STREAMS4CPP_LISTITERATOR_VIEW_H_
