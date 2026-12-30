#ifndef INCLUDED_STREAMS4CPP_UB_STREAM_H_
#define INCLUDED_STREAMS4CPP_UB_STREAM_H_
#include "aalbatross/utils/iterators/listiterator.h"
#include "collector.h"
#include "processor.h"

#include <cstddef>
#include <deque>
#include <functional>
#include <list>
#include <memory>
#include <optional>
#include <set>
#include <type_traits>
#include <unordered_set>
#include <utility>
#include <vector>

namespace aalbatross::utils::streams {
/**
 * \class UBStream
 * \brief A sequence of elements supporting sequential and parallel aggregate operations on unbounded stream.
 *
 * To perform a computation, stream operations are composed into a stream pipeline. AType stream pipeline consists of a source (which might be an array, a collection, a generator function, an I/O channel, etc), zero or more intermediate operations (which transform a stream into another stream, such as filter(Predicate)), and a terminal operation (which produces a result or side-effect, such as count() or forEach(Consumer)). Streams are lazy; computation on the source data is only performed when the terminal operation is initiated, and source elements are consumed only as needed.
 * Collections and streams, while bearing some superficial similarities, have different goals. Collections are primarily concerned with the efficient management of, and access to, their elements. By contrast, streams do not provide a means to directly access or manipulate their elements, and are instead concerned with declaratively describing their source and the computational operations which will be performed in aggregate on that source.
 * @tparam T target stream type
 * @tparam S source stream type
 */
template<typename T, typename S = T, typename BASE = T>
struct UBStream {
  template<typename Iter>
  explicit UBStream(Iter &&begin, Iter &&end) : dSourceData_(std::make_shared<iterators::ListIterator<Iter>>(std::forward<Iter>(begin), std::forward<Iter>(end))) {
    static_assert(std::is_same_v<T, BASE>, "a stream without operations yields the elements of its source");
  }

  explicit UBStream(std::shared_ptr<iterators::Iterator<BASE>> &&source) : dSourceData_(std::move(source)) {
    static_assert(std::is_same_v<T, BASE>, "a stream without operations yields the elements of its source");
  }

  UBStream(std::vector<std::shared_ptr<Processor>> processorsList, std::shared_ptr<iterators::Iterator<BASE>> sourceData) : dStage_(stageOf(std::move(processorsList))), dSourceData_(std::move(sourceData)) {}

  /**
   * \fn UBStream<E, S> map(Fun &&mapper)
   * \brief Returns a stream consisting of the results of applying the given function to the elements of this stream.
   * @tparam Fun It is a type of function which can map elements from one type to another.
   * @param mapper is mapping function an object of Fun to transform element of stream from one type to other
   * @return Stream object with composed mapper function.
   */
  template<typename Mapper, typename E = typename std::invoke_result<Mapper, T>::type>
  UBStream<E, T, BASE> map(Mapper &&mapper) {
    auto function = std::make_shared<std::decay_t<Mapper>>(std::forward<Mapper>(mapper));
    return UBStream<E, T, BASE>(typename UBStream<E, T, BASE>::FromStage{}, dSourceData_, [*this, function](Source &source, iterators::Visitor<typename UBStream<E, T, BASE>::Element> &next) {
      visit(source, [&next, &mapper = *function](auto &&element) {
        return next.accept(E(mapper(std::as_const(element))));
      });
    });
  }
  /**
   * \fn auto flatten(Mapper &&mapper)
   * \brief Returns a stream consisting of the results of replacing each element of this stream with the contents of a mapped stream produced by applying the provided mapping function to each element. Each mapped stream is closed after its contents have been placed into this stream. (If a mapped stream is null an empty stream is used, instead.)
   * @tparam Mapper
   * @param mapper
   * @return a new flatten stream
   */
  template<typename Mapper>
  auto flatten(Mapper &&mapper) {
    using E = typename std::invoke_result<Mapper, typename T::value_type>::type;
    auto function = std::make_shared<std::decay_t<Mapper>>(std::forward<Mapper>(mapper));
    return UBStream<E, T, BASE>(typename UBStream<E, T, BASE>::FromStage{}, dSourceData_, [*this, function](Source &source, iterators::Visitor<E> &next) {
      visit(source, [&next, &mapper = *function](auto &&elements) {
        for (const auto &element : elements) {
          if (!next.accept(E(mapper(element)))) {
            return false;
          }
        }
        return true;
      });
    });
  }

