#ifndef INCLUDED_STREAMS4CPP_STREAM_H_
#define INCLUDED_STREAMS4CPP_STREAM_H_
#include "aalbatross/utils/iterators/generators.h"
#include "aalbatross/utils/iterators/iterator.h"
#include "aalbatross/utils/iterators/listiterator.h"
#include "aalbatross/utils/iterators/listiterator_view.h"
#include "collector.h"
#include "grouptable.h"
#include "parallelsort.h"
#include "sortedvalues.h"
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
namespace detail {
template<typename T, typename S>
struct AnyChunkStage;
}// namespace detail

template<typename T, typename S = T, typename Stage = detail::AnyChunkStage<T, S>>
struct Stream;

namespace detail {
/// Consecutive elements that operations pass on without copying them. Operations may modify the elements or move from
/// them, unless T is const, which means that they belong to the source.
template<typename T>
struct Chunk {
  Chunk(T *first, size_t count) : dFirst_(first), dCount_(count) {}

  T *begin() const { return dFirst_; }
  T *end() const { return dFirst_ + dCount_; }
  const T *cbegin() const { return begin(); }
  const T *cend() const { return end(); }
  T &operator[](size_t index) const { return dFirst_[index]; }
  T &front() const { return *dFirst_; }
  T &back() const { return dFirst_[dCount_ - 1]; }
  [[nodiscard]] size_t size() const { return dCount_; }
  [[nodiscard]] bool empty() const { return dCount_ == 0; }

  void keepFirst(size_t count) { dCount_ = count; }
  void dropFirst(size_t count) {
    dFirst_ += count;
    dCount_ -= count;
  }

 private:
  T *dFirst_;
  size_t dCount_;
};

template<typename T>
void keepFirst(Chunk<T> &chunk, size_t count) { chunk.keepFirst(count); }
template<typename T>
void keepFirst(std::vector<T> &chunk, size_t count) {
  while (chunk.size() > count) {
    chunk.pop_back();
  }
}

/// Pass a chunk without its first elements to the sink.
template<typename T, typename Sink>
bool passAfter(Chunk<T> &chunk, size_t count, const Sink &sink) {
  chunk.dropFirst(count);
  return chunk.empty() || sink(chunk);
}
template<typename T, typename Sink>
bool passAfter(std::vector<T> &chunk, size_t count, const Sink &sink) {
  std::vector<T> rest(std::make_move_iterator(std::next(chunk.begin(), count)), std::make_move_iterator(chunk.end()));
  return rest.empty() || sink(rest);
}

/// Pass the first elements of a buffer to the sink. The buffer keeps its size, which saves filling it again.
template<typename T, typename Sink>
bool passFirst(std::vector<T> &buffer, size_t count, const Sink &sink) {
  if constexpr (std::is_same_v<T, bool>) {
    buffer.resize(count);// its elements have no addresses
    return sink(buffer);
  } else {
    Chunk<T> chunk(buffer.data(), count);
    return sink(chunk);
  }
}

/// Move the elements to the end of result, or copy them if they belong to the source.
template<typename T, typename Element>
void append(std::vector<T> &result, const Chunk<Element> &chunk) {
  if constexpr (std::is_copy_assignable_v<T>) {
    result.insert(result.end(), std::make_move_iterator(chunk.begin()), std::make_move_iterator(chunk.end()));
  } else {
    for (auto &element : chunk) {
      result.emplace_back(std::move(element));
    }
  }
}

/// Pass the elements of the source to the sink, in place if possible.
template<typename S, typename Sink>
void readChunks(iterators::Iterator<S> &source, const Sink &sink) {
  // large enough to make the work per chunk negligible, small enough to stay in the CPU cache
  constexpr size_t CHUNK_SIZE = std::clamp<size_t>(16384 / sizeof(S), 16, 2048);
  if (const std::pair<const S *, size_t> span = source.remainingSpan(); span.first != nullptr) {
    for (size_t i = 0; i < span.second; i += CHUNK_SIZE) {
      Chunk<const S> chunk(span.first + i, std::min(CHUNK_SIZE, span.second - i));
      if (!sink(chunk)) {
        return;
      }
    }
    return;
  }
  std::vector<S> chunk;
  while (source.nextChunk(chunk, CHUNK_SIZE) && sink(chunk)) {}
}

// A stage is the operations of a stream, as a function stage(source, sink, workers). It pushes the elements of the
// source through the operations into the sink, which only the calling thread calls. The sink receives the elements in
// chunks, either a vector or a Chunk, which it may modify or move from, and returns false to stop. Operations that need
// all elements at once may use the given workers to get them.

/// The results of a function for the elements of a chunk. Reading an element calls the function, so read each of them once.
template<typename E, typename T, typename Elements, typename Mapper>
struct MappedChunk {
  struct Iterator {
    decltype(std::declval<Elements &>().begin()) dElement_;
    const Mapper *dMapper_;

    E operator*() const { return (*dMapper_)(T(std::move(*dElement_))); }
    Iterator &operator++() {
      ++dElement_;
      return *this;
    }
    bool operator==(const Iterator &other) const { return dElement_ == other.dElement_; }
    bool operator!=(const Iterator &other) const { return dElement_ != other.dElement_; }
  };

  MappedChunk(Elements &elements, const Mapper &mapper) : dElements_(elements), dMapper_(mapper) {}

  Iterator begin() const { return Iterator{dElements_.begin(), &dMapper_}; }
  Iterator end() const { return Iterator{dElements_.end(), &dMapper_}; }
  [[nodiscard]] size_t size() const { return dElements_.size(); }

