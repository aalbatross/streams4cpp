#ifndef INCLUDED_STREAMS4CPP_STREAM_H_
#define INCLUDED_STREAMS4CPP_STREAM_H_
#include "aalbatross/utils/iterators/generators.h"
#include "aalbatross/utils/iterators/iterator.h"
#include "aalbatross/utils/iterators/listiterator.h"
#include "aalbatross/utils/iterators/listiterator_view.h"
#include "collector.h"
#include "threadpool.h"

#include <algorithm>
#include <atomic>
#include <deque>
#include <functional>
#include <iterator>
#include <list>
#include <map>
#include <memory>
#include <numeric>
#include <optional>
#include <set>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>
namespace aalbatross::utils::streams {
/**
 * \class Stream
 * \brief A sequence of elements supporting sequential and parallel aggregate operations on bound container.
 *
 * To perform a computation, stream operations are composed into a stream pipeline. AType stream pipeline consists of a source (which might be an array, a collection, a generator function, an I/O channel, etc), zero or more intermediate operations (which transform a stream into another stream, such as filter(Predicate)), and a terminal operation (which produces a result or side-effect, such as count() or forEach(Consumer)). Streams are lazy; computation on the source data is only performed when the terminal operation is initiated, and source elements are consumed only as needed.
 * Collections and streams, while bearing some superficial similarities, have different goals. Collections are primarily concerned with the efficient management of, and access to, their elements. By contrast, streams do not provide a means to directly access or manipulate their elements, and are instead concerned with declaratively describing their source and the computational operations which will be performed in aggregate on that source.
 * @tparam T target stream type
 * @tparam S source stream type
 */
template<typename T, typename S = T>
struct Stream {

  /**
   * \class View
   * \brief Creates a view of underlying Stream.
   */
  struct View final {
   private:
    /// The elements together with the iterator over them, shared by copies of the view and by its streams.
    struct Storage {
      explicit Storage(std::vector<S> &&elements) : dContainer_(std::move(elements)), dIterator_(dContainer_.begin(), dContainer_.end()) {}
      Storage(const Storage &) = delete;
      Storage &operator=(const Storage &) = delete;

      std::vector<S> dContainer_;
      iterators::ListIterator<typename std::vector<S>::iterator> dIterator_;
    };
    std::shared_ptr<Storage> dStorage_;

    std::vector<S> iteratorToContainer(iterators::Iterator<S> &iterator) {
      std::vector<S> result;
      while (iterator.hasNext()) {
        result.emplace_back(iterator.next().value());
      }
      return result;
    }

   public:
    explicit View(iterators::Iterator<S> &iterator) : dStorage_(std::make_shared<Storage>(iteratorToContainer(iterator))) {}

    virtual ~View() = default;

    View(const View &) = default;
    View(View &&) noexcept = default;

    auto operator=(const View &) -> View & = default;
    auto operator=(View &&) noexcept -> View & = default;

    auto stream() -> Stream<S, S> {
      // refers to the iterator, but keeps the whole storage alive
      return Stream<S, S>(std::shared_ptr<iterators::Iterator<S>>(dStorage_, &dStorage_->dIterator_));
    }
  };

  Stream(std::shared_ptr<iterators::Iterator<S>> source,
         std::function<std::unique_ptr<iterators::Iterator<T>>(iterators::Iterator<S> &)> mapper)
      : dStage_([mapper = std::move(mapper)](iterators::Iterator<S> &input, const Sink &sink, const Workers &) {
          auto elements = mapper(input)->release();
          sink(elements);
        }),
        dSource_(std::move(source)),
        dSplittable_(false) {}

  explicit Stream(std::shared_ptr<iterators::Iterator<S>> &&source) : dSource_(std::forward<std::shared_ptr<iterators::Iterator<S>>>(source)) {
    static_assert(std::is_same_v<T, S>, "a stream without a mapper yields the elements of its source");
  }

  template<typename Iter>
  explicit Stream(Iter &&begin, Iter &&end) : dSource_(std::make_shared<iterators::ListIterator<Iter>>(std::forward<Iter>(begin), std::forward<Iter>(end))) {
    static_assert(std::is_same_v<T, S>, "a stream without a mapper yields the elements of its source");
  }

  /**
   * \fn Stream<T> generate(Function function)
   * \brief Creates a stream of the results of calling a function again and again.
   * The function returns either a T, which makes the stream endless, or a std::optional<T>, which ends the stream when empty.
   * Every use of the stream starts with a new copy of the function, and so with the initial values of what it captured by value.
   * Elements are processed in chunks, so the function may be called more often than needed. UBStream calls it only as often as needed.
   * @param function function without arguments, which may be mutable
   * @return new stream
   */
  template<typename Function>
  static Stream<T> generate(Function function) {
    return Stream<T>(std::shared_ptr<iterators::Iterator<T>>(std::make_shared<iterators::GeneratorIterator<T, Function>>(std::move(function))));
  }

  /**
   * \fn Stream<T> range(T first, T last)
   * \brief Creates a stream of the integers from first to the one before last. It is empty if last is not larger than first.
   * @return new stream
   */
  static Stream<T> range(T first, T last) { return Stream<T>(std::shared_ptr<iterators::Iterator<T>>(std::make_shared<iterators::RangeIterator<T>>(first, last))); }

  /**
   * \fn Stream<T> range(T first)
   * \brief Creates a stream of ascending integers. It only ends after the largest one of the type.
   * @return new stream
   */
  static Stream<T> range(T first) { return Stream<T>(std::shared_ptr<iterators::Iterator<T>>(std::make_shared<iterators::RangeIterator<T>>(first))); }

  /**
   * \fn Stream<T, S> parallel(size_t threads)
   * \brief Returns a stream with the same elements that may process them on several threads. This applies to all operations of the stream, including the ones before this call.
   *
   * Results have the same order as without this call. The source must be a vector or an array, others are processed sequentially, as are streams using operations that depend on the order, such as limit, skip, scan or concatWith.
   * With sorted, distinct and reverse only the operations before the first of them run in parallel.
   *
   * Functions passed to map, filter, peek, reduce, find and the match operations are called from several threads at the same time, so they must not modify shared data without synchronization.
   * The same goes for the functions given to Collectors, and to a Collector that can combine its result containers.
   * The functions passed to forEach and sorted are only called by the calling thread.
   * If functions throw, the calling thread receives the exception from the earliest part of the source that failed.
   * Distributing the work takes time: this helps with many elements or slow functions, and makes short computations slower.
   * @param threads maximum number of threads to use including the calling one, 0 to use what the hardware supports, 1 to process sequentially.
   * @return Stream object with the same elements and operations.
   */
  [[nodiscard]] Stream<T, S> parallel(const size_t threads = 0) const {
    auto result = *this;
    result.dWorkers_ = {nullptr, threads == 0 ? ThreadPool::hardwareThreads() : threads};
    return result;
  }

