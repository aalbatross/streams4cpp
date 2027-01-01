#ifndef INCLUDED_STREAMS4CPP_UB_STREAM_H_
#define INCLUDED_STREAMS4CPP_UB_STREAM_H_
#include "aalbatross/utils/iterators/generators.h"
#include "aalbatross/utils/iterators/listiterator.h"
#include "aalbatross/utils/iterators/listiterator_view.h"
#include "collector.h"
#include "processor.h"
#include "sortedvalues.h"

#include <algorithm>
#include <cstddef>
#include <deque>
#include <functional>
#include <limits>
#include <list>
#include <memory>
#include <optional>
#include <set>
#include <stdexcept>
#include <type_traits>
#include <unordered_set>
#include <utility>
#include <vector>

namespace aalbatross::utils::streams {
namespace detail {
/// Gives access to the elements of a stream one at a time.
template<typename T>
struct Puller {
  virtual ~Puller() = default;

  /// Replace result by the next element. Returns false if there is none.
  virtual bool pull(std::optional<T> &result) = 0;
};

/// Reads the source of a stream.
template<typename T>
struct SourcePuller final : public Puller<T>, private iterators::Visitor<T> {
  explicit SourcePuller(std::shared_ptr<iterators::Iterator<T>> source) : dSource_(std::move(source)) {}

  bool pull(std::optional<T> &result) override {
    result.reset();
    dResult_ = &result;
    dSource_->visitRemaining(*this);
    return result.has_value();
  }

 private:
  // false, to stop after a single element
  bool accept(const T &element) override {
    dResult_->emplace(element);
    return false;
  }
  bool accept(T &&element) override {
    dResult_->emplace(std::move(element));
    return false;
  }

  std::shared_ptr<iterators::Iterator<T>> dSource_;
  std::optional<T> *dResult_ = nullptr;
};

/// Keeps elements until they are pulled.
template<typename T>
struct PulledElements final : public iterators::Visitor<T> {
  bool accept(const T &element) override {
    dElements_.emplace_back(element);
    return true;
  }
  bool accept(T &&element) override {
    dElements_.emplace_back(std::move(element));
    return true;
  }

  bool pull(std::optional<T> &result) {
    result.reset();
    if (dElements_.empty()) {
      return false;
    }
    result.emplace(std::move(dElements_.front()));
    dElements_.pop_front();
    return true;
  }

 private:
  std::deque<T> dElements_;
};

/// Whether an operation has to do something after the last element.
template<typename Operation, typename E, typename = void>
struct HasFinish : std::false_type {};
template<typename Operation, typename E>
struct HasFinish<Operation, E, std::void_t<decltype(std::declval<Operation &>().finish(std::declval<iterators::Visitor<E> &>()))>> : std::true_type {};

/// Keeps a function that has no state worth sharing, without allocating memory.
template<typename Function>
struct Direct {
  Function function;
  const Function &operator*() const { return function; }
};

/// Keep a function given to a stream. If calling it may change its state, all copies of the stream share it.
template<typename... Args, typename Function>
auto hold(Function &&function) {
  using F = std::decay_t<Function>;
  if constexpr (std::is_trivially_copyable_v<F> && std::is_invocable_v<const F &, Args...>) {
    return Direct<F>{std::forward<Function>(function)};
  } else {
    return std::make_shared<F>(std::forward<Function>(function));
  }
}

/// Passes elements to a function, as a class that iterators know.
template<typename T, typename Function>
struct FunctionVisitor final : public iterators::Visitor<T> {
  explicit FunctionVisitor(Function &function) : dFunction_(function) {}
  bool accept(const T &element) override { return dFunction_(element); }
  bool accept(T &&element) override { return dFunction_(std::move(element)); }

 private:
  Function &dFunction_;
};

/// The same without virtual functions, for operations known at compile time.
template<typename T, typename Function>
struct Receiver {
  Function &function;
  bool accept(const T &element) { return function(element); }
  bool accept(T &&element) { return function(std::move(element)); }
};

/// The function at the end of a reduction that also takes elements that do not match, together with that information. Filters
/// right before it then need no branch, which the CPU often cannot predict.
template<typename Add>
struct ReductionFunction {
  Add add;// called with an element, and whether it belongs to the result

  template<typename Element>
  bool operator()(const Element &element) {
    add(element, true);
    return true;
  }
};
template<typename Add>
ReductionFunction(Add) -> ReductionFunction<Add>;

/// Collects numbers and other small elements. They are always written to a block, but only kept there if they belong to the
/// result, so that a filter needs no branch.
template<typename T>
class FilteredElements {
 public:
  using IsSupported = std::bool_constant<std::is_trivially_copyable_v<T> && std::is_copy_assignable_v<T> && std::is_trivially_default_constructible_v<T> && !std::is_same_v<T, bool> && sizeof(T) <= 2 * sizeof(void *)>;

  FilteredElements() {}// NOLINT(modernize-use-equals-default): this leaves the block without values

  void add(const T &element, bool matches) {
    dBlock_[dCount_] = element;
    dCount_ += matches ? 1 : 0;
    if (dCount_ == BLOCK_SIZE) {
      flush();
    }
  }

  std::vector<T> release() {
    flush();
    return std::move(dElements_);
  }

 private:
  static constexpr size_t BLOCK_SIZE = 256;

  void flush() {
    dElements_.insert(dElements_.end(), dBlock_, dBlock_ + dCount_);
    dCount_ = 0;
  }

  std::vector<T> dElements_;
  size_t dCount_ = 0;
  T dBlock_[BLOCK_SIZE];
};

template<typename Function>
struct IsReductionFunction : std::false_type {};
template<typename Add>
struct IsReductionFunction<ReductionFunction<Add>> : std::true_type {};

/// Operation of filter.
template<typename Predicate>
struct Filtering {
  Predicate &predicate;// may have a state of its own

  template<typename Next, typename Element>
  bool operator()(Next &next, Element &&element) const {
    return !predicate(std::as_const(element)) || next.accept(std::forward<Element>(element));
  }
};

template<typename Operation>
struct IsFiltering : std::false_type {};
template<typename Predicate>
struct IsFiltering<Filtering<Predicate>> : std::true_type {};

/// Elements of a source that are next to each other in memory.
template<typename T>
struct Elements {
  const T *first;
  size_t count;
};

/// A source of any other kind.
template<typename T>
struct OtherSource {
  iterators::Iterator<T> &iterator;
};

/// Whether a stage passes on the elements of its source, whatever it does with them, without reading other streams.
template<typename Stage, typename = void>
struct ReadsOnlySource : std::false_type {};
template<typename Stage>
struct ReadsOnlySource<Stage, std::void_t<typename Stage::ReadsOnlySource>> : Stage::ReadsOnlySource {};

/// Whether the last operation of a stage is a filter.
template<typename Stage, typename = void>
struct EndsWithFilter : std::false_type {};
template<typename Stage>
struct EndsWithFilter<Stage, std::void_t<typename Stage::EndsWithFilter>> : Stage::EndsWithFilter {};

// A stage is the operations of a stream. It has no state, so that a stream can be used again, and two functions:
// - run(source, function) pushes the elements of the source, one at a time, through the operations into the function,
//   until that returns false
// - pull(source) starts over and hands out the elements one at a time. Reads independently of others wherever the
//   sources allow it. The stage has to exist as long as the result is used.

/// Any operations, or none. This is what streams with a simple type have, at the cost of a virtual call per element.
template<typename T, typename BASE>
struct AnyStage {
  using Source = iterators::Iterator<BASE>;
  using ReadsOnlySource = std::is_same<T, BASE>;