  /**
   * \fn UBStream<T, S> filter(std::function<bool(T)> predicate)
   * \brief Selects all elements of this stream which satisfy a predicate.
   * @param predicate stateless predicated which is applied to all elements of stream.
   * @return Stream of filtered elements as per predicate.
   */
  template<typename Predicate>
  UBStream<T, T, BASE> filter(Predicate &&predicate) {
    auto function = std::make_shared<std::decay_t<Predicate>>(std::forward<Predicate>(predicate));
    return UBStream<T, T, BASE>(typename UBStream<T, T, BASE>::FromStage{}, dSourceData_, [*this, function](Source &source, iterators::Visitor<typename UBStream<T, T, BASE>::Element> &next) {
      visit(source, [&next, &predicate = *function](auto &&element) {
        return !predicate(std::as_const(element)) || next.accept(std::forward<decltype(element)>(element));
      });
    });
  }
  /**
   * \fn UBStream<T, T, BASE> limit(size_t limit)
   * \brief Returns a stream consisting of the elements of this stream, truncated to be no longer than maxSize in length.
   * @param limit
   * @return the new stream
   */
  UBStream<T, T, BASE> limit(size_t limit) {
    return UBStream<T, T, BASE>(typename UBStream<T, T, BASE>::FromStage{}, dSourceData_, [*this, limit](Source &source, iterators::Visitor<typename UBStream<T, T, BASE>::Element> &next) {
      if (limit == 0) {
        return;
      }
      visit(source, [&next, missing = limit](auto &&element) mutable {
        // checked right away, so that no element is read beyond the last one needed
        return next.accept(std::forward<decltype(element)>(element)) && --missing > 0;
      });
    });
  }
  /**
   * \fn UBStream<T, T, BASE> skip(size_t skipCount)
   * \brief Returns a stream consisting of the remaining elements of this stream after discarding the first n elements of the stream. If this stream contains fewer than n elements then an empty stream will be returned.
   * @param skipCount
   * @return a new stream
   */
  UBStream<T, T, BASE> skip(size_t skipCount) {
    return UBStream<T, T, BASE>(typename UBStream<T, T, BASE>::FromStage{}, dSourceData_, [*this, skipCount](Source &source, iterators::Visitor<typename UBStream<T, T, BASE>::Element> &next) {
      visit(source, [&next, excess = skipCount](auto &&element) mutable {
        if (excess > 0) {
          --excess;
          return true;
        }
        return next.accept(std::forward<decltype(element)>(element));
      });
    });
  }
  /**
   * \fn UBStream<T, T, BASE> takeWhile(Predicate &&predicate)
   * \brief Returns the elements before the first one that does not satisfy the predicate, and stops reading there.
   * @param predicate stateless predicate to apply to the elements
   * @return new stream
   */
  template<typename Predicate>
  UBStream<T, T, BASE> takeWhile(Predicate &&predicate) {
    auto function = std::make_shared<std::decay_t<Predicate>>(std::forward<Predicate>(predicate));
    return UBStream<T, T, BASE>(typename UBStream<T, T, BASE>::FromStage{}, dSourceData_, [*this, function](Source &source, iterators::Visitor<typename UBStream<T, T, BASE>::Element> &next) {
      visit(source, [&next, &predicate = *function](auto &&element) {
        return predicate(std::as_const(element)) && next.accept(std::forward<decltype(element)>(element));
      });
    });
  }