  /**
   * \fn Stream<T, S> parallel(ThreadPool &pool)
   * \brief Like parallel(), but uses the threads of the given pool instead of those shared by all streams.
   *
   * This limits the threads that several streams use together, and keeps their work apart from that of other streams.
   * The calling thread takes part in addition to the threads of the pool. If parallel is called more than once, the last call counts.
   * @param pool threads to use. It must outlive this stream and those created from it.
   * @return Stream object with the same elements and operations.
   */
  [[nodiscard]] Stream<T, S> parallel(ThreadPool &pool) const {
    auto result = *this;
    result.dWorkers_ = {&pool, pool.maxThreads()};
    return result;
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
    dSource_->reset();
    const auto matchesIn = [&](iterators::Iterator<S> &source, const auto &isNeeded) {
      bool found = false;
      run(source, [&](std::vector<T> &chunk) {
        found = std::any_of(chunk.cbegin(), chunk.cend(), std::ref(predicate));
        return !found && isNeeded();
      });
      return found;
    };
    const auto unprepared = [](size_t) {};
    if (const auto stopped = runSlices(*dSource_, dWorkers_, unprepared, [&](size_t, iterators::Iterator<S> &slice, const auto &isNeeded) {
          return !matchesIn(slice, isNeeded);
        })) {
      return *stopped;
    }
    return matchesIn(*dSource_, [] { return true; });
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
    dSource_->reset();
    const auto lastOf = [this](iterators::Iterator<S> &source) {
      std::optional<T> result;
      run(source, [&](std::vector<T> &chunk) {
        if (!chunk.empty()) {
          result.emplace(std::move(chunk.back()));
        }
        return true;
      });
      return result;
    };
    if (auto partials = mapSlices<T>(lastOf)) {
      const auto last = std::find_if(partials->rbegin(), partials->rend(), [](const auto &partial) { return partial.has_value(); });
      return last != partials->rend() ? std::move(*last) : std::nullopt;
    }
    return lastOf(*dSource_);
  }

  /**
   * \fn std::optional<T> find(std::function<bool(T)> predicate)
   * \brief Finds the first element of the sequence satisfying a predicate, if any.
   * @param predicate stateless predicate to apply to elements of this stream
   * @return an Optional describing the first element of this stream which matches with this predicate, or an empty Optional if the stream is empty
   */
  template<typename Predicate>
  std::optional<T> find(Predicate &&predicate) {
    dSource_->reset();
    const auto findIn = [&](iterators::Iterator<S> &source, const auto &isNeeded) {
      std::optional<T> result;
      run(source, [&](std::vector<T> &chunk) {
        const auto position = std::find_if(chunk.cbegin(), chunk.cend(), std::ref(predicate));
        if (position != chunk.cend()) {
          result.emplace(*position);
        }
        return !result.has_value() && isNeeded();
      });
      return result;
    };
    std::vector<std::optional<T>> partials;
    const auto prepare = [&](size_t slices) { partials.resize(slices); };
    if (runSlices(*dSource_, dWorkers_, prepare, [&](size_t index, iterators::Iterator<S> &slice, const auto &isNeeded) {
          if (auto found = findIn(slice, isNeeded)) {
            partials[index].emplace(std::move(*found));
          }
          return !partials[index].has_value();
        })) {
      const auto first = std::find_if(partials.begin(), partials.end(), [](const auto &partial) { return partial.has_value(); });
      return first != partials.end() ? std::move(*first) : std::nullopt;
    }
    return findIn(*dSource_, [] { return true; });
  }

  /**
   * \fn std::unordered_map<K, std::vector<T>> groupedBy(Discriminator &&discriminator)
   * \brief Partitions this traversable collection into a map of traversable collections according to some discriminator function.
   * @tparam Discriminator It is the type of Function which when applied with element of stream returns Discriminator
   * @param discriminator It is definition of function to identify the key discriminator based on elements of stream
   * @return An unordered map with key as discriminator and a vector of the stream elements.
   */
  template<typename Discriminator>
  auto groupedBy(Discriminator &&discriminator) {
    auto vec = toVector();
    using K = typename std::invoke_result<Discriminator, T>::type;
    std::unordered_map<K, std::vector<T>> output;
    for (auto element : vec) {
      K key = discriminator(element);
      output.try_emplace(key, std::vector<T>());
      output[key].emplace_back(element);
    }
    return output;
  }

  /**
   * \fn Stream<E, S> map(Fun &&mapper)
   * \brief Returns a stream consisting of the results of applying the given function to the elements of this stream.
   * @tparam Fun It is a type of function which can map elements from one type to another.
   * @param mapper is mapping function an object of Fun to transform element of stream from one type to other
   * @return Stream object with composed mapper function.
   */
  template<typename Fun>
  auto map(Fun &&mapper) {
    using E = std::decay_t<std::invoke_result_t<Fun, T>>;
    return Stream<E, S>(typename Stream<E, S>::FromStage{}, dSource_, dWorkers_, dSplittable_, [*this, mapper](iterators::Iterator<S> &source, const typename Stream<E, S>::Sink &sink, const Workers &workers) {
      std::vector<E> result;
      run(source, workers, [&](std::vector<T> &chunk) {
        if constexpr (std::is_arithmetic_v<E>) {
          // assigning in place, unlike appending, can be vectorized
          result.resize(chunk.size());
          for (size_t i = 0; i < chunk.size(); i++) {
            result[i] = mapper(T(std::move(chunk[i])));
          }
        } else {
          result.clear();
          result.reserve(chunk.size());
          for (auto &&element : chunk) {
            result.emplace_back(mapper(T(std::move(element))));
          }
        }
        return sink(result);
      });
    });
  }

