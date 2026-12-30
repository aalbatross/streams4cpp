#ifndef INCLUDED_STREAMS4CPP_COLLECTOR_H_
#define INCLUDED_STREAMS4CPP_COLLECTOR_H_
#include <functional>
#include <iterator>
#include <type_traits>
#include <utility>
#include <vector>

namespace aalbatross::utils::streams {
/**
 * \class CombiningAccumulator
 * \brief Accumulator of a collector that can also combine two result containers, which lets parallel streams fill several of them at the same time.
 * Created by passing a fourth function to the constructor of Collector.
 */
template<typename Accumulator, typename Combiner>
class CombiningAccumulator {
 public:
  CombiningAccumulator(Accumulator accumulator, Combiner combiner) : dAccumulator_(std::move(accumulator)), dCombiner_(std::move(combiner)) {}

  template<typename State, typename Element>
  auto operator()(State &state, Element &&element) const -> decltype(std::declval<const Accumulator &>()(state, std::forward<Element>(element))) {
    return dAccumulator_(state, std::forward<Element>(element));
  }

  /// Add the content of later, which may be moved from, to state. Its elements come after those in state.
  template<typename State>
  void combine(State &state, State &&later) const {
    dCombiner_(state, std::move(later));
  }

 private:
  Accumulator dAccumulator_;
  Combiner dCombiner_;
};

/// Whether a collector with this accumulator can combine result containers.
template<typename Accumulator>
struct IsCombining : std::false_type {};
template<typename Accumulator, typename Combiner>
struct IsCombining<CombiningAccumulator<Accumulator, Combiner>> : std::true_type {};

namespace detail {
/// Move the elements to the end of result.
template<typename T>
void append(std::vector<T> &result, std::vector<T> &elements) {
  if (result.capacity() == 0) {
    result.swap(elements);
  } else if constexpr (std::is_trivially_copyable_v<T> && std::is_copy_assignable_v<T>) {
    result.insert(result.end(), elements.begin(), elements.end());
  } else {
    for (auto &&element : elements) {
      result.emplace_back(std::move(element));
    }
  }
}
}// namespace detail

/**
 * \class Collector
 * \brief A mutable reduction operation that accumulates input elements into a mutable result container, optionally transforming the accumulated result into a final representation after all input elements have been processed.
 * A Collector is specified by three functions that work together to accumulate entries into a mutable result container, and optionally perform a final transform on the result. They are:
 *
 * creation of a new result container (supplier())
 * incorporating a new data element into a result container (accumulator())
 * performing an optional final transform on the container (finisher())
 *
 * A fourth function, void(State &state, State &&later), is optional. It adds a result container to one holding the elements
 * before it. With it, parallel streams fill several containers at the same time, calling the supplier and accumulator from several threads.
 * The supplier must then return an empty container, as it is called more than once.
 *
 * @tparam Supplier Function for creation of a new result container
 * @tparam Accumulator Function for accumulating a new data element into a result container
 * @tparam Finisher Function performing an optional final transform on the container
 */
template<typename Supplier, typename Accumulator, typename Finisher>
class Collector {
 private:
  Supplier dSupplier_;
  Accumulator dAccumulator_;
  Finisher dFinisher_;

 public:
  ~Collector() = default;

  explicit Collector(Supplier &&supplier, Accumulator &&accumulator, Finisher &&finisher) : dSupplier_(supplier), dAccumulator_(accumulator), dFinisher_(finisher) {}

  template<typename Accumulate, typename Combiner>
  explicit Collector(Supplier &&supplier, Accumulate &&accumulator, Finisher &&finisher, Combiner &&combiner)
      : dSupplier_(std::move(supplier)), dAccumulator_(std::forward<Accumulate>(accumulator), std::forward<Combiner>(combiner)), dFinisher_(std::move(finisher)) {}

  Collector(const Collector &) = default;
  Collector(Collector &&) noexcept = default;

  Collector &operator=(const Collector &) = default;
  Collector &operator=(Collector &&) noexcept = default;

  Supplier supplier() const { return dSupplier_; }
  Finisher finisher() const { return dFinisher_; };
  Accumulator accumulator() const { return dAccumulator_; };

  template<typename T>
  auto apply(std::vector<T> &input) const {
    return apply(input.begin(), input.end());
  }

  template<typename Iter>
  auto apply(Iter begin, Iter end) const {
    auto container = dSupplier_();
    for (; begin != end; ++begin) {
      dAccumulator_(container, *begin);
    }
    return dFinisher_(container);
  }
};

template<typename Supplier, typename Accumulator, typename Finisher, typename Combiner>
Collector(Supplier, Accumulator, Finisher, Combiner) -> Collector<Supplier, CombiningAccumulator<Accumulator, Combiner>, Finisher>;
}// namespace aalbatross::utils::streams
#endif