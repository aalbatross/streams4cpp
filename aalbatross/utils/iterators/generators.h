#ifndef INCLUDED_STREAMS4CPP_GENERATORS_H_
#define INCLUDED_STREAMS4CPP_GENERATORS_H_
#include "iterator.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <optional>
#include <type_traits>
#include <utility>
#include <vector>

namespace aalbatross::utils::iterators {
/**
 * \class RangeIterator
 * \brief Ascending integers that are calculated when needed.
 * @tparam T integer type
 */
template<typename T>
struct RangeIterator final : public Iterator<T> {
  static_assert(std::is_integral_v<T> && !std::is_same_v<T, bool>, "a range consists of integers");

  /// All integers from first to the largest one of the type.
  explicit RangeIterator(T first) : RangeIterator(first, std::numeric_limits<T>::max()) {
    if (dCount_ < std::numeric_limits<std::uint64_t>::max()) {
      ++dCount_;
    }
  }

  /// The integers from first to the one before last. Empty if last is not larger than first.
  RangeIterator(T first, T last) : dFirst_(first), dCount_(first < last ? static_cast<std::uint64_t>(last) - static_cast<std::uint64_t>(first) : 0) {}

  bool hasNext() override {
    if (dPosition_ == dCount_) {
      return false;
    }
    dLast_ = at(dPosition_++);
    return true;
  }

  std::optional<T> next() override { return dLast_; }

  void reset() override { dPosition_ = 0; }

  void visitRemaining(Visitor<T> &visitor) override {
    while (dPosition_ != dCount_ && visitor.accept(at(dPosition_++))) {}
  }

  /// Pass the remaining integers to a function until it returns false. Unlike with a visitor, compilers see the whole loop.
  template<typename Function>
  void passRemaining(Function &&function) {
    struct Position {// a local value is faster, but the iterator has to know it afterwards, even if the function throws
      explicit Position(std::uint64_t &position) : dTarget(position), dValue(position) {}
      Position(const Position &) = delete;
      Position &operator=(const Position &) = delete;
      ~Position() { dTarget = dValue; }
      std::uint64_t &dTarget;
      std::uint64_t dValue;
    } position(dPosition_);
    while (position.dValue != dCount_ && function(at(position.dValue++))) {}
  }

  bool nextChunk(std::vector<T> &chunk, std::size_t max) override {
    chunk.resize(static_cast<std::size_t>(std::min<std::uint64_t>(max, dCount_ - dPosition_)));
    for (std::size_t i = 0; i < chunk.size(); i++) {
      chunk[i] = at(dPosition_ + i);
    }
    dPosition_ += chunk.size();
    return !chunk.empty();
  }

  std::unique_ptr<Iterator<T>> restarted() const override {
    auto result = std::make_unique<RangeIterator>(*this);
    result->reset();
    return result;
  }

 private:
  // unsigned, as the distance between two signed integers may not fit into their type
  T at(std::uint64_t position) const { return static_cast<T>(static_cast<std::uint64_t>(dFirst_) + position); }

  T dFirst_;
  std::uint64_t dCount_;
  std::uint64_t dPosition_ = 0;
  T dLast_ = dFirst_;
};

/**
 * \class GeneratorIterator
 * \brief The results of calling a function again and again.
 *
 * The function returns either a T, which makes the source endless, or a std::optional<T>, which ends it when empty.
 * Every reset starts over with a copy of the original function, and so with the initial values of what it captured by value.
 * @tparam T element type
 * @tparam Function type of the function
 */
template<typename T, typename Function>
struct GeneratorIterator final : public Iterator<T> {
  static_assert(std::is_copy_constructible_v<Function>, "the function is copied to start over");
  static_assert(std::is_convertible_v<std::invoke_result_t<Function &>, T> || std::is_convertible_v<std::invoke_result_t<Function &>, std::optional<T>>, "the function has to return a T or a std::optional<T>");

  explicit GeneratorIterator(Function function) : dOriginal_(std::move(function)), dFunction_(dOriginal_) {}

  bool hasNext() override {
    if (dEnded_) {
      return false;
    }
    if constexpr (std::is_convertible_v<std::invoke_result_t<Function &>, T>) {
      dLast_.emplace((*dFunction_)());
    } else if (std::optional<T> result = (*dFunction_)()) {
      dLast_.emplace(std::move(*result));
    } else {
      dEnded_ = true;
    }
    return !dEnded_;
  }

  std::optional<T> next() override { return dLast_; }

  void reset() override {
    dFunction_.emplace(dOriginal_);
    dEnded_ = false;
  }

  void visitRemaining(Visitor<T> &visitor) override {
    while (hasNext() && visitor.accept(std::move(*dLast_))) {}
  }

  bool nextChunk(std::vector<T> &chunk, std::size_t max) override {
    chunk.clear();
    if constexpr (std::is_convertible_v<std::invoke_result_t<Function &>, T>) {
      chunk.reserve(max);
      while (chunk.size() < max) {
        chunk.emplace_back((*dFunction_)());
      }
    } else {
      while (chunk.size() < max && hasNext()) {
        chunk.emplace_back(std::move(*dLast_));
      }
    }
    return !chunk.empty();
  }

  std::unique_ptr<Iterator<T>> restarted() const override { return std::make_unique<GeneratorIterator>(dOriginal_); }

 private:
  Function dOriginal_;
  std::optional<Function> dFunction_;// functions cannot be assigned, but replaced
  std::optional<T> dLast_;
  bool dEnded_ = false;
};
}// namespace aalbatross::utils::iterators

#endif//INCLUDED_STREAMS4CPP_GENERATORS_H_