  /**
   * \fn Stream<T, S> filter(std::function<bool(T)> predicate)
   * \brief Selects all elements of this stream which satisfy a predicate.
   * @param predicate stateless predicated which is applied to all elements of stream.
   * @return Stream of filtered elements as per predicate.
   */
  template<typename Predicate>
  Stream<T, S> filter(Predicate &&predicate) {
    return Stream<T, S>(FromStage{}, dSource_, dWorkers_, dSplittable_, [*this, predicate](iterators::Iterator<S> &source, const Sink &sink, const Workers &workers) {
      run(source, workers, [&](std::vector<T> &chunk) {
        keepMatching(chunk, predicate);
        return chunk.empty() || sink(chunk);
      });
    });
  }

  /**
   * \fn Stream<T, S> limit(const size_t count)
   * \brief Returns a stream consisting of the elements of this stream, truncated to be no longer than count in length.
   * @param count max size of the stream.
   * @return Stream object returning elements of the provided size.
   */
  Stream<T, S> limit(const size_t count) {
    return Stream<T, S>(FromStage{}, dSource_, dWorkers_, false, [*this, count](iterators::Iterator<S> &source, const Sink &sink, const Workers &workers) {
      if (count == 0) {
        return;
      }
      size_t missing = count;
      run(source, workers, [&](std::vector<T> &chunk) {
        while (chunk.size() > missing) {
          chunk.pop_back();
        }
        missing -= chunk.size();
        return sink(chunk) && missing > 0;
      });
    });
  }

  /**
   * \fn Stream<T, S> skip(const size_t count)
   * \brief Returns a stream consisting of the remaining elements of this stream after discarding the first count elements of the stream.
   * @param count the number of leading elements to skip
   * @return new stream with skipped elements from stream.
   */
  Stream<T, S> skip(const size_t count) {
    return Stream<T, S>(FromStage{}, dSource_, dWorkers_, false, [*this, count](iterators::Iterator<S> &source, const Sink &sink, const Workers &workers) {
      size_t excess = count;
      run(source, workers, [&](std::vector<T> &chunk) {
        if (excess == 0) {
          return sink(chunk);
        }
        const size_t skipped = std::min(excess, chunk.size());
        excess -= skipped;
        std::vector<T> rest(std::make_move_iterator(std::next(chunk.begin(), skipped)), std::make_move_iterator(chunk.end()));
        return rest.empty() || sink(rest);
      });
    });
  }

  /**
   * \fn Stream<T, S> takeWhile(Predicate &&predicate)
   * \brief Returns the elements before the first one that does not satisfy the predicate, and stops reading there.
   * @param predicate stateless predicate to apply to the elements
   * @return new stream
   */
  template<typename Predicate>
  Stream<T, S> takeWhile(Predicate &&predicate) {
    return Stream<T, S>(FromStage{}, dSource_, dWorkers_, false, [*this, predicate](iterators::Iterator<S> &source, const Sink &sink, const Workers &workers) {
      run(source, workers, [&](std::vector<T> &chunk) {
        const size_t taken = countLeading(chunk, predicate);
        const bool more = taken == chunk.size();
        while (chunk.size() > taken) {
          chunk.pop_back();
        }
        return (chunk.empty() || sink(chunk)) && more;
      });
    });
  }

  /**
   * \fn Stream<T, S> takeUntil(Predicate &&predicate)
   * \brief Returns the elements up to and including the first one that satisfies the predicate, and stops reading there.
   * @param predicate stateless predicate to apply to the elements
   * @return new stream
   */
  template<typename Predicate>
  Stream<T, S> takeUntil(Predicate &&predicate) {
    return Stream<T, S>(FromStage{}, dSource_, dWorkers_, false, [*this, predicate](iterators::Iterator<S> &source, const Sink &sink, const Workers &workers) {
      run(source, workers, [&](std::vector<T> &chunk) {
        const size_t before = countLeading(chunk, [&predicate](const T &element) { return !static_cast<bool>(predicate(element)); });
        const bool more = before == chunk.size();
        while (chunk.size() > before + 1) {
          chunk.pop_back();
        }
        return (chunk.empty() || sink(chunk)) && more;
      });
    });
  }

  /**
   * \fn Stream<T, S> skipWhile(Predicate &&predicate)
   * \brief Returns the first element that does not satisfy the predicate and all elements after it.
   * @param predicate stateless predicate to apply to the elements until it is not satisfied for the first time
   * @return new stream
   */
  template<typename Predicate>
  Stream<T, S> skipWhile(Predicate &&predicate) {
    return Stream<T, S>(FromStage{}, dSource_, dWorkers_, false, [*this, predicate](iterators::Iterator<S> &source, const Sink &sink, const Workers &workers) {
      bool skipping = true;
      run(source, workers, [&](std::vector<T> &chunk) {
        if (!skipping) {
          return sink(chunk);
        }
        const size_t skipped = countLeading(chunk, predicate);
        skipping = skipped == chunk.size();
        std::vector<T> rest(std::make_move_iterator(std::next(chunk.begin(), skipped)), std::make_move_iterator(chunk.end()));
        return rest.empty() || sink(rest);
      });
    });
  }

  /**
   * \fn Stream<Result, S> scan(Result initial, Accumulator &&accumulator)
   * \brief Like reduce, but returns the result so far for every element, such as running totals. The initial value itself is not part of the stream.
   * @param initial value to combine with the first element. Its type is the type of the results.
   * @param accumulator function combining the result so far with the next element
   * @return stream with one result per element
   */
  template<typename Result, typename Accumulator>
  Stream<Result, S> scan(Result initial, Accumulator &&accumulator) {
    return Stream<Result, S>(typename Stream<Result, S>::FromStage{}, dSource_, dWorkers_, false, [*this, initial = std::move(initial), accumulator](iterators::Iterator<S> &source, const typename Stream<Result, S>::Sink &sink, const Workers &workers) {
      Result current = initial;
      std::vector<Result> results;
      run(source, workers, [&](std::vector<T> &chunk) {
        if constexpr (std::is_arithmetic_v<Result>) {
          // assigning in place is faster than appending
          results.resize(chunk.size());
          for (size_t i = 0; i < chunk.size(); i++) {
            current = accumulator(current, T(std::move(chunk[i])));
            results[i] = current;
          }
        } else {
          results.clear();
          results.reserve(chunk.size());
          for (auto &&element : chunk) {
            current = accumulator(current, T(std::move(element)));
            results.emplace_back(current);
          }
        }
        return sink(results);
      });
    });
  }