  AnyStage() = default;
  template<typename Stage>
  static AnyStage of(Stage stage) {
    AnyStage result;
    result.dStage_ = std::make_shared<Model<Stage>>(std::move(stage));
    return result;
  }

  template<typename Function>
  void run(Source &source, Function &&function) const {
    if constexpr (std::is_same_v<T, BASE>) {
      if (!dStage_) {
        if (const auto [first, count] = source.remainingSpan(); first != nullptr) {
          for (auto element = first; element != first + count && function(*element); ++element) {}
          return;
        }
        if constexpr (std::is_integral_v<T> && !std::is_same_v<T, bool>) {
          if (auto *range = dynamic_cast<iterators::RangeIterator<T> *>(&source)) {
            range->passRemaining(function);
            return;
          }
        }
        FunctionVisitor<T, std::remove_reference_t<Function>> visitor(function);
        source.visitRemaining(visitor);
        return;
      }
    }
    FunctionVisitor<T, std::remove_reference_t<Function>> visitor(function);
    dStage_->run(source, visitor);
  }

  /// The same for sources known at compile time, if there is no operation.
  template<typename Function>
  void run(const Elements<BASE> &source, Function &&function) const {
    for (const BASE *element = source.first; element != source.first + source.count && function(*element); ++element) {}
  }
  template<typename Integer, typename Function>
  void run(iterators::RangeIterator<Integer> &source, Function &&function) const { source.passRemaining(function); }

  template<typename Function>
  void run(const OtherSource<BASE> &source, Function &&function) const {
    FunctionVisitor<T, std::remove_reference_t<Function>> visitor(function);
    if constexpr (std::is_same_v<T, BASE>) {
      if (!dStage_) {
        source.iterator.visitRemaining(visitor);
        return;
      }
    }
    dStage_->run(source.iterator, visitor);
  }

  /// Whether there is no operation whose type is unknown.
  bool isKnown() const { return !dStage_; }

  std::unique_ptr<Puller<T>> pull(const std::shared_ptr<Source> &source) const {
    if constexpr (std::is_same_v<T, BASE>) {
      if (!dStage_) {
        std::shared_ptr<Source> own = source->restarted();
        if (own == nullptr) {
          own = source;
          own->reset();
        }
        return std::make_unique<SourcePuller<T>>(std::move(own));
      }
    }
    return dStage_->pull(source);
  }

 private:
  struct Concept {
    virtual ~Concept() = default;
    virtual void run(Source &source, iterators::Visitor<T> &next) const = 0;
    virtual std::unique_ptr<Puller<T>> pull(const std::shared_ptr<Source> &source) const = 0;
  };
  template<typename Stage>
  struct Model final : public Concept {
    explicit Model(Stage stage) : dStage_(std::move(stage)) {}
    void run(Source &source, iterators::Visitor<T> &next) const override {
      dStage_.run(source, [&next](auto &&element) { return next.accept(std::forward<decltype(element)>(element)); });
    }
    std::unique_ptr<Puller<T>> pull(const std::shared_ptr<Source> &source) const override { return dStage_.pull(source); }

   private:
    Stage dStage_;
  };

  std::shared_ptr<const Concept> dStage_;// empty if there is no operation
};

/// Another stream that a stage reads.
template<typename Stage, typename BASE>
struct Part {
  Stage stage;
  std::shared_ptr<iterators::Iterator<BASE>> source;

  template<typename Function>
  void start(Function &&function) const {
    source->reset();
    stage.run(*source, function);
  }
  auto pull() const { return stage.pull(source); }
};

/**
 * Passes the elements of another stage through an operation.
 * @tparam MakeOperation creates an operation in its initial state. That is called with the next visitor and an element,
 * and returns false if it needs no more of them. It may have a function finish(next), called after the last element.
 */
template<typename From, typename T, typename BASE, typename Previous, typename MakeOperation>
struct OperationStage {
  using Source = iterators::Iterator<BASE>;
  using Operation = std::invoke_result_t<const MakeOperation &>;
  using ReadsOnlySource = detail::ReadsOnlySource<Previous>;
  using EndsWithFilter = IsFiltering<Operation>;

  OperationStage(Previous previous, MakeOperation makeOperation) : dPrevious_(std::move(previous)), dMakeOperation_(std::move(makeOperation)) {}

  template<typename Input, typename Function>
  void run(Input &source, Function &&function) const {
    Receiver<T, std::remove_reference_t<Function>> next{function};
    Operation operation = dMakeOperation_();
    if constexpr (IsFiltering<Operation>::value && IsReductionFunction<std::remove_reference_t<Function>>::value) {
      // the predicate only gets elements that match the filters before it
      ReductionFunction matching{[&](const T &element, bool matches) { function.add(element, matches && operation.predicate(element)); }};
      dPrevious_.run(source, matching);
    } else if constexpr (HasFinish<Operation, T>::value) {
      bool more = true;
      dPrevious_.run(source, [&](auto &&element) {
        more = operation(next, std::forward<decltype(element)>(element));
        return more;
      });
      if (more) {
        operation.finish(next);
      }
    } else {
      dPrevious_.run(source, [&](auto &&element) { return operation(next, std::forward<decltype(element)>(element)); });
    }
  }

  bool isKnown() const { return dPrevious_.isKnown(); }

  std::unique_ptr<Puller<T>> pull(const std::shared_ptr<Source> &source) const { return std::make_unique<Pulled>(dPrevious_.pull(source), dMakeOperation_()); }

 private:
  struct Pulled final : public Puller<T> {
    Pulled(std::unique_ptr<Puller<From>> previous, Operation operation) : dPrevious_(std::move(previous)), dOperation_(std::move(operation)) {}

    bool pull(std::optional<T> &result) override {
      while (!dReady_.pull(result)) {
        if (dEnded_) {
          return false;
        }
        iterators::Visitor<T> &next = dReady_;
        if (dPrevious_->pull(dElement_)) {
          dEnded_ = !dOperation_(next, std::move(*dElement_));
        } else {
          dEnded_ = true;
          if constexpr (HasFinish<Operation, T>::value) {
            dOperation_.finish(next);
          }
        }
      }
      return true;
    }

   private:
    std::unique_ptr<Puller<From>> dPrevious_;
    Operation dOperation_;
    std::optional<From> dElement_;
    PulledElements<T> dReady_;
    bool dEnded_ = false;
  };

  Previous dPrevious_;
  MakeOperation dMakeOperation_;
};

/// Stage that does not read its source if its limit is 0.
template<typename T, typename BASE, typename Limited>
struct LimitStage {
  using Source = iterators::Iterator<BASE>;
  using ReadsOnlySource = detail::ReadsOnlySource<Limited>;

