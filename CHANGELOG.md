# Changelog

What to know before you update. The [releases](https://github.com/aalbatross/streams4cpp/releases) have more details and
measurements.

## 0.2.6 - 2027-01-01

**Changed**

- In a parallel stream, the functions given to `sorted` and `groupedBy` are called from several threads at the same time, so they
  must not modify shared data.
- The `supplier()` of `Collectors::toSet` returns another type for integers and strings. This only affects code that calls it
  directly.

**Faster**

- `sorted`, `groupedBy`, `toSet()` and `toUnorderedSet()` use several threads in a parallel stream. So does `distinct` with
  integers and strings.
- Several threads combine the results of `Collectors::groupingBy` if there are many groups.
- Sets and `distinct` of integers and strings are sorted instead of searched, which is up to ten times faster, also without
  `parallel()`.
- Several `map`s in a row, and `map` before `filter`, no longer store the results in between if they are numbers.
- Sums and other results of a `UBStream` after `filter`, `limit` or `takeWhile` are up to 15 times faster if the source is a
  vector, an array or a `range`.
- `toVector()` of a `UBStream` right after `filter` is up to 7 times faster for shuffled numbers.
- Sets of integers with few distinct values are collected about 20 times faster if the numbers are shuffled, also by `UBStream`.
- `max()` and `min()` of integers in a `UBStream` after `filter` are 3 to 7 times faster for shuffled numbers.

**Fixed**

- The sum of a slow `map` with floating point numbers was up to three times slower with Clang on x86 since 0.2.4.

## 0.2.5 - 2027-01-01

**Changed**

- `sliding(0)` and `fixed(0)` of `UBStream` throw `std::invalid_argument`, as `buffer(0)` does. Before, they returned nothing,
  and kept all elements in memory. The same goes for `SlidingWindowProcessor` and `FixedWindowProcessor`.

**New**

- `sorted()` without a function sorts in ascending order.

**Faster**

- `sorted` calls the function directly, without `std::function`.

## 0.2.4 - 2026-12-31

**This can change your results**

- `Collectors::toMap` with a merge function only merges the values of your elements. Before, it started from a default value,
  such as 0 or an empty string. Joined texts no longer start with a separator, and keeping the smallest value or multiplying
  values now works. Adding numbers gives the same result as before.

**Faster**

- `count`, `sum` and `range`, most of all with `UBStream`.

**Fixed**

- `view()` was empty if the stream had been used before.
- `SMap` with its own order, `Iterator::forEachRemaining`, functions returning references in several operations, and streams
  made from iterators stored in variables did not compile.

## 0.2.3 - 2026-12-31

**New**

- The library can be added with `FetchContent` or CPM.cmake, without conan.

**Fixed**

- `ub_stream.h`, `utils.h` and the CMake target did not work outside of this repository.

## 0.2.2 - 2026-12-30

**You may need to change your code**

- Different chains have different types. To assign another chain to a variable, name the type `streams::Stream<int>` instead of
  using `auto`. See "Storing a chain" in the [user guide](doc/UserGuide.md).

**Faster**

- The compiler sees a whole chain and can optimize it as one.

## 0.2.1 - 2026-12-30

**New**

- `takeWhile`, `takeUntil`, `skipWhile`, `concatWith`, `startWith`, `zipWith`, `scan`, `distinctUntilChanged`, `index`,
  `repeat`, `defaultIfEmpty`, `peek`, `generate` and `range`.
- `buffer`, `bufferUntil`, `bufferWhile`, `count`, `sum`, `reduce` and more collections for `UBStream`.
- `parallel(pool)` uses your own thread pool.

**Fixed**

- Busy thread pools kept entries of finished streams without limit.

## 0.2.0 - 2026-12-30

**This can change your results**

- `Collectors::reducing` applies the initial value once, in front of the other elements. This matters only for functions such
  as subtraction, where the order of steps changes the result.

**New**

- `parallel()` runs a stream on several threads. Programs may have to be linked with the thread library.
- A `Collector` can have a fourth function that combines two partial results.

## 0.1.0 - 2026-12-30

**You may need to change your code**

- Collectors receive `const` elements.
- `Stream` works in chunks, so side effects in `map` or `filter` can happen in another order, or not for every element.

**Faster**

- Streams and collectors, up to 76 times.

**Fixed**

- Several collectors, and copies of `Stream::View` and `ListIteratorView`, could use memory that was already freed.
- `UBStream::limit` never returned on an endless source.