  /**
   * \fn Stream<T, S> distinctUntilChanged()
   * \brief Returns the elements that are not equal to the one right before them, using operator==. Unlike distinct, this keeps the order and only remembers one element.
   * @return new stream
   */
  Stream<T, S> distinctUntilChanged() {
    return Stream<T, S>(FromStage{}, dSource_, dWorkers_, false, [*this](iterators::Iterator<S> &source, const Sink &sink, const Workers &workers) {
      std::optional<T> last;// of the previous chunk
      run(source, workers, [&](std::vector<T> &chunk) {
        std::vector<T> changed;
        for (auto &&element : chunk) {
          const bool isRepeated = changed.empty() ? last.has_value() && *last == element : changed.back() == element;
          if (!isRepeated) {
            changed.emplace_back(std::move(element));
          }
        }
        if (changed.empty()) {
          return true;
        }
        last.emplace(changed.back());
        return sink(changed);
      });
    });
  }

  /**
   * \fn Stream<T, S> peek(Consumer &&consumer)
   * \brief Calls a function with every element that passes this point, for example to log it, and returns the same elements.
   * Elements are processed in chunks, so the function may see more elements than later operations such as limit need. Parallel streams call it from several threads at the same time, in any order.
   * @param consumer function that receives the elements
   * @return stream with the same elements
   */
  template<typename Consumer>
  Stream<T, S> peek(Consumer &&consumer) {
    return Stream<T, S>(FromStage{}, dSource_, dWorkers_, dSplittable_, [*this, consumer](iterators::Iterator<S> &source, const Sink &sink, const Workers &workers) {
      run(source, workers, [&](std::vector<T> &chunk) {
        for (const auto &element : std::as_const(chunk)) {
          consumer(element);
        }
        return sink(chunk);
      });
    });
  }

  /**
   * \fn Stream<std::pair<size_t, T>, S> index()
   * \brief Numbers the elements, starting with 0.
   * @return stream of pairs of the number and the element
   */
  Stream<std::pair<size_t, T>, S> index() {
    using Result = Stream<std::pair<size_t, T>, S>;
    return Result(typename Result::FromStage{}, dSource_, dWorkers_, false, [*this](iterators::Iterator<S> &source, const typename Result::Sink &sink, const Workers &workers) {
      size_t position = 0;
      std::vector<std::pair<size_t, T>> results;
      run(source, workers, [&](std::vector<T> &chunk) {
        results.clear();
        results.reserve(chunk.size());
        for (auto &&element : chunk) {
          results.emplace_back(position++, T(std::move(element)));
        }
        return sink(results);
      });
    });
  }

  /**
   * \fn Stream<T, S> defaultIfEmpty(T value)
   * \brief Returns the same elements, or a single value if there are none.
   * @param value the element of the new stream if this one is empty
   * @return new stream
   */
  Stream<T, S> defaultIfEmpty(T value) {
    return Stream<T, S>(FromStage{}, dSource_, dWorkers_, false, [*this, value = std::move(value)](iterators::Iterator<S> &source, const Sink &sink, const Workers &workers) {
      bool isEmpty = true;
      run(source, workers, [&](std::vector<T> &chunk) {
        isEmpty = isEmpty && chunk.empty();
        return chunk.empty() || sink(chunk);
      });
      if (isEmpty) {
        std::vector<T> chunk;
        chunk.emplace_back(value);
        sink(chunk);
      }
    });
  }

  /**
   * \fn Stream<T, S> concatWith(Stream<T, S2> other)
   * \brief Returns the elements of this stream, followed by those of the other one, which is not read before this one has ended.
   * @param other stream with elements of the same type. It may be this stream or use the same source, if that can be read more than once. Its setting for parallel is not used.
   * @return new stream
   */
  template<typename S2>
  Stream<T, S> concatWith(Stream<T, S2> other) {
    return Stream<T, S>(FromStage{}, dSource_, dWorkers_, false, [*this, other = std::move(other)](iterators::Iterator<S> &source, const Sink &sink, const Workers &workers) {
      bool more = true;
      run(source, workers, [&](std::vector<T> &chunk) {
        more = sink(chunk);
        return more;
      });
      if (more) {
        other.dSource_->reset();
        other.run(*other.dSource_, workers, sink);
      }
    });
  }

  /**
   * \fn Stream<T, S> startWith(Stream<T, S2> other)
   * \brief Returns the elements of the other stream, followed by those of this one, which is not read before the other one has ended.
   * @param other stream with elements of the same type. It may be this stream or use the same source, if that can be read more than once. Its setting for parallel is not used.
   * @return new stream
   */
  template<typename S2>
  Stream<T, S> startWith(Stream<T, S2> other) {
    return Stream<T, S>(FromStage{}, dSource_, dWorkers_, false, [*this, other = std::move(other)](iterators::Iterator<S> &source, const Sink &sink, const Workers &workers) {
      bool more = true;
      other.dSource_->reset();
      other.run(*other.dSource_, workers, [&](std::vector<T> &chunk) {
        more = sink(chunk);
        return more;
      });
      if (more) {
        source.reset();// the other stream may have read the same source
        run(source, workers, sink);
      }
    });
  }

  /**
   * \fn Stream<T, S> startWith(Values &&...values)
   * \brief Returns the given values, followed by the elements of this stream.
   * @param values one or more values
   * @return new stream
   */
  template<typename... Values, typename = std::enable_if_t<(sizeof...(Values) > 0) && (std::is_convertible_v<Values, T> && ...)>>
  Stream<T, S> startWith(Values &&...values) {
    std::vector<T> elements;
    (elements.emplace_back(static_cast<T>(std::forward<Values>(values))), ...);
    return Stream<T, S>(FromStage{}, dSource_, dWorkers_, false, [*this, elements = std::move(elements)](iterators::Iterator<S> &source, const Sink &sink, const Workers &workers) {
      std::vector<T> chunk(elements);// the sink may move the elements
      if (sink(chunk)) {
        run(source, workers, sink);
      }
    });
  }