  template<typename Input, typename Function>
  void run(Input &source, Function &&function) const {
    if (!isEmpty) {
      limited.run(source, function);
    }
  }
  bool isKnown() const { return limited.isKnown(); }

  std::unique_ptr<Puller<T>> pull(const std::shared_ptr<Source> &source) const {
    if (isEmpty) {
      return std::make_unique<Empty>();
    }
    return limited.pull(source);
  }

  Limited limited;
  bool isEmpty;

 private:
  struct Empty final : public Puller<T> {
    bool pull(std::optional<T> &result) override {
      result.reset();
      return false;
    }
  };
};

/// One stream after another. Each of them starts over right before it is needed, as both may read the same source.
template<typename T, typename BASE, typename Previous, typename Other>
struct ConcatStage {
  using Source = iterators::Iterator<BASE>;

  ConcatStage(Previous stream, Other other, bool isOtherFirst) : dStream_(std::move(stream)), dOther_(std::move(other)), dIsOtherFirst_(isOtherFirst) {}

  template<typename Function>
  void run(Source &source, Function &&function) const {
    bool more = true;
    const auto pass = [&function, &more](auto &&element) {
      more = function(std::forward<decltype(element)>(element));
      return more;
    };
    if (dIsOtherFirst_) {
      dOther_.start(pass);
      if (more) {
        source.reset();
        dStream_.run(source, pass);
      }
    } else {
      dStream_.run(source, pass);
      if (more) {
        dOther_.start(pass);
      }
    }
  }

  std::unique_ptr<Puller<T>> pull(const std::shared_ptr<Source> &source) const { return std::make_unique<Pulled>(*this, source); }

 private:
  struct Pulled final : public Puller<T> {
    Pulled(const ConcatStage &stage, std::shared_ptr<Source> source) : dStage_(stage), dSource_(std::move(source)), dCurrent_(open(true)) {}

    bool pull(std::optional<T> &result) override {
      if (dCurrent_->pull(result)) {
        return true;
      }
      if (dIsSecond_) {
        return false;
      }
      dIsSecond_ = true;
      dCurrent_ = open(false);
      return dCurrent_->pull(result);
    }

   private:
    std::unique_ptr<Puller<T>> open(bool isFirst) const { return isFirst == dStage_.dIsOtherFirst_ ? dStage_.dOther_.pull() : dStage_.dStream_.pull(dSource_); }

    const ConcatStage &dStage_;
    std::shared_ptr<Source> dSource_;
    std::unique_ptr<Puller<T>> dCurrent_;
    bool dIsSecond_ = false;
  };

  Previous dStream_;
  Other dOther_;
  bool dIsOtherFirst_;
};

/// Pushes the elements of one stream, and pulls those of the other.
template<typename A, typename B, typename T, typename BASE, typename Previous, typename Other, typename Combiner>
struct ZipStage {
  using Source = iterators::Iterator<BASE>;

  ZipStage(Previous previous, Other other, Combiner combiner) : dPrevious_(std::move(previous)), dOther_(std::move(other)), dCombiner_(std::move(combiner)) {}

  template<typename Function>
  void run(Source &source, Function &&function) const {
    const auto others = dOther_.pull();
    std::optional<B> other;
    dPrevious_.run(source, [&](auto &&element) {
      return others->pull(other) && function(T(dCombiner_(std::as_const(element), std::as_const(*other))));
    });
  }

  std::unique_ptr<Puller<T>> pull(const std::shared_ptr<Source> &source) const { return std::make_unique<Pulled>(*this, source); }

 private:
  struct Pulled final : public Puller<T> {
    Pulled(const ZipStage &stage, const std::shared_ptr<Source> &source) : dStage_(stage), dElements_(stage.dPrevious_.pull(source)), dOthers_(stage.dOther_.pull()) {}

    bool pull(std::optional<T> &result) override {
      result.reset();
      if (!dEnded_ && dElements_->pull(dElement_) && dOthers_->pull(dOther_)) {
        result.emplace(dStage_.dCombiner_(std::as_const(*dElement_), std::as_const(*dOther_)));
      }
      dEnded_ = !result.has_value();
      return !dEnded_;
    }

   private:
    const ZipStage &dStage_;
    std::unique_ptr<Puller<A>> dElements_;
    std::unique_ptr<Puller<B>> dOthers_;
    std::optional<A> dElement_;
    std::optional<B> dOther_;
    bool dEnded_ = false;
  };

  Previous dPrevious_;
  Other dOther_;
  mutable Combiner dCombiner_;
};

template<typename T, typename BASE, typename Previous>
struct RepeatStage {
  using Source = iterators::Iterator<BASE>;

  RepeatStage(Previous stream, std::optional<size_t> times) : dStream_(std::move(stream)), dTimes_(times) {}

  template<typename Function>
  void run(Source &source, Function &&function) const {
    bool more = true;
    for (size_t i = 0; more && (!dTimes_.has_value() || i <= *dTimes_); i++) {
      if (i > 0) {
        source.reset();
      }
      bool isEmpty = true;
      dStream_.run(source, [&](auto &&element) {
        isEmpty = false;
        more = function(std::forward<decltype(element)>(element));
        return more;
      });
      more = more && !isEmpty;
    }
  }

  std::unique_ptr<Puller<T>> pull(const std::shared_ptr<Source> &source) const { return std::make_unique<Pulled>(*this, source); }

 private:
  struct Pulled final : public Puller<T> {
    Pulled(const RepeatStage &stage, std::shared_ptr<Source> source) : dStage_(stage), dSource_(std::move(source)), dCurrent_(stage.dStream_.pull(dSource_)) {}

    bool pull(std::optional<T> &result) override {
      if (dCurrent_->pull(result)) {
        return true;
      }
      if (dIsFinished_ || (dStage_.dTimes_.has_value() && dRepetitions_ == *dStage_.dTimes_)) {
        return false;
      }
      ++dRepetitions_;
      dCurrent_ = dStage_.dStream_.pull(dSource_);
      dIsFinished_ = !dCurrent_->pull(result);
      return !dIsFinished_;
    }

   private:
    const RepeatStage &dStage_;
    std::shared_ptr<Source> dSource_;
    std::unique_ptr<Puller<T>> dCurrent_;
    size_t dRepetitions_ = 0;
    bool dIsFinished_ = false;
  };

  Previous dStream_;
  std::optional<size_t> dTimes_;
};

/// Runs a list of processors, which exchange type erased elements and cannot stop the source themselves.
template<typename T, typename BASE>
struct ProcessorStage {
  using Source = iterators::Iterator<BASE>;

  explicit ProcessorStage(std::vector<std::shared_ptr<Processor>> processors) : dProcessors_(std::move(processors)) {}

  template<typename Function>
  void run(Source &source, Function &&function) const {
    bool more = true;
    auto forward = [&function, &more](const T &element) { more = more && function(element); };
    const auto chain = connect(forward);
    while (more && source.hasNext()) {
      chain.front()->process(source.next().value());
    }
    disconnect();
  }

  std::unique_ptr<Puller<T>> pull(const std::shared_ptr<Source> &) const {
    // the processors belong to all streams using them, so they cannot be left in the middle of their work
    throw std::logic_error("a stream made of processors cannot be the second one of zipWith");
  }