  /**
   * \fn UBStream<T, T, BASE> skipWhile(Predicate &&predicate)
   * \brief Returns the first element that does not satisfy the predicate and all elements after it.
   * @param predicate stateless predicate to apply to the elements until it is not satisfied for the first time
   * @return new stream
   */
  template<typename Predicate>
  UBStream<T, T, BASE> skipWhile(Predicate &&predicate) {
    auto function = std::make_shared<std::decay_t<Predicate>>(std::forward<Predicate>(predicate));
    return UBStream<T, T, BASE>(typename UBStream<T, T, BASE>::FromStage{}, dSourceData_, [*this, function](Source &source, iterators::Visitor<typename UBStream<T, T, BASE>::Element> &next) {
      visit(source, [&next, &predicate = *function, skipping = true](auto &&element) mutable {
        skipping = skipping && predicate(std::as_const(element));
        return skipping || next.accept(std::forward<decltype(element)>(element));
      });
    });
  }

  /**
   * \fn UBStream<Result, T, BASE> scan(Result initial, Accumulator &&accumulator)
   * \brief Like reduce, but returns the result so far for every element, such as running totals. The initial value itself is not part of the stream.
   * @param initial value to combine with the first element. Its type is the type of the results.
   * @param accumulator function combining the result so far with the next element
   * @return stream with one result per element
   */
  template<typename Result, typename Accumulator>
  UBStream<Result, T, BASE> scan(Result initial, Accumulator &&accumulator) {
    auto function = std::make_shared<std::decay_t<Accumulator>>(std::forward<Accumulator>(accumulator));
    return UBStream<Result, T, BASE>(typename UBStream<Result, T, BASE>::FromStage{}, dSourceData_, [*this, function, initial = std::move(initial)](Source &source, iterators::Visitor<typename UBStream<Result, T, BASE>::Element> &next) {
      Result current = initial;
      visit(source, [&next, &current, &accumulator = *function](auto &&element) {
        current = accumulator(current, std::forward<decltype(element)>(element));
        // lent, not copied: operations that keep the result make their own copy
        return next.accept(std::as_const(current));
      });
    });
  }

  /**
   * \fn UBStream<T, T, BASE> distinctUntilChanged()
   * \brief Returns the elements that are not equal to the one right before them, using operator==. Unlike distinct, this keeps the order and only remembers one element.
   * @return new stream
   */
  UBStream<T, T, BASE> distinctUntilChanged() {
    return UBStream<T, T, BASE>(typename UBStream<T, T, BASE>::FromStage{}, dSourceData_, [*this](Source &source, iterators::Visitor<typename UBStream<T, T, BASE>::Element> &next) {
      std::optional<T> last;
      visit(source, [&next, &last](auto &&element) {
        if (last.has_value() && *last == element) {
          return true;
        }
        last.emplace(std::forward<decltype(element)>(element));
        return next.accept(std::as_const(*last));
      });
    });
  }

  /**
   * \fn UBStream<T, T, BASE> peek(Consumer &&consumer)
   * \brief Calls a function with every element that passes this point, for example to log it, and returns the same elements.
   * @param consumer function that receives the elements
   * @return stream with the same elements
   */
  template<typename Consumer>
  UBStream<T, T, BASE> peek(Consumer &&consumer) {
    auto function = std::make_shared<std::decay_t<Consumer>>(std::forward<Consumer>(consumer));
    return UBStream<T, T, BASE>(typename UBStream<T, T, BASE>::FromStage{}, dSourceData_, [*this, function](Source &source, iterators::Visitor<typename UBStream<T, T, BASE>::Element> &next) {
      visit(source, [&next, &consumer = *function](auto &&element) {
        consumer(std::as_const(element));
        return next.accept(std::forward<decltype(element)>(element));
      });
    });
  }