  /**
   * \fn Stream<std::pair<T, U>, S> zipWith(Stream<U, S2> other)
   * \brief Pairs the first elements of both streams, then the second ones, and so on. Ends with the shorter stream.
   * All elements of the other stream are read first and kept in memory, so it must not be endless.
   * @param other stream to take the second element of each pair from. It may be this stream or use the same source, if that can be read more than once. Its setting for parallel is not used.
   * @return stream of pairs
   */
  template<typename U, typename S2>
  Stream<std::pair<T, U>, S> zipWith(Stream<U, S2> other) {
    return zipWith(std::move(other), [](T &&first, U &&second) { return std::pair<T, U>(std::move(first), std::move(second)); });
  }

  /**
   * \fn Stream<E, S> zipWith(Stream<U, S2> other, Combiner &&combiner)
   * \brief Combines the first elements of both streams, then the second ones, and so on. Ends with the shorter stream.
   * All elements of the other stream are read first and kept in memory, so it must not be endless.
   * @param other stream to take the second argument of the function from. It may be this stream or use the same source, if that can be read more than once. Its setting for parallel is not used.
   * @param combiner function combining an element of this stream with one of the other
   * @return stream of the results
   */
  template<typename U, typename S2, typename Combiner, typename E = std::decay_t<std::invoke_result_t<const std::decay_t<Combiner> &, T, U>>>
  Stream<E, S> zipWith(Stream<U, S2> other, Combiner &&combiner) {
    return Stream<E, S>(typename Stream<E, S>::FromStage{}, dSource_, dWorkers_, false, [*this, other = std::move(other), combiner = std::decay_t<Combiner>(std::forward<Combiner>(combiner))](iterators::Iterator<S> &source, const typename Stream<E, S>::Sink &sink, const Workers &workers) {
      other.dSource_->reset();
      std::vector<U> others = other.elementsOf(*other.dSource_, workers);
      if (others.empty()) {
        return;
      }
      source.reset();// the other stream may have read the same source
      size_t position = 0;
      std::vector<E> results;
      run(source, workers, [&](std::vector<T> &chunk) {
        const size_t count = std::min(chunk.size(), others.size() - position);
        if constexpr (std::is_arithmetic_v<E>) {
          // assigning in place is faster than appending
          results.resize(count);
          for (size_t i = 0; i < count; i++) {
            results[i] = combiner(T(std::move(chunk[i])), U(std::move(others[position + i])));
          }
        } else {
          results.clear();
          results.reserve(count);
          for (size_t i = 0; i < count; i++) {
            results.emplace_back(combiner(T(std::move(chunk[i])), U(std::move(others[position + i]))));
          }
        }
        position += count;
        return sink(results) && position < others.size();
      });
    });
  }

  /**
   * \fn Stream<T, S> repeat()
   * \brief Returns the elements of this stream again and again, which requires a source that can be read more than once. Only ends if this stream is empty, or an operation such as limit needs no more elements.
   * @return new stream
   */
  Stream<T, S> repeat() { return repeated(std::nullopt); }

  /**
   * \fn Stream<T, S> repeat(size_t times)
   * \brief Returns the elements of this stream, and then repeats them the given number of times, which requires a source that can be read more than once.
   * @param times number of repetitions after the first time, so 1 returns every element twice
   * @return new stream
   */
  Stream<T, S> repeat(size_t times) { return repeated(times); }

  /**
   * \fn Stream<T, S> sorted(std::function<int(T, T)> comparator)
   * \brief Returns a stream consisting of the elements of this stream, sorted according to comparator.
   * @param comparator  stateless Comparator to be used to compare stream elements
   * @return new stream
   */
  Stream<T, S> sorted(std::function<int(T, T)> comparator) {
    return Stream<T, S>(FromStage{}, dSource_, dWorkers_, false, [*this, comparator = std::move(comparator)](iterators::Iterator<S> &source, const Sink &sink, const Workers &workers) {
      auto elements = elementsOf(source, workers);
      std::sort(elements.begin(), elements.end(), comparator);
      sink(elements);
    });
  }
  /**
   * \fn Stream<T, S> distinct()
   * \brief Returns a stream consisting of the distinct elements (according to element1 == element2) of this stream.
   * @return new stream with unique elements.
   */
  Stream<T, S> distinct() {
    return Stream<T, S>(FromStage{}, dSource_, dWorkers_, false, [*this](iterators::Iterator<S> &source, const Sink &sink, const Workers &workers) {
      auto elements = elementsOf(source, workers);
      std::set<T> unique;
      insertAll(unique, elements);
      elements = std::vector<T>(unique.begin(), unique.end());
      sink(elements);
    });
  }
  /**
   * \fn Stream<T, S> reverse()
   * \brief AType list consisting of all elements of this list in reverse order.
   * @return a new stream representing original stream elements in reverse order.
   */
  Stream<T, S> reverse() {
    return Stream<T, S>(FromStage{}, dSource_, dWorkers_, false, [*this](iterators::Iterator<S> &source, const Sink &sink, const Workers &workers) {
      auto elements = elementsOf(source, workers);
      std::reverse(elements.begin(), elements.end());
      sink(elements);
    });
  }

  /**
   * \fn std::optional<T> max()
   * \brief Max of all the elements in this stream.
   * @return Optionally max element if the stream is non empty else empty optional.
   */
  std::optional<T> max() {
    return best([](const T &candidate, const T &current) { return current < candidate; });
  }

  /**
   * \fn std::optional<T> min()
   * \brief Min of all the elements in this stream.
   * @return Optionally min element if the stream is non empty else empty optional.
   */
  std::optional<T> min() {
    return best([](const T &candidate, const T &current) { return candidate < current; });
  }

  /**
   * \fn T sum()
   * \brief Sum of all the elements in this stream.
   * @return sum
   */
  T sum() {
    auto sumAccumulator = [](auto x_1, auto y_1) { return x_1 + y_1; };
    return reduce(T{}, sumAccumulator);
  }