 private:
  template<typename Forward>
  std::vector<std::shared_ptr<Processor>> connect(const Forward &forward) const {
    auto chain = dProcessors_;
    chain.emplace_back(std::make_shared<ConsumerProcessor<Forward, T>>(Forward(forward)));
    for (size_t i = 0; i < chain.size(); i++) {
      if (i + 1 < chain.size()) {
        chain[i]->setListener(chain[i + 1]);
      }
      chain[i]->reset();
    }
    return chain;
  }

  void disconnect() const {
    if (!dProcessors_.empty()) {
      dProcessors_.back()->setListener(nullptr);
    }
  }

  std::vector<std::shared_ptr<Processor>> dProcessors_;
};

/// Identifies a source that a stream reads, and tells whether it can be read at two positions at the same time.
struct UsedSource {
  const void *source;
  std::function<bool()> isRestartable;
};
}// namespace detail

/**
 * \class UBStream
 * \brief A sequence of elements supporting sequential and parallel aggregate operations on unbounded stream.
 *
 * To perform a computation, stream operations are composed into a stream pipeline. AType stream pipeline consists of a source (which might be an array, a collection, a generator function, an I/O channel, etc), zero or more intermediate operations (which transform a stream into another stream, such as filter(Predicate)), and a terminal operation (which produces a result or side-effect, such as count() or forEach(Consumer)). Streams are lazy; computation on the source data is only performed when the terminal operation is initiated, and source elements are consumed only as needed.
 * Collections and streams, while bearing some superficial similarities, have different goals. Collections are primarily concerned with the efficient management of, and access to, their elements. By contrast, streams do not provide a means to directly access or manipulate their elements, and are instead concerned with declaratively describing their source and the computational operations which will be performed in aggregate on that source.
 * @tparam T target stream type
 * @tparam S source stream type
 * @tparam BASE type of the elements of the source
 * @tparam Stage operations of the stream. Every stream converts to one without this argument, which can be stored and assigned.
 */
template<typename T, typename S = T, typename BASE = T, typename Stage = detail::AnyStage<T, BASE>>
struct UBStream {
  template<typename Iter>
  explicit UBStream(Iter begin, Iter end) : dSourceData_(std::make_shared<iterators::ListIterator<Iter>>(std::move(begin), std::move(end))) {
    static_assert(std::is_same_v<T, BASE>, "a stream without operations yields the elements of its source");
  }

  explicit UBStream(std::shared_ptr<iterators::Iterator<BASE>> &&source) : dSourceData_(std::move(source)) {
    static_assert(std::is_same_v<T, BASE>, "a stream without operations yields the elements of its source");
  }

  UBStream(std::vector<std::shared_ptr<Processor>> processorsList, std::shared_ptr<iterators::Iterator<BASE>> sourceData) : dStage_(detail::AnyStage<T, BASE>::of(detail::ProcessorStage<T, BASE>(std::move(processorsList)))), dSourceData_(std::move(sourceData)) {}

  /// Any stream with the same elements and source, whatever its operations are.
  template<typename Other, typename = std::enable_if_t<!std::is_same_v<Other, Stage> && std::is_same_v<Stage, detail::AnyStage<T, BASE>>>>
  UBStream(const UBStream<T, S, BASE, Other> &other) : dStage_(Stage::of(other.dStage_)), dSourceData_(other.dSourceData_), dOtherSources_(other.dOtherSources_) {}

  /**
   * \fn UBStream<T> generate(Function function)
   * \brief Creates a stream of the results of calling a function again and again.
   * The function returns either a T, which makes the stream endless, or a std::optional<T>, which ends the stream when empty.
   * Every use of the stream starts with a new copy of the function, and so with the initial values of what it captured by value.
   * @param function function without arguments, which may be mutable
   * @return new stream
   */
  template<typename Function>
  static UBStream<T> generate(Function function) {
    return UBStream<T>(std::shared_ptr<iterators::Iterator<T>>(std::make_shared<iterators::GeneratorIterator<T, Function>>(std::move(function))));
  }

  /**
   * \fn UBStream<T> range(T first, T last)
   * \brief Creates a stream of the integers from first to the one before last. It is empty if last is not larger than first.
   * @return new stream
   */
  static UBStream<T> range(T first, T last) { return UBStream<T>(std::shared_ptr<iterators::Iterator<T>>(std::make_shared<iterators::RangeIterator<T>>(first, last))); }

  /**
   * \fn UBStream<T> range(T first)
   * \brief Creates a stream of ascending integers. It only ends after the largest one of the type.
   * @return new stream
   */
  static UBStream<T> range(T first) { return UBStream<T>(std::shared_ptr<iterators::Iterator<T>>(std::make_shared<iterators::RangeIterator<T>>(first))); }