  /**
   * \fn UBStream<std::deque<T>, T, BASE> sliding(size_t windowSize)
   * \brief Groups elements in fixed size blocks by passing a "sliding window" over them (as opposed to partitioning them, as is done in grouped.) The "sliding window" step is set to one.
   * @param windowSize
   * @return a new stream of containers
   */
  UBStream<collection::SDeque<T>, T, BASE> sliding(size_t windowSize) {
    return UBStream<collection::SDeque<T>, T, BASE>(typename UBStream<collection::SDeque<T>, T, BASE>::FromStage{}, dSourceData_, [*this, windowSize](Source &source, iterators::Visitor<typename UBStream<collection::SDeque<T>, T, BASE>::Element> &next) {
      collection::SDeque<T> window;
      visit(source, [&next, &window, windowSize](auto &&element) {
        window.emplace_back(std::forward<decltype(element)>(element));
        if (window.size() != windowSize) {
          return true;
        }
        // lent, not copied: operations that keep the window make their own copy
        const bool more = next.accept(std::as_const(window));
        window.pop_front();
        return more;
      });
    });
  }
  /**
   * \fn UBStream<std::deque<T>, T, BASE> fixed(size_t windowSize)
   * \brief Groups elements in fixed size blocks by passing a "tumbling window" over them (as opposed to partitioning them, as is done in grouped.) The "tumbling window" step is set to one.
   * @param windowSize
   * @return a new stream of containers
   */
  UBStream<collection::SDeque<T>, T, BASE> fixed(size_t windowSize) {
    return UBStream<collection::SDeque<T>, T, BASE>(typename UBStream<collection::SDeque<T>, T, BASE>::FromStage{}, dSourceData_, [*this, windowSize](Source &source, iterators::Visitor<typename UBStream<collection::SDeque<T>, T, BASE>::Element> &next) {
      collection::SDeque<T> window;
      visit(source, [&next, &window, windowSize](auto &&element) {
        window.emplace_back(std::forward<decltype(element)>(element));
        if (window.size() != windowSize) {
          return true;
        }
        // lent, not copied: operations that keep the window make their own copy
        const bool more = next.accept(std::as_const(window));
        window.clear();
        return more;
      });
    });
  }

  /**
   * \fn bool allMatch(std::function<bool(T)> predicate)
   * \brief Returns whether all elements of this stream match the provided predicate. May not evaluate the predicate on all elements if not necessary for determining the result. If the stream is empty then true is returned and the predicate is not evaluated.
   * @param predicate  stateless predicate to apply to elements of this stream
   * @return     true if either all elements of the stream match the provided predicate or the stream is empty, otherwise false
   */
  template<typename Predicate>
  bool allMatch(Predicate &&predicate) {
    return !anyMatch([&predicate](const T &element) { return !predicate(element); });
  }

  /**
   * \fn bool anyMatch(std::function<bool(T)> predicate)
   * \brief Returns whether any elements of this stream match the provided predicate. May not evaluate the predicate on all elements if not necessary for determining the result. If the stream is empty then false is returned and the predicate is not evaluated.
   * @param predicate stateless predicate to apply to elements of this stream
   * @return     true if any elements of the stream match the provided predicate, otherwise false
   */
  template<typename Predicate>
  bool anyMatch(Predicate &&predicate) {
    bool found = false;
    start([&](auto &&element) {
      found = static_cast<bool>(predicate(std::as_const(element)));
      return !found;
    });
    return found;
  }

  /**
   * \fn bool noneMatch(std::function<bool(T)> predicate)
   * \brief Returns whether no elements of this stream match the provided predicate. May not evaluate the predicate on all elements if not necessary for determining the result. If the stream is empty then true is returned and the predicate is not evaluated.
   * @param predicate stateless predicate to apply to elements of this stream
   * @return     true if either no elements of the stream match the provided predicate or the stream is empty, otherwise false
   */
  template<typename Predicate>
  bool noneMatch(Predicate &&predicate) {
    return !anyMatch(predicate);
  }

  /**
   * \fn std::optional<T> head()
   * \brief Returns an Optional describing the first element of this stream, or an empty Optional if the stream is empty. If the stream has no encounter order, then any element may be returned.
   * @return an Optional describing the first element of this stream, or an empty Optional if the stream is empty
   */
  std::optional<T> head() {
    return find([](const T &) { return true; });
  }

  /**
   * \fn std::optional<T> tail()
   * \brief Returns an Optional describing the last element of this stream, or an empty Optional if the stream is empty. If the stream has no encounter order, then any element may be returned.
   * @return an Optional describing the last element of this stream, or an empty Optional if the stream is empty
   */
  std::optional<T> tail() {
    std::optional<T> result;
    start([&](auto &&element) {
      result.emplace(std::forward<decltype(element)>(element));
      return true;
    });
    return result;
  }