  template<typename Supplier, typename Accumulator, typename Finisher>
  auto collect(Collector<Supplier, Accumulator, Finisher> &&collector) {
    using State = std::decay_t<std::invoke_result_t<const Supplier &>>;
    dSource_->reset();
    if constexpr (IsCombining<Accumulator>::value) {
      if (auto partials = accumulateSlices<State>(collector)) {
        const auto accumulator = collector.accumulator();
        State &container = *partials->front();
        for (size_t i = 1; i < partials->size(); i++) {
          if (auto &later = (*partials)[i]) {
            accumulator.combine(container, std::move(*later));
            later.reset();
          }
        }
        return collector.finisher()(container);
      }
    }
    if constexpr (std::is_same_v<T, S> && std::is_invocable_v<const Accumulator &, State &, const T &>) {
      if (!dStage_) {
        if (const auto [first, count] = dSource_->remainingSpan(); first != nullptr) {
          return collector.apply(first, first + count);
        }
      }
    }
    const auto accumulate = collector.accumulator();
    auto container = collector.supplier()();
    runInOrder([&](std::vector<T> &chunk) {
      for (auto &&element : chunk) {
        accumulate(container, element);
      }
      return true;
    });
    return collector.finisher()(container);
  }

  /**
   * \fn T reduce(T identity, std::function<T(T, T)> binaryAccumulator)
   * \brief Performs a reduction on the elements of this stream, using the provided identity value and an associative accumulation function, and returns the reduced value.
   * A parallel stream depends on the function being associative. Sums of floating point numbers may therefore differ slightly from a sequential stream.
   * @param identity the identity value for the accumulating function
   * @param binaryAccumulator an associative, non-interfering, stateless function for combining two values
   * @return the result of the reduction
   */
  template<typename BinaryAccumulator>
  T reduce(T identity, BinaryAccumulator &&binaryAccumulator) {
    dSource_->reset();
    T output = std::move(identity);
    const auto reduceSlice = [&](iterators::Iterator<S> &slice) {
      std::optional<T> partial;
      run(slice, [&](std::vector<T> &chunk) {
        auto element = chunk.begin();
        if (element != chunk.end()) {
          // start with an element, as the identity must only be used once
          T current = partial.has_value() ? T(std::move(*partial)) : T(std::move(*element++));
          for (; element != chunk.end(); ++element) {
            current = binaryAccumulator(current, T(std::move(*element)));
          }
          partial.emplace(std::move(current));
        }
        return true;
      });
      return partial;
    };
    if (auto partials = mapSlices<T>(reduceSlice)) {
      for (auto &partial : *partials) {
        if (partial.has_value()) {
          output = binaryAccumulator(output, T(std::move(*partial)));
        }
      }
      return output;
    }
    run(*dSource_, [&](std::vector<T> &chunk) {
      for (auto &&element : chunk) {
        output = binaryAccumulator(output, T(std::move(element)));
      }
      return true;
    });
    return output;
  }
  /**
   * \fn size_t count()
   * \brief Returns the count of elements in this stream. This is a special case of a reduction and is equivalent to:
   * @return size of the stream.
   */
  size_t count() {
    dSource_->reset();
    const auto countIn = [this](iterators::Iterator<S> &source) {
      size_t result = 0;
      run(source, [&](std::vector<T> &chunk) {
        result += chunk.size();
        return true;
      });
      return result;
    };
    if (const auto partials = mapSlices<size_t>([&](iterators::Iterator<S> &slice) { return std::optional<size_t>(countIn(slice)); })) {
      return std::accumulate(partials->begin(), partials->end(), size_t{0}, [](size_t total, const auto &partial) { return total + *partial; });
    }
    return countIn(*dSource_);
  }

  /**
   * \fn void forEach(Consumer &&consumer)
   * Performs an action for each element of this stream.
   * @tparam Consumer type of Consumer function a non-interfering action to perform on the elements
   * @param consumer  a non-interfering Consumer action to perform on the elements
   */
  template<typename Consumer>
  void forEach(Consumer &&consumer) {
    dSource_->reset();
    runInOrder([&](std::vector<T> &chunk) {
      for (auto &&element : chunk) {
        consumer(T(std::move(element)));
      }
      return true;
    });
  }

  /**
   * \fn std::set<T> toSet()
   * \brief Returns set of input elements.
   * @return stream as set
   */
  auto toSet() { return toSetImpl<std::set<T>>(); }

  /**
   * \fn std::unordered_set<T> toUnorderedSet()
   * \brief Returns unordered set of input elements.
   * @return stream as unordered set
   */
  auto toUnorderedSet() { return toSetImpl<std::unordered_set<T>>(); }

  /**
   * std::vector<T> toVector()
   * \brief Returns vector of input elements.
   * @return stream as std::vector
   */
  auto toVector() { return to<std::vector<T>>(); }

  /**
   * std::list<T> toList()
   * \brief Returns list of input elements.
   * @return stream as std::list
   */
  auto toList() { return to<std::list<T>>(); }

  /**
   * std::deque<T> toDeque()
   * \brief Returns deque of input elements.
   * @return stream as std::deque
   */
  auto toDeque() { return to<std::deque<T>>(); }

  /**
   * \fn StreamView<T, S> view()
   * \brief Creates Stream View which copies internal iterator
   * @return Stream<S>::View of the Stream
   */
  View view() {
    return View(*dSource_);
  }

 private:
  template<typename, typename>
  friend struct Stream;

  using Workers = detail::Workers;

  /// Receives the elements in chunks, which it may modify or move from. Returns false to stop.
  using Sink = std::function<bool(std::vector<T> &)>;
  /// Pushes the elements of the source through the intermediate operations into the sink, which is only called by
  /// the calling thread. Operations that need all elements at once may use the given workers to get them.
  using Stage = std::function<void(iterators::Iterator<S> &, const Sink &, const Workers &)>;
  struct FromStage {};

  /// Large enough to make the calls between stages negligible, small enough to stay in the CPU cache.
  static constexpr size_t CHUNK_SIZE = std::clamp<size_t>(16384 / sizeof(S), 16, 2048);

  Stream(FromStage, std::shared_ptr<iterators::Iterator<S>> source, const Workers &workers, bool splittable, Stage stage)
      : dStage_(std::move(stage)), dSource_(std::move(source)), dWorkers_(workers), dSplittable_(splittable) {}

  /// More slices than threads, as some threads and some elements are slower than others.
  static constexpr size_t SLICES_PER_THREAD = 4;

  Stage dStage_;// empty if there is no intermediate operation
  std::shared_ptr<iterators::Iterator<S>> dSource_;
  Workers dWorkers_;
  bool dSplittable_ = true;// whether every operation treats each element independently of the others