 private:
  Elements &dElements_;
  const Mapper &dMapper_;
};

template<typename Elements>
struct IsMappedChunk : std::false_type {};
template<typename E, typename T, typename Elements, typename Mapper>
struct IsMappedChunk<MappedChunk<E, T, Elements, Mapper>> : std::true_type {};

/// Pass the results of a MappedChunk to the function in small chunks. Compilers can vectorize calculating them, even if they
/// cannot vectorize what happens with the results.
template<typename E, typename T, typename Elements, typename Mapper, typename Function>
void forEachBlock(const MappedChunk<E, T, Elements, Mapper> &chunk, const Function &function) {
  constexpr size_t BLOCK_SIZE = 32;
  E block[BLOCK_SIZE];
  auto from = chunk.begin();
  size_t left = chunk.size();
  for (; left >= BLOCK_SIZE; left -= BLOCK_SIZE) {
    for (size_t i = 0; i < BLOCK_SIZE; i++, ++from) {
      block[i] = *from;
    }
    function(Chunk<const E>(block, BLOCK_SIZE));
  }
  for (size_t i = 0; i < left; i++, ++from) {
    block[i] = *from;
  }
  function(Chunk<const E>(block, left));
}

/// A sink of a reduction that reads every element once, in order. A map right before it passes a MappedChunk instead of storing
/// its results first. If there is a function for matches, a filter right before it hands over the chunk with its predicate
/// instead of storing the matches first. Compilers can vectorize both.
template<typename ReduceAll, typename ReduceMatching = std::nullptr_t>
struct ReductionSink {
  explicit ReductionSink(ReduceAll reduceAll, ReduceMatching reduceMatching = {}) : dReduceAll_(std::move(reduceAll)), dReduceMatching_(std::move(reduceMatching)) {}

  template<typename Elements>
  bool operator()(Elements &chunk) const {
    dReduceAll_(chunk);
    return true;
  }
  template<typename Elements, typename Predicate>
  bool matching(const Elements &chunk, const Predicate &predicate) const {
    dReduceMatching_(chunk, predicate);
    return true;
  }

 private:
  ReduceAll dReduceAll_;
  ReduceMatching dReduceMatching_;
};

template<typename Sink>
struct IsReductionSink : std::false_type {};
template<typename ReduceAll, typename ReduceMatching>
struct IsReductionSink<ReductionSink<ReduceAll, ReduceMatching>> : std::true_type {};

/// The sink that a filter or a map gives to the operations before it. Both also read every element once.
template<typename Pass>
struct OperationSink {
  explicit OperationSink(Pass pass) : dPass_(std::move(pass)) {}

  template<typename Elements>
  bool operator()(Elements &chunk) const { return dPass_(chunk); }

 private:
  Pass dPass_;
};
/// Sinks that accept a MappedChunk, which saves a map before them from storing its results.
template<typename Sink>
struct ReadsOnce : IsReductionSink<Sink> {};
template<typename Pass>
struct ReadsOnce<OperationSink<Pass>> : std::true_type {};

/// Whether reading the results of a map one at a time is faster than in blocks. This is so for 64-bit integers, where
/// vectorizing gains little.
template<typename Elements>
struct IsReadDirectly : std::true_type {};
template<typename E, typename T, typename Elements, typename Mapper>
struct IsReadDirectly<MappedChunk<E, T, Elements, Mapper>> : std::bool_constant<std::is_integral_v<T> && std::is_integral_v<E> && sizeof(T) >= 8 && sizeof(E) >= 8> {};

template<typename Sink>
struct ReducesMatches : std::false_type {};
template<typename ReduceAll, typename ReduceMatching>
struct ReducesMatches<ReductionSink<ReduceAll, ReduceMatching>> : std::negation<std::is_same<ReduceMatching, std::nullptr_t>> {};

/// Any operations, or none. This is what streams with a simple type have, at the cost of a few calls per chunk.
template<typename T, typename S>
struct AnyChunkStage {
  using Sink = std::function<bool(std::vector<T> &)>;
  using Function = std::function<void(iterators::Iterator<S> &, const Sink &, const Workers &)>;

  AnyChunkStage() = default;
  explicit AnyChunkStage(Function function) : dFunction_(std::move(function)) {}

  template<typename Stage>
  static AnyChunkStage of(Stage stage) {
    return AnyChunkStage([stage = std::move(stage)](iterators::Iterator<S> &source, const auto &sink, const Workers &workers) {
      const auto pass = [&sink](auto &chunk) {
        if constexpr (std::is_same_v<std::decay_t<decltype(chunk)>, std::vector<T>>) {
          return sink(chunk);
        } else {
          std::vector<T> elements;
          append(elements, chunk);
          return sink(elements);
        }
      };
      stage(source, pass, workers);
    });
  }

  explicit operator bool() const { return static_cast<bool>(dFunction_); }

  template<typename AnySink>
  void operator()(iterators::Iterator<S> &source, const AnySink &sink, const Workers &workers) const {
    if constexpr (std::is_same_v<T, S>) {
      if (!dFunction_) {
        readChunks(source, sink);
        return;
      }
    }
    dFunction_(source, Sink([&sink](std::vector<T> &chunk) { return sink(chunk); }), workers);
  }

 private:
  Function dFunction_;// empty if there is no operation
};
}// namespace detail

/**
 * \class View
 * \brief Creates a view of underlying Stream.
 */
template<typename S>
struct StreamView final {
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
  explicit StreamView(iterators::Iterator<S> &iterator) : dStorage_(std::make_shared<Storage>(iteratorToContainer(iterator))) {}

  virtual ~StreamView() = default;

  StreamView(const StreamView &) = default;
  StreamView(StreamView &&) noexcept = default;

  auto operator=(const StreamView &) -> StreamView & = default;
  auto operator=(StreamView &&) noexcept -> StreamView & = default;

  auto stream() -> Stream<S, S> {
    // refers to the iterator, but keeps the whole storage alive
    return Stream<S, S>(std::shared_ptr<iterators::Iterator<S>>(dStorage_, &dStorage_->dIterator_));
  }
};