  /**
   * \fn std::optional<T> find(std::function<bool(T)> predicate)
   * \brief Finds the first element of the sequence satisfying a predicate, if any.
   * @param predicate stateless predicate to apply to elements of this stream
   * @return an Optional describing the first element of this stream which matches with this predicate, or an empty Optional if the stream is empty
   */
  template<typename Predicate>
  std::optional<T> find(Predicate &&predicate) {
    std::optional<T> result;
    start([&](auto &&element) {
      if (predicate(std::as_const(element))) {
        result.emplace(std::forward<decltype(element)>(element));
      }
      return !result.has_value();
    });
    return result;
  }

  /**
   * \fn std::optional<T> max()
   * \brief Max of all the elements in this stream.
   * @return Optionally max element if the stream is non empty else empty optional.
   */
  std::optional<T> max() {
    std::optional<T> result;
    start([&](auto &&element) {
      if (!result.has_value() || *result < element) {
        result.emplace(std::forward<decltype(element)>(element));
      }
      return true;
    });
    return result;
  }

  /**
   * \fn std::optional<T> min()
   * \brief Min of all the elements in this stream.
   * @return Optionally min element if the stream is non empty else empty optional.
   */
  std::optional<T> min() {
    std::optional<T> result;
    start([&](auto &&element) {
      if (!result.has_value() || element < *result) {
        result.emplace(std::forward<decltype(element)>(element));
      }
      return true;
    });
    return result;
  }

  /**
   * \fn void forEach(Consumer &&consumer)
   * \brief Performs an action for each element of this stream.This is a terminal operation.
   * @tparam Consumer
   * @param consumer
   */
  template<typename Consumer>
  void forEach(Consumer &&consumer) {
    start([&](auto &&element) {
      consumer(std::as_const(element));
      return true;
    });
  }

  /**
   * \fn size_t count()
   * \brief Returns the count of elements in this stream. This only returns if the stream ends.
   * @return number of elements
   */
  size_t count() {
    size_t result = 0;
    start([&](auto &&) {
      ++result;
      return true;
    });
    return result;
  }

  /**
   * \fn T sum()
   * \brief Sum of all the elements in this stream. This only returns if the stream ends.
   * @return sum, or T{} if the stream is empty
   */
  T sum() {
    return reduce(T{}, [](const auto &x_1, const auto &y_1) { return x_1 + y_1; });
  }

  /**
   * \fn T reduce(T identity, std::function<T(T, T)> binaryAccumulator)
   * \brief Combines the elements of this stream in order, starting with the identity value. This only returns if the stream ends.
   * @param identity first value, and the result if the stream is empty
   * @param binaryAccumulator function combining the result so far with the next element
   * @return the result of the reduction
   */
  template<typename BinaryAccumulator>
  T reduce(T identity, BinaryAccumulator &&binaryAccumulator) {
    T output = std::move(identity);
    start([&](auto &&element) {
      output = binaryAccumulator(output, std::forward<decltype(element)>(element));
      return true;
    });
    return output;
  }

  /**
   * \fn std::vector<T> toVector()
   * \brief Returns a vector of the elements in this stream. This only returns if the stream ends.
   * @return stream as std::vector
   */
  std::vector<T> toVector() { return toSequence<std::vector<T>>(); }

  /**
   * \fn std::list<T> toList()
   * \brief Returns a list of the elements in this stream. This only returns if the stream ends.
   * @return stream as std::list
   */
  std::list<T> toList() { return toSequence<std::list<T>>(); }

  /**
   * \fn std::deque<T> toDeque()
   * \brief Returns a deque of the elements in this stream. This only returns if the stream ends.
   * @return stream as std::deque
   */
  std::deque<T> toDeque() { return toSequence<std::deque<T>>(); }

  /**
   * \fn std::set<T> toSet()
   * \brief Returns an ordered set of the elements in this stream. This only returns if the stream ends.
   * @return stream as std::set
   */
  std::set<T> toSet() { return toUnique<std::set<T>>(); }