  /// Move elements into the set. Expecting each one right after the previous makes ascending runs cheap,
  /// but slows down unordered input, so stop doing that once wrong guesses outnumber the right ones.
  static void insertAll(std::set<T> &result, std::vector<T> &elements) {
    constexpr int MAX_CREDIT = 64;
    int credit = MAX_CREDIT;
    auto hint = result.end();
    for (auto &&element : elements) {
      if (credit == 0) {
        result.insert(T(std::move(element)));
        continue;
      }
      const auto position = result.insert(hint, T(std::move(element)));
      const auto next = std::next(position);
      const bool guessedRight = position == hint || next == hint;
      credit = guessedRight ? std::min(credit + 1, MAX_CREDIT) : credit - 1;
      hint = next;
    }
  }

  /// Number of elements before the first one that does not satisfy the predicate.
  template<typename Predicate>
  static size_t countLeading(const std::vector<T> &chunk, const Predicate &predicate) {
    return static_cast<size_t>(std::distance(chunk.begin(), std::find_if_not(chunk.begin(), chunk.end(), [&](const T &element) { return static_cast<bool>(predicate(element)); })));
  }

  Stream<T, S> repeated(std::optional<size_t> times) const {
    return Stream<T, S>(FromStage{}, dSource_, dWorkers_, false, [*this, times](iterators::Iterator<S> &source, const Sink &sink, const Workers &workers) {
      bool more = true;
      for (size_t i = 0; more && (!times.has_value() || i <= *times); i++) {
        if (i > 0) {
          source.reset();
        }
        bool isEmpty = true;
        run(source, workers, [&](std::vector<T> &chunk) {
          isEmpty = isEmpty && chunk.empty();
          more = sink(chunk);
          return more;
        });
        more = more && !isEmpty;
      }
    });
  }

  /// Run the pipeline.
  void run(iterators::Iterator<S> &source, const Sink &sink) const { run(source, dWorkers_, sink); }

  void run(iterators::Iterator<S> &source, const Workers &workers, const Sink &sink) const {
    if constexpr (std::is_same_v<T, S>) {
      if (!dStage_) {
        std::vector<T> chunk;
        while (source.nextChunk(chunk, CHUNK_SIZE) && sink(chunk)) {}
        return;
      }
    }
    dStage_(source, sink, workers);
  }

  /**
   * Split the source into slices that several threads can process at the same time, each with its own iterator.
   * @param prepare called with the number of slices before processing them
   * @param process called with the index of a slice, its iterator, and a function telling whether its result is still needed. Returns false if later slices are not needed.
   * @return whether a slice made later ones unnecessary, or empty with nothing consumed if the source must be processed sequentially
   */
  template<typename Prepare, typename Process>
  std::optional<bool> runSlices(iterators::Iterator<S> &source, const Workers &workers, const Prepare &prepare, const Process &process) const {
    if (workers.threads <= 1 || !dSplittable_) {
      return std::nullopt;
    }
    const std::pair<const S *, size_t> span = source.remainingSpan();
    if (span.first == nullptr) {
      return std::nullopt;
    }
    const size_t slices = workers.threads < span.second / SLICES_PER_THREAD ? workers.threads * SLICES_PER_THREAD : span.second;
    prepare(slices);
    const auto startOf = [&](size_t index) { return span.first + (span.second / slices * index + std::min(index, span.second % slices)); };
    ThreadPool &pool = workers.pool != nullptr ? *workers.pool : ThreadPool::shared();
    return pool.run(slices, workers.threads, [&](size_t index, const ThreadPool::Job &job) {
      iterators::ListIterator<const S *> slice(startOf(index), startOf(index + 1));
      return process(index, slice, [&job, index] { return job.isNeeded(index); });
    });
  }

  /// Optional result of every slice in order, or empty if the source must be processed sequentially.
  template<typename Partial, typename Process>
  std::optional<std::vector<std::optional<Partial>>> mapSlices(const Process &process) const {
    std::vector<std::optional<Partial>> partials;
    const auto prepare = [&](size_t slices) { partials.resize(slices); };
    if (!runSlices(*dSource_, dWorkers_, prepare, [&](size_t index, iterators::Iterator<S> &slice, const auto &) {
          if (std::optional<Partial> partial = process(slice)) {
            partials[index].emplace(std::move(*partial));// unlike an assignment, works for types with const members
          }
          return true;
        })) {
      return std::nullopt;
    }
    return partials;
  }

  /// Run the pipeline, possibly in parallel, passing its results to the sink in order on the calling thread.
  void runInOrder(const Sink &sink) const {
    std::vector<std::vector<T>> partials;
    if (dStage_ && gatherSlices(*dSource_, dWorkers_, partials)) {
      for (auto &partial : partials) {
        if (!sink(partial)) {
          return;
        }
        partial = std::vector<T>();
      }
      return;
    }
    run(*dSource_, sink);
  }

  /// Elements of every slice in order. Returns false if the source must be processed sequentially.
  bool gatherSlices(iterators::Iterator<S> &source, const Workers &workers, std::vector<std::vector<T>> &partials) const {
    const auto prepare = [&](size_t slices) { partials.resize(slices); };
    return runSlices(source, workers, prepare, [&](size_t index, iterators::Iterator<S> &slice, const auto &isNeeded) {
             std::vector<T> elements;
             run(slice, [&](std::vector<T> &chunk) {
               detail::append(elements, chunk);
               return isNeeded();
             });
             partials[index] = std::move(elements);
             return true;
           })
        .has_value();
  }

  std::vector<T> elementsOf(iterators::Iterator<S> &source, const Workers &workers) const {
    if (!dStage_) {
      if constexpr (std::is_same_v<T, S>) {
        return source.remaining();
      }
    }
    std::vector<T> result;
    if (std::vector<std::vector<T>> partials; gatherSlices(source, workers, partials)) {
      size_t total = 0;
      for (const auto &partial : partials) {
        total += partial.size();
      }
      result.reserve(total);
      for (auto &partial : partials) {
        detail::append(result, partial);
        partial = std::vector<T>();
      }
      return result;
    }
    run(source, workers, [&](std::vector<T> &chunk) {
      detail::append(result, chunk);
      return true;
    });
    return result;
  }