/**
 * \class Stream
 * \brief A sequence of elements supporting sequential and parallel aggregate operations on bound container.
 *
 * To perform a computation, stream operations are composed into a stream pipeline. AType stream pipeline consists of a source (which might be an array, a collection, a generator function, an I/O channel, etc), zero or more intermediate operations (which transform a stream into another stream, such as filter(Predicate)), and a terminal operation (which produces a result or side-effect, such as count() or forEach(Consumer)). Streams are lazy; computation on the source data is only performed when the terminal operation is initiated, and source elements are consumed only as needed.
 * Collections and streams, while bearing some superficial similarities, have different goals. Collections are primarily concerned with the efficient management of, and access to, their elements. By contrast, streams do not provide a means to directly access or manipulate their elements, and are instead concerned with declaratively describing their source and the computational operations which will be performed in aggregate on that source.
 * @tparam T target stream type
 * @tparam S source stream type
 * @tparam Stage operations of the stream. Every stream converts to one without this argument, which can be stored and assigned.
 */
template<typename T, typename S, typename Stage>
struct Stream {
  /// Elements of the source, see view().
  using View = StreamView<S>;

  Stream(std::shared_ptr<iterators::Iterator<S>> source,
         std::function<std::unique_ptr<iterators::Iterator<T>>(iterators::Iterator<S> &)> mapper)
      : dStage_([mapper = std::move(mapper)](iterators::Iterator<S> &input, const std::function<bool(std::vector<T> &)> &sink, const Workers &) {
          auto elements = mapper(input)->release();
          sink(elements);
        }),
        dSource_(std::move(source)),
        dSplittable_(false) {}

  explicit Stream(std::shared_ptr<iterators::Iterator<S>> &&source) : dSource_(std::forward<std::shared_ptr<iterators::Iterator<S>>>(source)) {
    static_assert(std::is_same_v<T, S>, "a stream without a mapper yields the elements of its source");
  }

  template<typename Iter>
  explicit Stream(Iter begin, Iter end) : dSource_(std::make_shared<iterators::ListIterator<Iter>>(std::move(begin), std::move(end))) {
    static_assert(std::is_same_v<T, S>, "a stream without a mapper yields the elements of its source");
  }

  /// Any stream with the same elements and source, whatever its operations are.
  template<typename Other, typename = std::enable_if_t<!std::is_same_v<Other, Stage> && std::is_same_v<Stage, detail::AnyChunkStage<T, S>>>>
  Stream(const Stream<T, S, Other> &other) : dStage_(Stage::of(other.dStage_)), dSource_(other.dSource_), dWorkers_(other.dWorkers_), dSplittable_(other.dSplittable_) {}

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
   * \fn Stream parallel(const size_t threads) const
   * \brief Returns a stream with the same elements that may process them on several threads. This applies to all operations of the stream, including the ones before this call.
   *
   * Results have the same order as without this call. The source must be a vector or an array, others are processed sequentially, as are streams using operations that depend on the order, such as limit, skip, scan or concatWith.
   * With sorted, distinct and reverse only the operations before the first of them run in parallel, and sorting itself. For numbers and strings distinct sorts too.
   *
   * Functions passed to map, filter, peek, sorted, reduce, find and the match operations are called from several threads at the same time, so they must not modify shared data without synchronization.
   * The same goes for the functions given to groupedBy and Collectors, and to a Collector that can combine its result containers.
   * The function passed to forEach is only called by the calling thread.
   * If functions throw, the calling thread receives the exception from the earliest part of the source that failed.
   * Distributing the work takes time: this helps with many elements or slow functions, and makes short computations slower.
   * @param threads maximum number of threads to use including the calling one, 0 to use what the hardware supports, 1 to process sequentially.
   * @return Stream object with the same elements and operations.
   */
  [[nodiscard]] Stream parallel(const size_t threads = 0) const {
    auto result = *this;
    result.dWorkers_ = {nullptr, threads == 0 ? ThreadPool::hardwareThreads() : threads};
    return result;
  }