  /**
   * \fn std::unordered_set<T> toUnorderedSet()
   * \brief Returns an unordered set of the elements in this stream. This only returns if the stream ends.
   * @return stream as std::unordered_set
   */
  std::unordered_set<T> toUnorderedSet() { return toUnique<std::unordered_set<T>>(); }

  /**
   * \fn auto collect(Collector<Supplier, Accumulator, Finisher> &&collector)
   * \brief Performs a mutable reduction operation on the elements of this stream. A mutable reduction is one in which the reduced value is a mutable result container, such as an ArrayList, and elements are incorporated by updating the state of the result rather than by replacing the result. This produces a result equivalent to:
   * @tparam Supplier
   * @tparam Accumulator
   * @tparam Finisher
   * @param collector
   * @return result from the collector
   */
  template<typename Supplier, typename Accumulator, typename Finisher>
  auto collect(Collector<Supplier, Accumulator, Finisher> &&collector) {
    const auto accumulate = collector.accumulator();
    auto container = collector.supplier()();
    start([&](auto &&element) {
      accumulate(container, element);
      return true;
    });
    return collector.finisher()(container);
  }

 private:
  template<typename, typename, typename>
  friend struct UBStream;

  using Element = T;
  using Source = iterators::Iterator<BASE>;
  /// Pushes the elements of the source, one at a time, through the operations into the visitor.
  using Stage = std::function<void(Source &, iterators::Visitor<T> &)>;
  struct FromStage {};

  template<typename Function>
  struct FunctionVisitor final : public iterators::Visitor<T> {
    explicit FunctionVisitor(Function function) : dFunction_(std::move(function)) {}
    bool accept(const T &element) override { return dFunction_(element); }
    bool accept(T &&element) override { return dFunction_(std::move(element)); }

   private:
    Function dFunction_;
  };

  UBStream(FromStage, std::shared_ptr<Source> source, Stage stage) : dStage_(std::move(stage)), dSourceData_(std::move(source)) {}

  /// Pass the elements of this stream to a function until it returns false.
  template<typename Function>
  void visit(Source &source, Function &&function) const {
    FunctionVisitor<std::decay_t<Function>> visitor(std::forward<Function>(function));
    if constexpr (std::is_same_v<T, BASE>) {
      if (!dStage_) {
        source.visitRemaining(visitor);
        return;
      }
    }
    dStage_(source, visitor);
  }

  template<typename Function>
  void start(Function &&function) {
    dSourceData_->reset();
    visit(*dSourceData_, std::forward<Function>(function));
  }

  template<typename Container>
  Container toSequence() {
    Container result;
    start([&](auto &&element) {
      result.emplace_back(std::forward<decltype(element)>(element));
      return true;
    });
    return result;
  }

  template<typename Container>
  Container toUnique() {
    Container result;
    start([&](auto &&element) {
      result.insert(std::forward<decltype(element)>(element));
      return true;
    });
    return result;
  }

  /// Run a list of processors, which exchange type erased elements and cannot stop the source themselves.
  static Stage stageOf(std::vector<std::shared_ptr<Processor>> processors) {
    return [processors = std::move(processors)](Source &source, iterators::Visitor<T> &next) {
      bool more = true;
      auto forward = [&next, &more](const T &element) { more = more && next.accept(element); };
      auto chain = processors;
      chain.emplace_back(std::make_shared<ConsumerProcessor<decltype(forward), T>>(std::move(forward)));
      for (size_t i = 0; i < chain.size(); i++) {
        if (i + 1 < chain.size()) {
          chain[i]->setListener(chain[i + 1]);
        }
        chain[i]->reset();
      }
      while (more && source.hasNext()) {
        chain.front()->process(source.next().value());
      }
      if (!processors.empty()) {
        processors.back()->setListener(nullptr);
      }
    };
  }

  Stage dStage_;// empty if there is no operation
  std::shared_ptr<iterators::Iterator<BASE>> dSourceData_;
};
}// namespace aalbatross::utils::streams

#endif//INCLUDED_STREAMS4CPP_UB_STREAM_H_