  /**
   * \fn UBStream<E, S> map(Fun &&mapper)
   * \brief Returns a stream consisting of the results of applying the given function to the elements of this stream.
   * @tparam Fun It is a type of function which can map elements from one type to another.
   * @param mapper is mapping function an object of Fun to transform element of stream from one type to other
   * @return Stream object with composed mapper function.
   */
  template<typename Mapper, typename E = std::decay_t<std::invoke_result_t<Mapper, T>>>
  auto map(Mapper &&mapper) {
    auto function = detail::hold<const T &>(std::forward<Mapper>(mapper));
    return then<E>([function] {
      return [&mapper = *function](auto &next, auto &&element) {
        return next.accept(E(mapper(std::as_const(element))));
      };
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
    using E = std::decay_t<std::invoke_result_t<Mapper, typename T::value_type>>;
    auto function = detail::hold<const typename T::value_type &>(std::forward<Mapper>(mapper));
    return then<E>([function] {
      return [&mapper = *function](auto &next, auto &&elements) {
        for (const auto &element : elements) {
          if (!next.accept(E(mapper(element)))) {
            return false;
          }
        }
        return true;
      };
    });
  }

  /**
   * \fn UBStream<T, S> filter(std::function<bool(T)> predicate)
   * \brief Selects all elements of this stream which satisfy a predicate.
   * @param predicate stateless predicated which is applied to all elements of stream.
   * @return Stream of filtered elements as per predicate.
   */
  template<typename Predicate>
  auto filter(Predicate &&predicate) {
    auto function = detail::hold<const T &>(std::forward<Predicate>(predicate));
    using Function = std::remove_reference_t<decltype(*function)>;
    return then<T>([function] { return detail::Filtering<Function>{*function}; });
  }

  /**
   * \fn UBStream<T, T, BASE> limit(size_t limit)
   * \brief Returns a stream consisting of the elements of this stream, truncated to be no longer than maxSize in length.
   * @param limit
   * @return the new stream
   */
  auto limit(size_t limit) {
    auto limited = then<T>([limit] {
      return [missing = limit](auto &next, auto &&element) mutable {
        // checked right away, so that no element is read beyond the last one needed
        return next.accept(std::forward<decltype(element)>(element)) && --missing > 0;
      };
    });
    using Limited = decltype(limited.dStage_);
    return with<T>(detail::LimitStage<T, BASE, Limited>{std::move(limited.dStage_), limit == 0}, dOtherSources_);
  }

  /**
   * \fn UBStream<T, T, BASE> skip(size_t skipCount)
   * \brief Returns a stream consisting of the remaining elements of this stream after discarding the first n elements of the stream. If this stream contains fewer than n elements then an empty stream will be returned.
   * @param skipCount
   * @return a new stream
   */
  auto skip(size_t skipCount) {
    return then<T>([skipCount] {
      return [excess = skipCount](auto &next, auto &&element) mutable {
        if (excess > 0) {
          --excess;
          return true;
        }
        return next.accept(std::forward<decltype(element)>(element));
      };
    });
  }

  /**
   * \fn UBStream<T, T, BASE> takeWhile(Predicate &&predicate)
   * \brief Returns the elements before the first one that does not satisfy the predicate, and stops reading there.
   * @param predicate stateless predicate to apply to the elements
   * @return new stream
   */
  template<typename Predicate>
  auto takeWhile(Predicate &&predicate) {
    auto function = detail::hold<const T &>(std::forward<Predicate>(predicate));
    return then<T>([function] {
      return [&predicate = *function](auto &next, auto &&element) {
        return predicate(std::as_const(element)) && next.accept(std::forward<decltype(element)>(element));
      };
    });
  }

  /**
   * \fn UBStream<T, T, BASE> takeUntil(Predicate &&predicate)
   * \brief Returns the elements up to and including the first one that satisfies the predicate, and stops reading there.
   * @param predicate stateless predicate to apply to the elements
   * @return new stream
   */
  template<typename Predicate>
  auto takeUntil(Predicate &&predicate) {
    auto function = detail::hold<const T &>(std::forward<Predicate>(predicate));
    return then<T>([function] {
      return [&predicate = *function](auto &next, auto &&element) {
        const bool isLast = static_cast<bool>(predicate(std::as_const(element)));
        return next.accept(std::forward<decltype(element)>(element)) && !isLast;
      };
    });
  }

  /**
   * \fn UBStream<T, T, BASE> skipWhile(Predicate &&predicate)
   * \brief Returns the first element that does not satisfy the predicate and all elements after it.
   * @param predicate stateless predicate to apply to the elements until it is not satisfied for the first time
   * @return new stream
   */
  template<typename Predicate>
  auto skipWhile(Predicate &&predicate) {
    auto function = detail::hold<const T &>(std::forward<Predicate>(predicate));
    return then<T>([function] {
      return [&predicate = *function, skipping = true](auto &next, auto &&element) mutable {
        skipping = skipping && predicate(std::as_const(element));
        return skipping || next.accept(std::forward<decltype(element)>(element));
      };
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
  auto scan(Result initial, Accumulator &&accumulator) {
    auto function = detail::hold<Result &, const T &>(std::forward<Accumulator>(accumulator));
    return then<Result>([function, initial = std::move(initial)] {
      return [&accumulator = *function, current = initial](auto &next, auto &&element) mutable {
        current = accumulator(current, std::forward<decltype(element)>(element));
        // lent, not copied: operations that keep the result make their own copy
        return next.accept(std::as_const(current));
      };
    });
  }

  /**
   * \fn UBStream<T, T, BASE> distinctUntilChanged()
   * \brief Returns the elements that are not equal to the one right before them, using operator==. Unlike distinct, this keeps the order and only remembers one element.
   * @return new stream
   */
  auto distinctUntilChanged() {
    return then<T>([] {
      return [last = std::optional<T>()](auto &next, auto &&element) mutable {
        if (last.has_value() && *last == element) {
          return true;
        }
        last.emplace(std::forward<decltype(element)>(element));
        return next.accept(std::as_const(*last));
      };
    });
  }

  /**
   * \fn UBStream<T, T, BASE> peek(Consumer &&consumer)
   * \brief Calls a function with every element that passes this point, for example to log it, and returns the same elements.
   * @param consumer function that receives the elements
   * @return stream with the same elements
   */
  template<typename Consumer>
  auto peek(Consumer &&consumer) {
    auto function = detail::hold<const T &>(std::forward<Consumer>(consumer));
    return then<T>([function] {
      return [&consumer = *function](auto &next, auto &&element) {
        consumer(std::as_const(element));
        return next.accept(std::forward<decltype(element)>(element));
      };
    });
  }

  /**
   * \fn UBStream<std::deque<T>, T, BASE> sliding(size_t windowSize)
   * \brief Groups elements in fixed size blocks by passing a "sliding window" over them (as opposed to partitioning them, as is done in grouped.) The "sliding window" step is set to one.
   * @param windowSize number of elements per window, at least 1
   * @return a new stream of containers
   * @throws std::invalid_argument if windowSize is 0
   */
  auto sliding(size_t windowSize) {
    if (windowSize == 0) {
      throw std::invalid_argument("the size of a sliding window must not be 0");
    }
    return then<collection::SDeque<T>>([windowSize] {
      return [windowSize, window = collection::SDeque<T>()](auto &next, auto &&element) mutable {
        window.emplace_back(std::forward<decltype(element)>(element));
        if (window.size() != windowSize) {
          return true;
        }
        // lent, not copied: operations that keep the window make their own copy
        const bool more = next.accept(std::as_const(window));
        window.pop_front();
        return more;
      };
    });
  }

  /**
   * \fn UBStream<std::deque<T>, T, BASE> fixed(size_t windowSize)
   * \brief Groups elements in fixed size blocks by passing a "tumbling window" over them (as opposed to partitioning them, as is done in grouped.) The "tumbling window" step is set to one.
   * @param windowSize number of elements per window, at least 1
   * @return a new stream of containers
   * @throws std::invalid_argument if windowSize is 0
   */
  auto fixed(size_t windowSize) {
    if (windowSize == 0) {
      throw std::invalid_argument("the size of a fixed window must not be 0");
    }
    return then<collection::SDeque<T>>([windowSize] {
      return [windowSize, window = collection::SDeque<T>()](auto &next, auto &&element) mutable {
        window.emplace_back(std::forward<decltype(element)>(element));
        if (window.size() != windowSize) {
          return true;
        }
        // lent, not copied: operations that keep the window make their own copy
        const bool more = next.accept(std::as_const(window));
        window.clear();
        return more;
      };
    });
  }

  /**
   * \fn UBStream<collection::SDeque<T>, T, BASE> buffer(size_t size)
   * \brief Groups elements in blocks of the given size. Unlike fixed, this also returns the elements at the end that do not fill a block.
   * @param size number of elements per block, at least 1
   * @return a new stream of containers
   */
  auto buffer(size_t size) { return buffer(size, size); }

  /**
   * \fn UBStream<collection::SDeque<T>, T, BASE> buffer(size_t size, size_t step)
   * \brief Starts a block of the given size at every step-th element. Blocks overlap if step is smaller than size, and leave out elements if it is larger.
   * Blocks started near the end contain fewer elements.
   * @param size number of elements per block, at least 1
   * @param step distance between the first elements of two blocks, at least 1
   * @return a new stream of containers
   * @throws std::invalid_argument if size or step is 0
   */
  auto buffer(size_t size, size_t step) {
    if (size == 0 || step == 0) {
      throw std::invalid_argument("size and step of a buffer must not be 0");
    }
    return then<collection::SDeque<T>>([size, step] { return Blocks{size, step}; });
  }

  /**
   * \fn UBStream<collection::SDeque<T>, T, BASE> bufferUntil(Predicate &&predicate, bool cutBefore)
   * \brief Groups elements in blocks that end with an element satisfying the predicate. The last block may end without one. There are no empty blocks.
   * @param predicate stateless predicate to apply to the elements
   * @param cutBefore whether elements satisfying the predicate start a block instead
   * @return a new stream of containers
   */
  template<typename Predicate>
  auto bufferUntil(Predicate &&predicate, bool cutBefore = false) {
    auto function = detail::hold<const T &>(std::forward<Predicate>(predicate));
    return then<collection::SDeque<T>>([function, cutBefore] {
      return grouping([&predicate = *function, cutBefore](auto &group, auto &next, auto &&element) {
        const bool isBorder = static_cast<bool>(predicate(std::as_const(element)));
        if (isBorder && cutBefore && !group.pass(next)) {
          return false;
        }
        group.elements.emplace_back(std::forward<decltype(element)>(element));
        return !isBorder || cutBefore || group.pass(next);
      });
    });
  }

  /**
   * \fn UBStream<collection::SDeque<T>, T, BASE> bufferWhile(Predicate &&predicate)
   * \brief Groups neighbouring elements that satisfy the predicate. The others separate the blocks and are left out. There are no empty blocks.
   * @param predicate stateless predicate to apply to the elements
   * @return a new stream of containers
   */
  template<typename Predicate>
  auto bufferWhile(Predicate &&predicate) {
    auto function = detail::hold<const T &>(std::forward<Predicate>(predicate));
    return then<collection::SDeque<T>>([function] {
      return grouping([&predicate = *function](auto &group, auto &next, auto &&element) {
        if (!predicate(std::as_const(element))) {
          return group.pass(next);
        }
        group.elements.emplace_back(std::forward<decltype(element)>(element));
        return true;
      });
    });
  }

  /**
   * \fn UBStream<std::pair<size_t, T>, T, BASE> index()
   * \brief Numbers the elements, starting with 0.
   * @return stream of pairs of the number and the element
   */
  auto index() {
    return then<std::pair<size_t, T>>([] {
      return [position = size_t{0}](auto &next, auto &&element) mutable {
        return next.accept(std::pair<size_t, T>(position++, std::forward<decltype(element)>(element)));
      };
    });
  }

  /**
   * \fn UBStream<T, T, BASE> defaultIfEmpty(T value)
   * \brief Returns the same elements, or a single value if there are none.
   * @param value the element of the new stream if this one is empty
   * @return new stream
   */
  auto defaultIfEmpty(T value) {
    return then<T>([value = std::move(value)] { return Default{value}; });
  }

  /**
   * \fn UBStream<T, T, BASE> concatWith(UBStream<T, S2, BASE2, Stage2> other)
   * \brief Returns the elements of this stream, followed by those of the other one, which is not read before this one has ended.
   * @param other stream with elements of the same type. It may be this stream or use the same source, if that can be read more than once.
   * @return new stream
   */
  template<typename S2, typename BASE2, typename Stage2>
  auto concatWith(UBStream<T, S2, BASE2, Stage2> other) {
    auto sources = usedSourcesWith(other);
    using Other = detail::Part<Stage2, BASE2>;
    return with<T>(detail::ConcatStage<T, BASE, Stage, Other>(dStage_, Other{std::move(other.dStage_), std::move(other.dSourceData_)}, false), std::move(sources));
  }

  /**
   * \fn UBStream<T, T, BASE> startWith(UBStream<T, S2, BASE2, Stage2> other)
   * \brief Returns the elements of the other stream, followed by those of this one, which is not read before the other one has ended.
   * @param other stream with elements of the same type. It may be this stream or use the same source, if that can be read more than once.
   * @return new stream
   */
  template<typename S2, typename BASE2, typename Stage2>
  auto startWith(UBStream<T, S2, BASE2, Stage2> other) {
    auto sources = usedSourcesWith(other);
    using Other = detail::Part<Stage2, BASE2>;
    return with<T>(detail::ConcatStage<T, BASE, Stage, Other>(dStage_, Other{std::move(other.dStage_), std::move(other.dSourceData_)}, true), std::move(sources));
  }

  /**
   * \fn UBStream<T, T, BASE> startWith(Values &&...values)
   * \brief Returns the given values, followed by the elements of this stream.
   * @param values one or more values
   * @return new stream
   */
  template<typename... Values, typename = std::enable_if_t<(sizeof...(Values) > 0) && (std::is_convertible_v<Values, T> && ...)>>
  auto startWith(Values &&...values) {
    std::vector<T> elements;
    (elements.emplace_back(static_cast<T>(std::forward<Values>(values))), ...);
    return startWith(UBStream<T>(std::shared_ptr<iterators::Iterator<T>>(std::make_shared<iterators::ListIteratorView<std::vector<T>>>(std::move(elements)))));
  }

  /**
   * \fn UBStream<std::pair<T, U>, T, BASE> zipWith(UBStream<U, S2, BASE2, Stage2> other)
   * \brief Pairs the first elements of both streams, then the second ones, and so on. Ends with the shorter stream.
   * @param other stream to take the second element of each pair from
   * @return stream of pairs
   * @throws std::invalid_argument if both streams read the same source, and that cannot be read at two positions at the same time
   */
  template<typename U, typename S2, typename BASE2, typename Stage2>
  auto zipWith(UBStream<U, S2, BASE2, Stage2> other) {
    return zipWith(std::move(other), [](const T &first, const U &second) { return std::pair<T, U>(first, second); });
  }

  /**
   * \fn UBStream<E, T, BASE> zipWith(UBStream<U, S2, BASE2, Stage2> other, Combiner &&combiner)
   * \brief Combines the first elements of both streams, then the second ones, and so on. Ends with the shorter stream.
   * For every result one element of this stream is read, then one of the other. If the other one is shorter, one more element of this stream is read.
   * The other stream must not be made of processors: using the result throws std::logic_error then.
   * @param other stream to take the second argument of the function from
   * @param combiner function combining an element of this stream with one of the other
   * @return stream of the results
   * @throws std::invalid_argument if both streams read the same source, and that cannot be read at two positions at the same time
   */
  template<typename U, typename S2, typename BASE2, typename Stage2, typename Combiner, typename E = std::decay_t<std::invoke_result_t<Combiner &, const T &, const U &>>>
  auto zipWith(UBStream<U, S2, BASE2, Stage2> other, Combiner &&combiner) {
    for (const auto &mine : usedSources()) {
      for (const auto &theirs : other.usedSources()) {
        if (mine.source == theirs.source && !mine.isRestartable()) {
          throw std::invalid_argument("zipWith needs two streams with different sources, or a source that several iterators can read");
        }
      }
    }
    auto sources = usedSourcesWith(other);
    using Other = detail::Part<Stage2, BASE2>;
    return with<E>(detail::ZipStage<T, U, E, BASE, Stage, Other, std::decay_t<Combiner>>(dStage_, Other{std::move(other.dStage_), std::move(other.dSourceData_)}, std::forward<Combiner>(combiner)), std::move(sources));
  }

  /**
   * \fn UBStream<T, T, BASE> repeat()
   * \brief Returns the elements of this stream again and again, which requires a source that can be read more than once. Only ends if this stream is empty, or an operation such as limit needs no more elements.
   * @return new stream
   */
  auto repeat() { return with<T>(detail::RepeatStage<T, BASE, Stage>(dStage_, std::nullopt), dOtherSources_); }

  /**
   * \fn UBStream<T, T, BASE> repeat(size_t times)
   * \brief Returns the elements of this stream, and then repeats them the given number of times, which requires a source that can be read more than once.
   * @param times number of repetitions after the first time, so 1 returns every element twice
   * @return new stream
   */
  auto repeat(size_t times) { return with<T>(detail::RepeatStage<T, BASE, Stage>(dStage_, times), dOtherSources_); }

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
    const auto makeFunction = [&](bool &found) {
      return [&](auto &&element) {
        found = static_cast<bool>(predicate(std::as_const(element)));
        return !found;
      };
    };
    return fold([] { return false; }, makeFunction);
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
    const auto makeFunction = [](std::optional<T> &result) {
      return [&](auto &&element) {
        result.emplace(std::forward<decltype(element)>(element));
        return true;
      };
    };
    return fold([] { return std::optional<T>(); }, makeFunction);
  }

  /**
   * \fn std::optional<T> find(std::function<bool(T)> predicate)
   * \brief Finds the first element of the sequence satisfying a predicate, if any.
   * @param predicate stateless predicate to apply to elements of this stream
   * @return an Optional describing the first element of this stream which matches with this predicate, or an empty Optional if the stream is empty
   */
  template<typename Predicate>
  std::optional<T> find(Predicate &&predicate) {
    const auto makeFunction = [&](std::optional<T> &result) {
      return [&](auto &&element) {
        if (predicate(std::as_const(element))) {
          result.emplace(std::forward<decltype(element)>(element));
        }
        return !result.has_value();
      };
    };
    return fold([] { return std::optional<T>(); }, makeFunction);
  }

  /**
   * \fn std::optional<T> max()
   * \brief Max of all the elements in this stream.
   * @return Optionally max element if the stream is non empty else empty optional.
   */
  std::optional<T> max() {
    if constexpr (std::is_integral_v<T> && !std::is_same_v<T, bool>) {
      return best(std::numeric_limits<T>::lowest(), [](const T &candidate, const T &current) { return current < candidate; });
    } else {
      std::optional<T> result;
      dSourceData_->reset();
      dStage_.run(*dSourceData_, [&](auto &&element) {
        if (!result.has_value() || *result < element) {
          result.emplace(std::forward<decltype(element)>(element));
        }
        return true;
      });
      return result;
    }
  }

  /**
   * \fn std::optional<T> min()
   * \brief Min of all the elements in this stream.
   * @return Optionally min element if the stream is non empty else empty optional.
   */
  std::optional<T> min() {
    if constexpr (std::is_integral_v<T> && !std::is_same_v<T, bool>) {
      return best(std::numeric_limits<T>::max(), [](const T &candidate, const T &current) { return candidate < current; });
    } else {
      std::optional<T> result;
      dSourceData_->reset();
      dStage_.run(*dSourceData_, [&](auto &&element) {
        if (!result.has_value() || element < *result) {
          result.emplace(std::forward<decltype(element)>(element));
        }
        return true;
      });
      return result;
    }
  }

  /**
   * \fn void forEach(Consumer &&consumer)
   * \brief Performs an action for each element of this stream.This is a terminal operation.
   * @tparam Consumer
   * @param consumer
   */
  template<typename Consumer>
  void forEach(Consumer &&consumer) {
    dSourceData_->reset();
    dStage_.run(*dSourceData_, [&](auto &&element) {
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
    const auto makeFunction = [](size_t &result) {
      return detail::ReductionFunction{[&result](const T &, bool matches) { result += matches ? 1 : 0; }};
    };
    return fold([] { return size_t{0}; }, makeFunction);
  }

  /**
   * \fn T sum()
   * \brief Sum of all the elements in this stream. This only returns if the stream ends. The sum has the type of the
   * elements, so a sum of many or large integers can overflow. Collectors::summingLong adds them up as a wider type.
   * @return sum, or T{} if the stream is empty
   */
  T sum() {
    if constexpr (std::is_integral_v<T>) {
      const auto makeFunction = [](T &result) {
        return detail::ReductionFunction{[&result](const T &element, bool matches) { result = static_cast<T>(result + (matches ? element : T{})); }};
      };
      return fold([] { return T{}; }, makeFunction);
    } else {
      return reduce(T{}, [](const auto &x_1, const auto &y_1) { return x_1 + y_1; });
    }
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
    const auto makeFunction = [&](T &output) {
      return [&](auto &&element) {
        output = binaryAccumulator(output, std::forward<decltype(element)>(element));
        return true;
      };
    };
    return fold([&] { return T(std::move(identity)); }, makeFunction);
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
  std::set<T> toSet() {
    if constexpr (detail::IsSortable<T>::value) {
      using Values = detail::SortedValues<T>;
      const auto makeFunction = [](Values &values) {
        return [&](auto &&element) {
          values.add(std::forward<decltype(element)>(element));
          return true;
        };
      };
      const auto finish = [](Values &values) {
        auto &sorted = values.values();
        return std::set<T>(std::make_move_iterator(sorted.begin()), std::make_move_iterator(sorted.end()));
      };
      return fold([] { return Values(); }, makeFunction, finish);
    } else {
      return toUnique<std::set<T>>();
    }
  }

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
    if constexpr (detail::IsCounting<Accumulator>::value) {
      size_t result = count();
      return collector.finisher()(result);
    } else {
      const auto makeFunction = [accumulate = collector.accumulator()](auto &container) {
        return [&](auto &&element) {
          accumulate(container, element);
          return true;
        };
      };
      return fold(collector.supplier(), makeFunction, collector.finisher());
    }
  }

 private:
  template<typename, typename, typename, typename>
  friend struct UBStream;

  /// Operation of buffer.
  struct Blocks {
    Blocks(size_t size, size_t step) : dSize_(size), dStep_(step) {}

    template<typename NextBlock, typename Element>
    bool operator()(NextBlock &next, Element &&element) {
      if (dGap_ > 0) {
        --dGap_;
        return true;
      }
      dBlock_.emplace_back(std::forward<Element>(element));
      return dBlock_.size() < dSize_ || pass(next);
    }

    template<typename Next>
    void finish(Next &next) {
      while (!dBlock_.empty() && pass(next)) {}
    }

   private:
    template<typename NextBlock>
    bool pass(NextBlock &next) {
      // lent, not copied: operations that keep the block make their own copy
      const bool more = next.accept(std::as_const(dBlock_));
      dBlock_.erase(dBlock_.begin(), std::next(dBlock_.begin(), std::min(dStep_, dBlock_.size())));
      dGap_ = dStep_ > dSize_ ? dStep_ - dSize_ : 0;
      return more;
    }

    size_t dSize_;
    size_t dStep_;
    size_t dGap_ = 0;// elements to leave out before the next block
    collection::SDeque<T> dBlock_;
  };

  /// Operation of bufferUntil and bufferWhile.
  template<typename Function>
  struct Group {
    explicit Group(Function function) : dFunction_(std::move(function)) {}

    template<typename NextGroup, typename Element>
    bool operator()(NextGroup &next, Element &&element) { return dFunction_(*this, next, std::forward<Element>(element)); }

    template<typename Next>
    void finish(Next &next) { pass(next); }

    template<typename NextGroup>
    bool pass(NextGroup &next) {
      if (elements.empty()) {
        return true;
      }
      // lent, not copied: operations that keep the group make their own copy
      const bool more = next.accept(std::as_const(elements));
      elements.clear();
      return more;
    }

    collection::SDeque<T> elements;

   private:
    Function dFunction_;
  };

  template<typename Function>
  static Group<Function> grouping(Function function) { return Group<Function>(std::move(function)); }

  /// Operation of defaultIfEmpty.
  struct Default {
    explicit Default(const T &value) : dValue_(value) {}

    template<typename Next, typename Element>
    bool operator()(Next &next, Element &&element) {
      dIsEmpty_ = false;
      return next.accept(std::forward<Element>(element));
    }

    template<typename Next>
    void finish(Next &next) {
      if (dIsEmpty_) {
        next.accept(std::as_const(dValue_));
      }
    }

   private:
    const T &dValue_;
    bool dIsEmpty_ = true;
  };

  UBStream(std::shared_ptr<iterators::Iterator<BASE>> source, Stage stage, std::vector<detail::UsedSource> otherSources)
      : dStage_(std::move(stage)), dSourceData_(std::move(source)), dOtherSources_(std::move(otherSources)) {}

  /// Stream with the same source and other operations.
  template<typename E, typename NextStage>
  UBStream<E, T, BASE, NextStage> with(NextStage stage, std::vector<detail::UsedSource> otherSources) const {
    return UBStream<E, T, BASE, NextStage>(dSourceData_, std::move(stage), std::move(otherSources));
  }

  /// Stream that passes the elements of this one through an operation, see OperationStage.
  template<typename E, typename MakeOperation>
  auto then(MakeOperation makeOperation) const {
    return with<E>(detail::OperationStage<T, E, BASE, Stage, MakeOperation>(dStage_, std::move(makeOperation)), dOtherSources_);
  }

  /**
   * Pass all elements to a function that changes a state.
   * Every kind of source gets a state of its own. If they shared one, virtual functions of some sources could access it. So
   * compilers would have to keep it in memory for all of them, which makes a sum after a filter much slower.
   * @param makeState returns the initial state, called once
   * @param makeFunction returns the function for a state. That is called with an element, and returns false to stop
   * @param finish returns the result for the last state
   */
  template<typename MakeState, typename MakeFunction, typename Finish>
  auto fold(const MakeState &makeState, const MakeFunction &makeFunction, const Finish &finish) const {
    dSourceData_->reset();
    const auto read = [&](auto &source) {
      auto state = makeState();
      auto function = makeFunction(state);
      dStage_.run(source, function);
      return finish(state);
    };
    if constexpr (detail::ReadsOnlySource<Stage>::value) {
      if (dStage_.isKnown()) {
        if (const auto [first, count] = dSourceData_->remainingSpan(); first != nullptr) {
          const detail::Elements<BASE> elements{first, count};
          return read(elements);
        }
        if constexpr (std::is_integral_v<BASE> && !std::is_same_v<BASE, bool>) {
          if (auto *range = dynamic_cast<iterators::RangeIterator<BASE> *>(dSourceData_.get())) {
            return read(*range);
          }
        }
      }
      const detail::OtherSource<BASE> other{*dSourceData_};
      return read(other);
    } else {
      return read(*dSourceData_);
    }
  }

  template<typename MakeState, typename MakeFunction>
  auto fold(const MakeState &makeState, const MakeFunction &makeFunction) const {
    return fold(makeState, makeFunction, [](auto &state) { return std::move(state); });
  }

  /**
   * Largest or smallest integer. Compilers can handle several elements at once, as there is no branch.
   * @param worst the integer that no other one is worse than, which replaces elements that do not match a filter
   */
  template<typename Better>
  std::optional<T> best(T worst, const Better &isBetter) const {
    struct Best {
      T value;
      bool isEmpty;
    };
    const auto makeFunction = [&](Best &result) {
      return detail::ReductionFunction{[&result, worst, isBetter](const T &element, bool matches) {
        // the same as matches ? element : worst, for which GCC uses a branch
        using Bits = std::make_unsigned_t<T>;
        const auto mask = static_cast<Bits>(Bits{0} - static_cast<Bits>(matches));
        const T candidate = static_cast<T>((static_cast<Bits>(element) & mask) | (static_cast<Bits>(worst) & static_cast<Bits>(~mask)));
        result.value = isBetter(candidate, result.value) ? candidate : result.value;
        result.isEmpty = result.isEmpty && !matches;
      }};
    };
    const auto finish = [](const Best &result) { return result.isEmpty ? std::optional<T>() : std::optional<T>(result.value); };
    return fold([&] { return Best{worst, true}; }, makeFunction, finish);
  }

  /// Everything that has to be read to get the elements of this stream.
  std::vector<detail::UsedSource> usedSources() const {
    auto result = dOtherSources_;
    result.push_back({dSourceData_.get(), [source = dSourceData_] { return source->restarted() != nullptr; }});
    return result;
  }

  /// The sources of this and another stream, except the one of this stream itself.
  template<typename Other>
  std::vector<detail::UsedSource> usedSourcesWith(const Other &other) const {
    auto result = dOtherSources_;
    const auto others = other.usedSources();
    result.insert(result.end(), others.begin(), others.end());
    return result;
  }

  template<typename Container>
  Container toSequence() {
    if constexpr (std::is_same_v<Container, std::vector<T>> && detail::EndsWithFilter<Stage>::value && detail::FilteredElements<T>::IsSupported::value) {
      using Result = detail::FilteredElements<T>;
      const auto makeFunction = [](Result &result) {
        return detail::ReductionFunction{[&result](const T &element, bool matches) { result.add(element, matches); }};
      };
      return fold([] { return Result(); }, makeFunction, [](Result &result) { return result.release(); });
    } else {
      // Without fold(), as compilers generate slower code for it here.
      Container result;
      dSourceData_->reset();
      dStage_.run(*dSourceData_, [&](auto &&element) {
        result.emplace_back(std::forward<decltype(element)>(element));
        return true;
      });
      return result;
    }
  }

  template<typename Container>
  Container toUnique() {
    const auto makeFunction = [](Container &result) {
      return [&](auto &&element) {
        result.insert(std::forward<decltype(element)>(element));
        return true;
      };
    };
    return fold([] { return Container(); }, makeFunction);
  }

  Stage dStage_;
  std::shared_ptr<iterators::Iterator<BASE>> dSourceData_;
  std::vector<detail::UsedSource> dOtherSources_;// of streams that were combined with this one
};
}// namespace aalbatross::utils::streams

#endif//INCLUDED_STREAMS4CPP_UB_STREAM_H_