  /**
   * \fn Stream parallel(ThreadPool &pool) const
   * \brief Like parallel(), but uses the threads of the given pool instead of those shared by all streams.
   *
   * This limits the threads that several streams use together, and keeps their work apart from that of other streams.
   * The calling thread takes part in addition to the threads of the pool. If parallel is called more than once, the last call counts.
   * @param pool threads to use. It must outlive this stream and those created from it.
   * @return Stream object with the same elements and operations.
   */
  [[nodiscard]] Stream parallel(ThreadPool &pool) const {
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
      run(source, [&](auto &chunk) {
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
      run(source, [&](auto &chunk) {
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
      run(source, [&](auto &chunk) {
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
    using K = std::decay_t<std::invoke_result_t<Discriminator, T>>;
    using Groups = GroupTable<K, std::vector<T>, std::hash<K>, std::equal_to<K>, std::allocator<std::pair<const K, std::vector<T>>>>;
    const auto add = [&discriminator](Groups &groups, auto &element) {
      groups.stateFor(discriminator(std::as_const(element)), [] { return std::vector<T>(); }).emplace_back(std::move(element));
    };
    const auto combine = [](Groups &groups, Groups &&later) {
      for (auto &group : later) {
        detail::append(groups.stateFor(std::move(group.first), [] { return std::vector<T>(); }), group.second);
      }
    };
    return collect(Collector{[] { return Groups({}, {}, {}); }, add,
                             [](Groups &groups) {
                               std::unordered_map<K, std::vector<T>> result(groups.size());
                               for (auto &group : groups) {
                                 result.emplace(std::move(group.first), std::move(group.second));
                               }
                               return result;
                             },
                             combine});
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
    // mapper = mapper stores a pointer to a function. Clang 19 rejects the type of a function here.
    return with<E>(dSplittable_, [stage = dStage_, mapper = mapper](iterators::Iterator<S> &source, const auto &sink, const Workers &workers) {
      std::vector<E> result;
      stage(source, detail::OperationSink([&](auto &chunk) {
        if constexpr (std::is_arithmetic_v<E> && detail::ReadsOnce<std::decay_t<decltype(sink)>>::value) {
          detail::MappedChunk<E, T, std::remove_reference_t<decltype(chunk)>, std::decay_t<Fun>> results(chunk, mapper);
          return sink(results);
        } else if constexpr (std::is_arithmetic_v<E> && std::is_same_v<std::decay_t<decltype(chunk)>, detail::Chunk<E>>) {
          // the elements are not needed any more, so their memory can be used again
          const size_t count = chunk.size();
          const auto elements = chunk.begin();
          for (size_t i = 0; i < count; i++) {
            elements[i] = mapper(T(elements[i]));
          }
          return sink(chunk);
        } else if constexpr (std::is_arithmetic_v<E>) {
          // assigning in place, unlike appending, can be vectorized
          const size_t count = chunk.size();
          if (result.size() < count) {
            result.resize(count);
          }
          auto from = chunk.begin();
          const auto to = result.begin();
          for (size_t i = 0; i < count; i++, ++from) {
            to[i] = mapper(T(std::move(*from)));
          }
          return detail::passFirst(result, count, sink);
        } else {
          result.clear();
          result.reserve(chunk.size());
          for (auto &&element : chunk) {
            result.emplace_back(mapper(T(std::move(element))));
          }
          return sink(result);
        } }), workers);
    });
  }

  /**
   * \fn Stream<T, S> filter(std::function<bool(T)> predicate)
   * \brief Selects all elements of this stream which satisfy a predicate.
   * @param predicate stateless predicated which is applied to all elements of stream.
   * @return Stream of filtered elements as per predicate.
   */
  template<typename Predicate>
  auto filter(Predicate &&predicate) {
    return with<T>(dSplittable_, [stage = dStage_, predicate](iterators::Iterator<S> &source, const auto &sink, const Workers &workers) {
      std::vector<T> buffer;
      stage(source, detail::OperationSink([&](auto &chunk) { return passMatching(chunk, buffer, predicate, sink); }), workers);
    });
  }

  /**
   * \fn Stream<T, S> limit(const size_t count)
   * \brief Returns a stream consisting of the elements of this stream, truncated to be no longer than count in length.
   * @param count max size of the stream.
   * @return Stream object returning elements of the provided size.
   */
  auto limit(const size_t count) {
    return with<T>(false, [stage = dStage_, count](iterators::Iterator<S> &source, const auto &sink, const Workers &workers) {
      if (count == 0) {
        return;
      }
      size_t missing = count;
      stage(source, [&](auto &chunk) {
        detail::keepFirst(chunk, std::min(chunk.size(), missing));
        missing -= chunk.size();
        return sink(chunk) && missing > 0; }, workers);
    });
  }

  /**
   * \fn Stream<T, S> skip(const size_t count)
   * \brief Returns a stream consisting of the remaining elements of this stream after discarding the first count elements of the stream.
   * @param count the number of leading elements to skip
   * @return new stream with skipped elements from stream.
   */
  auto skip(const size_t count) {
    return with<T>(false, [stage = dStage_, count](iterators::Iterator<S> &source, const auto &sink, const Workers &workers) {
      size_t excess = count;
      stage(source, [&](auto &chunk) {
        if (excess == 0) {
          return sink(chunk);
        }
        const size_t skipped = std::min(excess, chunk.size());
        excess -= skipped;
        return detail::passAfter(chunk, skipped, sink); }, workers);
    });
  }

  /**
   * \fn Stream<T, S> takeWhile(Predicate &&predicate)
   * \brief Returns the elements before the first one that does not satisfy the predicate, and stops reading there.
   * @param predicate stateless predicate to apply to the elements
   * @return new stream
   */
  template<typename Predicate>
  auto takeWhile(Predicate &&predicate) {
    return with<T>(false, [stage = dStage_, predicate](iterators::Iterator<S> &source, const auto &sink, const Workers &workers) {
      stage(source, [&](auto &chunk) {
        const size_t taken = countLeading(chunk, predicate);
        const bool more = taken == chunk.size();
        detail::keepFirst(chunk, taken);
        return (chunk.empty() || sink(chunk)) && more; }, workers);
    });
  }

  /**
   * \fn Stream<T, S> takeUntil(Predicate &&predicate)
   * \brief Returns the elements up to and including the first one that satisfies the predicate, and stops reading there.
   * @param predicate stateless predicate to apply to the elements
   * @return new stream
   */
  template<typename Predicate>
  auto takeUntil(Predicate &&predicate) {
    return with<T>(false, [stage = dStage_, predicate](iterators::Iterator<S> &source, const auto &sink, const Workers &workers) {
      stage(source, [&](auto &chunk) {
        const size_t before = countLeading(chunk, [&predicate](const T &element) { return !static_cast<bool>(predicate(element)); });
        const bool more = before == chunk.size();
        detail::keepFirst(chunk, std::min(chunk.size(), before + 1));
        return (chunk.empty() || sink(chunk)) && more; }, workers);
    });
  }

  /**
   * \fn Stream<T, S> skipWhile(Predicate &&predicate)
   * \brief Returns the first element that does not satisfy the predicate and all elements after it.
   * @param predicate stateless predicate to apply to the elements until it is not satisfied for the first time
   * @return new stream
   */
  template<typename Predicate>
  auto skipWhile(Predicate &&predicate) {
    return with<T>(false, [stage = dStage_, predicate](iterators::Iterator<S> &source, const auto &sink, const Workers &workers) {
      bool skipping = true;
      stage(source, [&](auto &chunk) {
        if (!skipping) {
          return sink(chunk);
        }
        const size_t skipped = countLeading(chunk, predicate);
        skipping = skipped == chunk.size();
        return detail::passAfter(chunk, skipped, sink); }, workers);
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
  auto scan(Result initial, Accumulator &&accumulator) {
    return with<Result>(false, [stage = dStage_, initial = std::move(initial), accumulator](iterators::Iterator<S> &source, const auto &sink, const Workers &workers) {
      Result current = initial;
      std::vector<Result> results;
      stage(source, [&](auto &chunk) {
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
        return sink(results); }, workers);
    });
  }

  /**
   * \fn Stream<T, S> distinctUntilChanged()
   * \brief Returns the elements that are not equal to the one right before them, using operator==. Unlike distinct, this keeps the order and only remembers one element.
   * @return new stream
   */
  auto distinctUntilChanged() {
    return with<T>(false, [stage = dStage_](iterators::Iterator<S> &source, const auto &sink, const Workers &workers) {
      std::optional<T> last;// of the previous chunk
      stage(source, [&](auto &chunk) {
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
        return sink(changed); }, workers);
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
  auto peek(Consumer &&consumer) {
    return with<T>(dSplittable_, [stage = dStage_, consumer](iterators::Iterator<S> &source, const auto &sink, const Workers &workers) {
      stage(source, [&](auto &chunk) {
        for (const auto &element : std::as_const(chunk)) {
          consumer(element);
        }
        return sink(chunk); }, workers);
    });
  }

  /**
   * \fn Stream<std::pair<size_t, T>, S> index()
   * \brief Numbers the elements, starting with 0.
   * @return stream of pairs of the number and the element
   */
  auto index() {
    return with<std::pair<size_t, T>>(false, [stage = dStage_](iterators::Iterator<S> &source, const auto &sink, const Workers &workers) {
      size_t position = 0;
      std::vector<std::pair<size_t, T>> results;
      stage(source, [&](auto &chunk) {
        results.clear();
        results.reserve(chunk.size());
        for (auto &&element : chunk) {
          results.emplace_back(position++, T(std::move(element)));
        }
        return sink(results); }, workers);
    });
  }

  /**
   * \fn Stream<T, S> defaultIfEmpty(T value)
   * \brief Returns the same elements, or a single value if there are none.
   * @param value the element of the new stream if this one is empty
   * @return new stream
   */
  auto defaultIfEmpty(T value) {
    return with<T>(false, [stage = dStage_, value = std::move(value)](iterators::Iterator<S> &source, const auto &sink, const Workers &workers) {
      bool isEmpty = true;
      stage(source, [&](auto &chunk) {
        isEmpty = isEmpty && chunk.empty();
        return chunk.empty() || sink(chunk); }, workers);
      if (isEmpty) {
        std::vector<T> chunk;
        chunk.emplace_back(value);
        sink(chunk);
      }
    });
  }

  /**
   * \fn Stream<T, S> concatWith(Stream<T, S2, Stage2> other)
   * \brief Returns the elements of this stream, followed by those of the other one, which is not read before this one has ended.
   * @param other stream with elements of the same type. It may be this stream or use the same source, if that can be read more than once. Its setting for parallel is not used.
   * @return new stream
   */
  template<typename S2, typename Stage2>
  auto concatWith(Stream<T, S2, Stage2> other) {
    return with<T>(false, [stage = dStage_, other = std::move(other)](iterators::Iterator<S> &source, const auto &sink, const Workers &workers) {
      bool more = true;
      stage(source, [&](auto &chunk) {
        more = sink(chunk);
        return more; }, workers);
      if (more) {
        other.dSource_->reset();
        other.run(*other.dSource_, workers, sink);
      }
    });
  }

  /**
   * \fn Stream<T, S> startWith(Stream<T, S2, Stage2> other)
   * \brief Returns the elements of the other stream, followed by those of this one, which is not read before the other one has ended.
   * @param other stream with elements of the same type. It may be this stream or use the same source, if that can be read more than once. Its setting for parallel is not used.
   * @return new stream
   */
  template<typename S2, typename Stage2>
  auto startWith(Stream<T, S2, Stage2> other) {
    return with<T>(false, [stage = dStage_, other = std::move(other)](iterators::Iterator<S> &source, const auto &sink, const Workers &workers) {
      bool more = true;
      other.dSource_->reset();
      other.run(*other.dSource_, workers, [&](auto &chunk) {
        more = sink(chunk);
        return more;
      });
      if (more) {
        source.reset();// the other stream may have read the same source
        stage(source, sink, workers);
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
  auto startWith(Values &&...values) {
    std::vector<T> elements;
    (elements.emplace_back(static_cast<T>(std::forward<Values>(values))), ...);
    return with<T>(false, [stage = dStage_, elements = std::move(elements)](iterators::Iterator<S> &source, const auto &sink, const Workers &workers) {
      std::vector<T> chunk(elements);// the sink may move the elements
      if (sink(chunk)) {
        stage(source, sink, workers);
      }
    });
  }

  /**
   * \fn Stream<std::pair<T, U>, S> zipWith(Stream<U, S2, Stage2> other)
   * \brief Pairs the first elements of both streams, then the second ones, and so on. Ends with the shorter stream.
   * All elements of the other stream are read first and kept in memory, so it must not be endless.
   * @param other stream to take the second element of each pair from. It may be this stream or use the same source, if that can be read more than once. Its setting for parallel is not used.
   * @return stream of pairs
   */
  template<typename U, typename S2, typename Stage2>
  auto zipWith(Stream<U, S2, Stage2> other) {
    return zipWith(std::move(other), [](T &&first, U &&second) { return std::pair<T, U>(std::move(first), std::move(second)); });
  }

  /**
   * \fn Stream<E, S> zipWith(Stream<U, S2, Stage2> other, Combiner &&combiner)
   * \brief Combines the first elements of both streams, then the second ones, and so on. Ends with the shorter stream.
   * All elements of the other stream are read first and kept in memory, so it must not be endless.
   * @param other stream to take the second argument of the function from. It may be this stream or use the same source, if that can be read more than once. Its setting for parallel is not used.
   * @param combiner function combining an element of this stream with one of the other
   * @return stream of the results
   */
  template<typename U, typename S2, typename Stage2, typename Combiner, typename E = std::decay_t<std::invoke_result_t<const std::decay_t<Combiner> &, T, U>>>
  auto zipWith(Stream<U, S2, Stage2> other, Combiner &&combiner) {
    return with<E>(false, [stage = dStage_, other = std::move(other), combiner = std::decay_t<Combiner>(std::forward<Combiner>(combiner))](iterators::Iterator<S> &source, const auto &sink, const Workers &workers) {
      other.dSource_->reset();
      std::vector<U> others = other.elementsOf(*other.dSource_, workers);
      if (others.empty()) {
        return;
      }
      source.reset();// the other stream may have read the same source
      size_t position = 0;
      std::vector<E> results;
      stage(source, [&](auto &chunk) {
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
        return sink(results) && position < others.size(); }, workers);
    });
  }

  /**
   * \fn Stream<T, S> repeat()
   * \brief Returns the elements of this stream again and again, which requires a source that can be read more than once. Only ends if this stream is empty, or an operation such as limit needs no more elements.
   * @return new stream
   */
  auto repeat() { return repeated(std::nullopt); }

  /**
   * \fn Stream<T, S> repeat(size_t times)
   * \brief Returns the elements of this stream, and then repeats them the given number of times, which requires a source that can be read more than once.
   * @param times number of repetitions after the first time, so 1 returns every element twice
   * @return new stream
   */
  auto repeat(size_t times) { return repeated(times); }

  /**
   * \fn Stream<T, S> sorted(Comparator comparator)
   * \brief Returns a stream consisting of the elements of this stream, sorted according to comparator.
   * @param comparator stateless function telling whether the first of two elements comes first. Without it, elements are sorted in ascending order with operator<.
   * @return new stream
   */
  template<typename Comparator = std::less<>>
  auto sorted(Comparator comparator = Comparator()) {
    return with<T>(false, [*this, comparator = std::move(comparator)](iterators::Iterator<S> &source, const auto &sink, const Workers &workers) {
      auto elements = elementsOf(source, workers);
      detail::sortElements(elements, comparator, workers);
      sink(elements);
    });
  }
  /**
   * \fn Stream<T, S> distinct()
   * \brief Returns a stream consisting of the distinct elements of this stream in ascending order, not in the order of the source.
   * Elements are compared with operator<.
   * @return new stream with unique elements.
   */
  auto distinct() {
    return with<T>(false, [*this](iterators::Iterator<S> &source, const auto &sink, const Workers &workers) {
      auto elements = elementsOf(source, workers);
      if constexpr (detail::IsSortable<T>::value) {
        detail::sortElements(elements, std::less<>(), workers);
        elements.erase(std::unique(elements.begin(), elements.end()), elements.end());
      } else {
        std::set<T> unique;
        insertAll(unique, elements);
        elements = std::vector<T>(unique.begin(), unique.end());
      }
      sink(elements);
    });
  }
  /**
   * \fn Stream<T, S> reverse()
   * \brief AType list consisting of all elements of this list in reverse order.
   * @return a new stream representing original stream elements in reverse order.
   */
  auto reverse() {
    return with<T>(false, [*this](iterators::Iterator<S> &source, const auto &sink, const Workers &workers) {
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
   * \brief Sum of all the elements in this stream. The sum has the type of the elements, so a sum of many or large
   * integers can overflow. Collectors::summingLong adds them up as a wider type.
   * @return sum
   */
  T sum() {
    if constexpr (std::is_arithmetic_v<T>) {
      const auto sumAccumulator = [](auto x_1, auto y_1) { return x_1 + y_1; };
      dSource_->reset();
      const auto sumIn = [&](iterators::Iterator<S> &source) {
        T result{};
        const auto sumAll = [&](const auto &chunk) {
          T current = result;// a local value lets the compiler vectorize the loop
          for (const T element : chunk) {
            current = sumAccumulator(current, element);
          }
          result = current;
        };
        if constexpr (std::is_integral_v<T>) {
          run(source, detail::ReductionSink(sumAll, [&](const auto &chunk, const auto &predicate) {
                T current = result;
                for (const T element : chunk) {
                  current = sumAccumulator(current, predicate(element) ? element : T{});
                }
                result = current;
              }));
        } else {
          run(source, detail::ReductionSink([&](const auto &chunk) {
                if constexpr (detail::IsMappedChunk<std::decay_t<decltype(chunk)>>::value) {
                  detail::forEachBlock(chunk, sumAll);// the additions have to stay in order, so they are not vectorized
                } else {
                  sumAll(chunk);
                }
              }));
        }
        return std::optional<T>(result);
      };
      if (const auto partials = mapSlices<T>(sumIn)) {
        T result{};
        for (const auto &partial : *partials) {
          result = sumAccumulator(result, partial.value_or(T{}));
        }
        return result;
      }
      return *sumIn(*dSource_);
    } else {
      return reduce(T{}, [](const auto &x_1, const auto &y_1) { return x_1 + y_1; });
    }
  }

  template<typename Supplier, typename Accumulator, typename Finisher>
  auto collect(Collector<Supplier, Accumulator, Finisher> &&collector) {
    using State = std::decay_t<std::invoke_result_t<const Supplier &>>;
    if constexpr (detail::IsCounting<Accumulator>::value) {
      if (hasStage()) {// otherwise the size of the source is enough
        State result = count();
        return collector.finisher()(result);
      }
    }
    dSource_->reset();
    if constexpr (IsCombining<Accumulator>::value) {
      if (auto partials = accumulateSlices<State>(collector)) {
        combineAll(collector.accumulator(), *partials);
        return collector.finisher()(*partials->front());
      }
    }
    if constexpr (std::is_same_v<T, S> && std::is_invocable_v<const Accumulator &, State &, const T &>) {
      if (!hasStage()) {
        if (const auto [first, count] = dSource_->remainingSpan(); first != nullptr) {
          return collector.apply(first, first + count);
        }
      }
    }
    const auto accumulate = collector.accumulator();
    auto container = collector.supplier()();
    runInOrder([&](auto &chunk) {
      accumulateAll(accumulate, container, chunk);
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
      run(slice, [&](auto &chunk) {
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
    run(*dSource_, [&](auto &chunk) {
      if constexpr (std::is_arithmetic_v<T>) {
        T current = output;// a local value lets the compiler vectorize the loop
        for (const T element : chunk) {
          current = binaryAccumulator(current, T(element));
        }
        output = current;
      } else {
        for (auto &&element : chunk) {
          output = binaryAccumulator(output, T(std::move(element)));
        }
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
      const auto countAll = [&](const auto &chunk) {
        if constexpr (!detail::IsMappedChunk<std::decay_t<decltype(chunk)>>::value) {
          result += chunk.size();
        } else {
          for (const auto &element : chunk) {// calls the function of a map
            static_cast<void>(element);
            ++result;
          }
        }
      };
      const auto countMatching = [&](const auto &chunk, const auto &predicate) {
        size_t matches = 0;// a local value lets the compiler vectorize the loop
        for (const T &element : chunk) {
          matches += predicate(element) ? 1 : 0;
        }
        result += matches;
      };
      run(source, detail::ReductionSink(countAll, countMatching));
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
    runInOrder([&](auto &chunk) {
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
   * \brief Creates Stream View which copies all elements of the source, even if this stream has been used before
   * @return Stream<S>::View of the Stream
   */
  View view() {
    dSource_->reset();
    return View(*dSource_);
  }

 private:
  template<typename, typename, typename>
  friend struct Stream;

  using Workers = detail::Workers;

  Stream(std::shared_ptr<iterators::Iterator<S>> source, const Workers &workers, bool splittable, Stage stage)
      : dStage_(std::move(stage)), dSource_(std::move(source)), dWorkers_(workers), dSplittable_(splittable) {}

  /// Stream with the same source and other operations.
  template<typename E, typename NextStage>
  Stream<E, S, NextStage> with(bool splittable, NextStage stage) const {
    return Stream<E, S, NextStage>(dSource_, dWorkers_, splittable, std::move(stage));
  }

  /// Whether there is any operation.
  [[nodiscard]] bool hasStage() const {
    if constexpr (std::is_same_v<Stage, detail::AnyChunkStage<T, S>>) {
      return static_cast<bool>(dStage_);
    } else {
      return true;
    }
  }

  /// More slices than threads, as some threads and some elements are slower than others.
  static constexpr size_t SLICES_PER_THREAD = 4;

  Stage dStage_;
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
  template<typename Elements, typename Predicate>
  static size_t countLeading(const Elements &chunk, const Predicate &predicate) {
    return static_cast<size_t>(std::distance(chunk.begin(), std::find_if_not(chunk.begin(), chunk.end(), [&](const T &element) { return static_cast<bool>(predicate(element)); })));
  }

  auto repeated(std::optional<size_t> times) const {
    return with<T>(false, [stage = dStage_, times](iterators::Iterator<S> &source, const auto &sink, const Workers &workers) {
      bool more = true;
      for (size_t i = 0; more && (!times.has_value() || i <= *times); i++) {
        if (i > 0) {
          source.reset();
        }
        bool isEmpty = true;
        stage(source, [&](auto &chunk) {
          isEmpty = isEmpty && chunk.empty();
          more = sink(chunk);
          return more; }, workers);
        more = more && !isEmpty;
      }
    });
  }

  /// Run the pipeline.
  template<typename Sink>
  void run(iterators::Iterator<S> &source, const Sink &sink) const { run(source, dWorkers_, sink); }

  template<typename Sink>
  void run(iterators::Iterator<S> &source, const Workers &workers, const Sink &sink) const { dStage_(source, sink, workers); }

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
    return pool(workers).run(slices, workers.threads, [&](size_t index, const ThreadPool::Job &job) {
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
  template<typename Sink>
  void runInOrder(const Sink &sink) const {
    std::vector<std::vector<T>> partials;
    if (hasStage() && gatherSlices(*dSource_, dWorkers_, partials)) {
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
             run(slice, [&](auto &chunk) {
               detail::append(elements, chunk);
               return isNeeded();
             });
             partials[index] = std::move(elements);
             return true;
           })
        .has_value();
  }

  std::vector<T> elementsOf(iterators::Iterator<S> &source, const Workers &workers) const {
    if (!hasStage()) {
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
    run(source, workers, [&](auto &chunk) {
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

  /// Combine all containers into the first one.
  template<typename Accumulator, typename State>
  void combineAll(const Accumulator &accumulator, std::vector<std::optional<State>> &partials) const {
    if constexpr (detail::IsGroupTable<State>::value) {
      size_t groups = 0;
      for (const auto &partial : partials) {
        groups += partial.has_value() ? partial->size() : 0;
      }
      constexpr size_t MIN_GROUPS = 16384;// fewer take less time than waking up the threads
      if (partials.size() > 1 && groups >= MIN_GROUPS) {
        combinePartitions(accumulator, partials);
        return;
      }
    }
    for (size_t i = 1; i < partials.size(); i++) {
      if (auto &later = partials[i]) {
        accumulator.combine(*partials.front(), std::move(*later));
        later.reset();
      }
    }
  }

  /// Combine many groups on several threads, each of which takes care of the keys in one part of the hash values.
  template<typename Accumulator, typename Groups>
  void combinePartitions(const Accumulator &accumulator, std::vector<std::optional<Groups>> &partials) const {
    constexpr unsigned MAX_BITS = 6;
    unsigned bits = 1;
    while (bits < MAX_BITS && (size_t{1} << bits) < dWorkers_.threads) {
      ++bits;
    }
    std::vector<std::optional<Groups>> partitions(size_t{1} << bits);
    size_t groups = 0;// counts keys that several threads have seen more than once
    for (const auto &partial : partials) {
      groups += partial.has_value() ? partial->size() : 0;
    }
    pool(dWorkers_).run(partitions.size(), dWorkers_.threads, [&](size_t index, const ThreadPool::Job &) {
      Groups combined = partials.front()->emptyPartition(bits);
      combined.reserveSlots(groups >> bits);
      for (auto &partial : partials) {
        if (partial.has_value()) {
          accumulator.combine(combined, partial->takePartition(static_cast<std::uint32_t>(index), bits));
        }
      }
      partitions[index].emplace(std::move(combined));
      return true;
    });
    size_t total = 0;
    for (const auto &partition : partitions) {
      total += partition->size();
    }
    Groups result = partials.front()->emptyPartition(0);
    result.reserveEntries(total);
    for (auto &partition : partitions) {
      result.appendEntries(*partition);
      partition.reset();
    }
    partials.front().emplace(std::move(result));
  }

  static ThreadPool &pool(const Workers &workers) { return workers.pool != nullptr ? *workers.pool : ThreadPool::shared(); }

  // Reading in place and in chunks are separate functions, and both fill a local container before returning it.
  // Otherwise compilers cannot tell who else may access the container, and generate slower code.
  template<typename State, typename Supplier, typename Accumulator, typename Finisher>
  std::optional<State> accumulateSlice(iterators::Iterator<S> &slice, const Collector<Supplier, Accumulator, Finisher> &collector) const {
    if constexpr (std::is_same_v<T, S> && std::is_invocable_v<const Accumulator &, State &, const T &>) {
      if (!hasStage()) {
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
    run(source, [&](auto &chunk) {
      accumulateAll(accumulate, container, chunk);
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
    run(source, [&](auto &chunk) {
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

  template<typename Accumulate, typename State, typename Elements>
  static void accumulateAll(const Accumulate &accumulate, State &container, Elements &chunk) {
    for (auto &&element : chunk) {
      if constexpr (std::is_same_v<Elements, detail::Chunk<const T>> && !std::is_invocable_v<const Accumulate &, State &, const T &>) {
        T copy(element);
        accumulate(container, copy);
      } else {
        accumulate(container, element);
      }
    }
  }

  /// Pass the elements that satisfy the predicate to the sink, using the buffer if the chunk must not be modified.
  template<typename Elements, typename Predicate, typename Sink>
  static bool passMatching(Elements &chunk, std::vector<T> &buffer, const Predicate &predicate, const Sink &sink) {
    if constexpr (detail::ReducesMatches<Sink>::value) {
      if constexpr (detail::IsReadDirectly<Elements>::value) {
        return sink.matching(chunk, predicate);
      } else {
        detail::forEachBlock(chunk, [&](const auto &block) { sink.matching(block, predicate); });
        return true;
      }
    } else if constexpr (std::is_trivially_copyable_v<T> && std::is_copy_assignable_v<T> && std::is_default_constructible_v<T> && sizeof(T) <= 2 * sizeof(void *)) {
      // always write, but only advance on a match: avoids branches the CPU cannot predict
      const size_t count = chunk.size();
      const auto keep = [&](auto from, const auto to, size_t size) {
        size_t kept = 0;
        for (size_t i = 0; i < size; i++, ++from) {
          const T element = *from;
          to[kept] = element;
          kept += predicate(element) ? 1 : 0;
        }
        return kept;
      };
      if constexpr (std::is_same_v<Elements, detail::Chunk<const T>> || detail::IsMappedChunk<Elements>::value) {
        if (buffer.size() < count) {
          buffer.resize(count);
        }
        size_t kept = 0;
        if constexpr (detail::IsReadDirectly<Elements>::value) {
          kept = keep(chunk.begin(), buffer.begin(), count);
        } else {
          detail::forEachBlock(chunk, [&](const auto &block) { kept += keep(block.begin(), buffer.begin() + static_cast<std::ptrdiff_t>(kept), block.size()); });
        }
        return kept == 0 || detail::passFirst(buffer, kept, sink);
      } else {
        const size_t kept = keep(chunk.begin(), chunk.begin(), count);
        detail::keepFirst(chunk, kept);
        return kept == 0 || sink(chunk);
      }
    } else {
      buffer.clear();
      for (auto &element : chunk) {
        if (predicate(std::as_const(element))) {
          buffer.emplace_back(std::move(element));
        }
      }
      return buffer.empty() || sink(buffer);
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
  auto toSetImpl() {
    // elements that are not needed any more are moved from
    if constexpr (std::is_same_v<Container, std::unordered_set<T>>) {
      struct Nothing {};
      using Values = GroupTable<T, Nothing, std::hash<T>, std::equal_to<T>, std::allocator<T>>;
      auto add = [](Values &values, auto &element) {
        if constexpr (std::is_constructible_v<T, decltype(std::move(element))>) {
          values.stateFor(std::move(element), [] { return Nothing(); });
        }
      };
      auto finish = [](Values &values) {
        Container result(values.size());
        for (auto &value : values) {
          result.emplace(std::move(value.first));
        }
        return result;
      };
      auto combine = [](Values &values, Values &&later) {
        for (auto &value : later) {
          values.stateFor(std::move(value.first), [] { return Nothing(); });
        }
      };
      return collect(Collector{[] { return Values({}, {}, {}); }, std::move(add), std::move(finish), std::move(combine)});
    } else if constexpr (detail::IsSortable<T>::value) {
      using Values = detail::SortedValues<T>;
      auto finish = [](Values &collected) {
        auto &values = collected.values();
        return Container(std::make_move_iterator(values.begin()), std::make_move_iterator(values.end()));
      };
      return collect(Collector{[] { return Values(); }, [](Values &values, auto &element) { values.add(std::move(element)); }, std::move(finish),
                               [](Values &values, Values &&later) { values.merge(std::move(later)); }});
    } else {
      dSource_->reset();
      auto elements = elementsOf(*dSource_, dWorkers_);
      Container result;
      insertAll(result, elements);
      return result;
    }
  }
};
}// namespace aalbatross::utils::streams

#endif// INCLUDED_STREAMS4CPP_STREAM_H_