  /**
   * Result containers of all slices in order, or empty if the source must be processed sequentially.
   * Neighbouring containers may have been combined into the first of them, which leaves the other one empty.
   */
  template<typename State, typename Supplier, typename Accumulator, typename Finisher>
  std::optional<std::vector<std::optional<State>>> accumulateSlices(const Collector<Supplier, Accumulator, Finisher> &collector) const {
    if constexpr (detail::MaxCombinedByWorkers<State>::value == 0) {
      return mapSlices<State>([&](iterators::Iterator<S> &slice) { return accumulateSlice<State>(slice, collector); });
    } else {
      std::vector<std::optional<State>> partials;
      std::unique_ptr<std::atomic<bool>[]> isNeighbourReady;
      const auto prepare = [&](size_t slices) {
        partials.resize(slices);
        isNeighbourReady = std::make_unique<std::atomic<bool>[]>(slices);
      };
      const auto accumulator = collector.accumulator();
      if (!runSlices(*dSource_, dWorkers_, prepare, [&](size_t index, iterators::Iterator<S> &slice, const auto &) {
            partials[index].emplace(std::move(*accumulateSlice<State>(slice, collector)));
            // Combine neighbours, then neighbouring pairs, and so on. Of two neighbours, the one that is ready last continues.
            for (size_t distance = 1; distance < partials.size(); distance *= 2) {
              const size_t left = index & ~distance;
              const size_t right = index | distance;
              index = left;
              if (right >= partials.size()) {
                continue;
              }
              if (!isNeighbourReady[right].exchange(true, std::memory_order_acq_rel) || partials[left]->size() + partials[right]->size() > detail::MaxCombinedByWorkers<State>::value) {
                break;
              }
              accumulator.combine(*partials[left], std::move(*partials[right]));
              partials[right].reset();
            }
            return true;
          })) {
        return std::nullopt;
      }
      return partials;
    }
  }

  // Reading in place and in chunks are separate functions, and both fill a local container before returning it.
  // Otherwise compilers cannot tell who else may access the container, and generate slower code.
  template<typename State, typename Supplier, typename Accumulator, typename Finisher>
  std::optional<State> accumulateSlice(iterators::Iterator<S> &slice, const Collector<Supplier, Accumulator, Finisher> &collector) const {
    if constexpr (std::is_same_v<T, S> && std::is_invocable_v<const Accumulator &, State &, const T &>) {
      if (!dStage_) {
        const std::pair<const T *, size_t> span = slice.remainingSpan();
        const auto accumulate = collector.accumulator();
        State container = collector.supplier()();
        for (const T *element = span.first; element != span.first + span.second; ++element) {
          accumulate(container, *element);
        }
        return std::optional<State>(std::move(container));
      }
    }
    return accumulateChunks<State>(slice, collector);
  }

  template<typename State, typename Supplier, typename Accumulator, typename Finisher>
  std::optional<State> accumulateChunks(iterators::Iterator<S> &source, const Collector<Supplier, Accumulator, Finisher> &collector) const {
    const auto accumulate = collector.accumulator();
    State container = collector.supplier()();
    run(source, [&](std::vector<T> &chunk) {
      for (auto &&element : chunk) {
        accumulate(container, element);
      }
      return true;
    });
    return std::optional<State>(std::move(container));
  }

  /// First element that no other element is better than.
  template<typename Better>
  std::optional<T> best(const Better &isBetter) {
    dSource_->reset();
    const auto bestIn = [&](iterators::Iterator<S> &source) { return bestOf(source, isBetter); };
    if (auto partials = mapSlices<T>(bestIn)) {
      std::optional<T> result;
      for (auto &partial : *partials) {
        if (partial.has_value() && (!result.has_value() || isBetter(*partial, *result))) {
          result.emplace(std::move(*partial));
        }
      }
      return result;
    }
    return bestIn(*dSource_);
  }

  template<typename Better>
  std::optional<T> bestOf(iterators::Iterator<S> &source, const Better &isBetter) const {
    std::optional<T> result;
    run(source, [&](std::vector<T> &chunk) {
      if constexpr (std::is_arithmetic_v<T>) {
        if (!chunk.empty()) {
          // a local value, unlike the optional, lets the compiler vectorize the loop
          T current = result.has_value() ? *result : T(chunk.front());
          for (const T element : chunk) {
            current = isBetter(element, current) ? element : current;
          }
          result = current;
        }
      } else {
        for (auto &element : chunk) {
          if (!result.has_value() || isBetter(element, *result)) {
            result.emplace(std::move(element));
          }
        }
      }
      return true;
    });
    return result;
  }

  template<typename Predicate>
  static void keepMatching(std::vector<T> &chunk, const Predicate &predicate) {
    if constexpr (std::is_trivially_copyable_v<T> && std::is_copy_assignable_v<T> && sizeof(T) <= 2 * sizeof(void *)) {
      // always write, but only advance on a match: avoids branches the CPU cannot predict
      size_t kept = 0;
      for (size_t i = 0; i < chunk.size(); i++) {
        const T element = chunk[i];
        chunk[kept] = element;
        kept += predicate(element) ? 1 : 0;
      }
      chunk.erase(std::next(chunk.begin(), kept), chunk.end());
    } else {
      std::vector<T> result;
      for (auto &element : chunk) {
        if (predicate(std::as_const(element))) {
          result.emplace_back(std::move(element));
        }
      }
      chunk.swap(result);
    }
  }

  template<typename Container>
  inline auto to() {
    dSource_->reset();
    auto elements = elementsOf(*dSource_, dWorkers_);
    if constexpr (std::is_same_v<Container, std::vector<T>>) {
      return elements;
    } else {
      return Container(std::make_move_iterator(elements.begin()), std::make_move_iterator(elements.end()));
    }
  }

  template<typename Container>
  inline auto toSetImpl() {
    dSource_->reset();
    auto elements = elementsOf(*dSource_, dWorkers_);
    Container result;
    if constexpr (std::is_same_v<Container, std::set<T>>) {
      insertAll(result, elements);
    } else {
      for (auto &&element : elements) {
        result.emplace(std::move(element));
      }
    }
    return result;
  }
};
}// namespace aalbatross::utils::streams

#endif// INCLUDED_STREAMS4CPP_STREAM_H_