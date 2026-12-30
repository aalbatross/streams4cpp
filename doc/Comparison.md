# Comparison With Loops and C++ Ranges
The same task can be written as a `for` loop, with C++20 ranges or with streams4cpp. This page compares their speed,
their correctness pitfalls and when to choose which.

```cpp
// for loop
size_t sum = 0;
for (size_t element : data) {
  const size_t tripled = element * 3;
  if (tripled % 2 == 0) {
    sum += tripled + 1;
  }
}

// C++20 ranges
size_t sum = 0;
for (size_t element : data | std::views::transform(triple) | std::views::filter(isEven) | std::views::transform(increment)) {
  sum += element;
}

// streams4cpp
size_t sum = Stream<size_t>(data.begin(), data.end()).map(triple).filter(isEven).map(increment).sum();
```

## In Short

| Choose | When |
|---|---|
| `for` loop | Speed of simple arithmetic matters most, inputs are tiny, or the logic does not split into steps |
| C++20 ranges | You want composable steps without a dependency, and mostly transform, filter and take, or can use C++23 |
| streams4cpp | You need grouping, partitioning, joining, windows or running results, are limited to C++17, or want pipelines with a simple type |

## Benchmarks
CPU time, as the median of 5 runs, on an Apple M4 Pro with Apple clang 21 and a Release build. The fastest versions
(within 5%) are in bold. The source is [benchmark_comparison.b.cpp](https://github.com/aalbatross/streams4cpp/blob/main/benchmark/benchmark_comparison.b.cpp). Other
compilers and standard libraries can rank these differently.

### 1 Million Elements, in Milliseconds

| Task | `for` loop | C++20 ranges | streams4cpp |
|---|---:|---:|---:|
| `map`, `filter`, `map`, sum | **0.21** | 2.47 | 0.57 |
| `map`, `filter`, collect into a vector | 2.71 | 2.61 | **0.61** |
| `filter`, count | **0.09** | **0.09** | 0.35 |
| Largest element | **0.12** | **0.12** | 0.21 |
| Convert to string, `filter`, join | **7.99** | 12.43 | 11.96 |
| Average per key, 10 keys | 1.95 | n/a | **1.54** |
| Average per key, 1M unique keys | 144.82 | n/a | **27.00** |
| Sum of every 10 neighbours (`UBStream`) | **2.01** | n/a | 6.04 |

C++20 ranges have no counterpart for grouping and sliding windows, so those have no result.

- **Loops win simple arithmetic.** The compiler sees the whole loop at once and vectorizes it. streams4cpp has to call
  each operation through a function pointer, which it does once per chunk of elements, and copies the elements into
  that chunk.
- **streams4cpp wins when filtering unpredictable data into a vector.** It filters numbers without branches, while the
  loop and the ranges depend on the CPU guessing which elements match. A loop written the same way would be as fast
  or faster.
- **streams4cpp wins grouping by many keys** because it accumulates in a more compact hash table than
  `std::unordered_map`. The loop is the straightforward version, and reserving space or using another hash table would
  speed it up.
- **`UBStream` handles one element at a time**, as it is meant for sources without an end. For data in memory, a loop
  is faster.

### Limiting, Combining and Grouping 1 Million Elements, in Milliseconds

| Task | `for` loop | C++20 ranges | streams4cpp |
|---|---:|---:|---:|
| `takeWhile`, sum | 0.25 | **0.23** | 0.29 |
| `skipWhile`, sum | **0.07** | **0.07** | 0.16 |
| `scan`: running totals into a vector | 1.84 | n/a | **1.57** |
| `distinctUntilChanged` into a vector | **2.60** | 2.77 | 3.43 |
| `concatWith`, `map`, sum | **0.17** | 0.49 | 0.28 |
| `zipWith`: multiply two sequences, sum | **0.09** | n/a | 0.26 |
| `index`: multiply by the position, sum | **0.18** | n/a | 1.95 |
| `range`, `map`, `filter`, sum | **0.12** | 0.61 | 0.48 |
| `generate` pseudo random numbers, sum | **0.92** | n/a | 1.05 |
| `buffer`: sum of every 10 elements (`UBStream`) | **0.24** | n/a | 2.80 |
| `bufferUntil`: sum of groups of varying size (`UBStream`) | **0.83** | n/a | 2.71 |

C++20 has no view for the tasks without a result, see [below](#what-ranges-offer) for later standards. Repeated neighbours
were left out with the algorithm `std::ranges::unique_copy`, and the two sequences joined as an array of two `std::span`s.

- **Loops win most of these tasks**, as they are simple arithmetic again. The operations are about convenience: they save
  indexes, flags and special cases for the last group, not time.
- **`index` and the buffers cost the most** compared with a loop. `index` creates a pair for every element, and `buffer` and
  `bufferUntil` collect the elements of every group, while the loop only keeps a sum.
- **`scan`, `generate` and `takeWhile` come close to a loop** or are faster on the Mac, but not with GCC on the Xeon.
- `range` is faster than `std::views::iota` on the Mac, and slower on the Xeon.

### 10 Elements, in Nanoseconds

| Task | `for` loop | C++20 ranges | streams4cpp |
|---|---:|---:|---:|
| `map`, `filter`, `map`, sum | **3** | 4 | 159 |
| `map`, `filter`, collect into a vector | **48** | 54 | 89 |

Building a stream allocates memory, which costs far more than processing a few elements. Avoid creating streams for
tiny inputs in hot code.

### On Linux With GCC
An Intel Xeon Platinum 8173M with Ubuntu 26.04 and GCC 15.2, as the median of 3 runs. Most conclusions are the same.
The exception is joining strings, where streams4cpp is slower than the ranges instead of about equal.

1 million elements, in milliseconds:

| Task | `for` loop | C++20 ranges | streams4cpp |
|---|---:|---:|---:|
| `map`, `filter`, `map`, sum | **1.23** | 4.77 | 2.05 |
| `map`, `filter`, collect into a vector | 4.57 | 4.95 | **2.15** |
| `filter`, count | **0.52** | **0.53** | 1.32 |
| Largest element | **0.62** | **0.62** | 0.98 |
| Convert to string, `filter`, join | **14.39** | 21.57 | 26.21 |
| Average per key, 10 keys | 9.22 | n/a | **3.11** |
| Average per key, 1M unique keys | 459.42 | n/a | **117.20** |
| Sum of every 10 neighbours (`UBStream`) | **3.17** | n/a | 12.84 |

Limiting, combining and grouping 1 million elements, in milliseconds:

| Task | `for` loop | C++20 ranges | streams4cpp |
|---|---:|---:|---:|
| `takeWhile`, sum | **0.50** | 0.62 | 1.14 |
| `skipWhile`, sum | **0.35** | **0.35** | 0.77 |
| `scan`: running totals into a vector | **1.63** | n/a | 3.54 |
| `distinctUntilChanged` into a vector | 5.98 | **5.36** | 6.64 |
| `concatWith`, `map`, sum | **0.56** | 0.93 | 1.22 |
| `zipWith`: multiply two sequences, sum | **0.38** | n/a | 1.13 |
| `index`: multiply by the position, sum | **0.53** | n/a | 3.40 |
| `range`, `map`, `filter`, sum | **1.24** | **1.24** | 2.01 |
| `generate` pseudo random numbers, sum | **1.23** | n/a | 2.62 |
| `buffer`: sum of every 10 elements (`UBStream`) | **0.56** | n/a | 7.46 |
| `bufferUntil`: sum of groups of varying size (`UBStream`) | **2.23** | n/a | 9.25 |

10 elements, in nanoseconds:

| Task | `for` loop | C++20 ranges | streams4cpp |
|---|---:|---:|---:|
| `map`, `filter`, `map`, sum | **7** | 12 | 302 |
| `map`, `filter`, collect into a vector | **74** | **77** | 189 |

<a name="what-ranges-offer"></a>

## What Ranges Offer
Which standard has a view for the operations of streams4cpp:

| Operation | C++ ranges | Library of Apple clang 21 | Library of GCC 15 |
|---|---|---|---|
| `takeWhile`, `skipWhile` | C++20: `take_while`, `drop_while` | Yes | Yes |
| `range` | C++20: `iota` | Yes | Yes |
| `zipWith` | C++23: `zip`, `zip_transform` | Yes | Yes |
| `repeat` | C++23: `repeat` for a single value, together with `join` for a sequence | Yes | Yes |
| `bufferUntil`, `bufferWhile`, `distinctUntilChanged` | C++23: `chunk_by` for groups of neighbours that belong together, no direct counterpart | Yes | Yes |
| `index` | C++23: `enumerate` | No | Yes |
| `fixed`, `buffer(size)` | C++23: `chunk` | No | Yes |
| `sliding` | C++23: `slide` | No | Yes |
| `generate` | C++23: `std::generator`, a coroutine | No | Yes |
| `concatWith`, `startWith` | C++26: `concat` | No | Yes |
| `scan` | No view, only algorithms such as `std::inclusive_scan` | n/a | n/a |
| `defaultIfEmpty`, `peek`, `takeUntil` | None | n/a | n/a |
| `joining` | C++23: `join_with` | Yes | Yes |
| `groupingBy`, `partitioningBy` | None | n/a | n/a |

streams4cpp has all of them with C++17.

## Correctness
### Pitfalls of Each Style

| Situation | `for` loop | C++20 ranges | streams4cpp |
|---|---|---|---|
| Source destroyed before use | Hard to get wrong: runs immediately | Undefined behavior: views refer to the source | Undefined behavior: streams refer to the source |
| Source grows before use | Safe, if it does not grow during the loop | Safe for views of the container itself | Undefined behavior: streams hold its iterators |
| Calls of the `map` function | Once per element | Again for elements that pass a later `filter` | Once per element |
| Reading more than needed | Never | Never | `Stream` may process a chunk of up to 2,048 elements, `UBStream` never does |
| Combining sequences of different length | Reads past the end of the shorter one, unless you check | `zip` ends with the shorter one | `zipWith` ends with the shorter one |
| Last group is incomplete | Easy to forget | `chunk` returns it | `buffer` returns it, `fixed` leaves it out |
| Largest of no elements | Up to you | `std::ranges::max` is undefined behavior | Empty `std::optional` |
| Average of no elements | Up to you | Up to you | `NaN` |

The repeated calls are easy to miss. For `transform` followed by `filter` on 1,000 elements of which half match, ranges
called the function 1,500 times and streams4cpp 1,000 times. This matters if the function is slow or has side effects.
In exchange, ranges needed 2 calls to find the first match, and `Stream` 1,000.

A stream must not outlive its source, nor be used after the source was modified:
```cpp
auto broken() {
  std::vector<int> data{1, 2, 3};
  return Stream<int>(data.begin(), data.end()).map(triple);// refers to data, which is destroyed here
}
```

### Several Threads

| | `for` loop | C++20 ranges | streams4cpp |
|---|---|---|---|
| How | Start threads, divide the data and combine the results yourself | Not supported. The parallel algorithms of C++17 are separate, and missing in the library of Apple clang | `parallel()`, for vectors and arrays |
| Order of the results | Up to you | n/a | The same as without `parallel()` |
| Exceptions | Terminate the program unless caught in every thread | n/a | Passed on to the calling thread |
| Your functions | Must not modify shared data without synchronization | n/a | The same, except for `forEach`, which runs on the calling thread |

See [the benchmarks](Benchmark.md) for the speedup. The timings above use a single thread.

### Fixed Issues
Versions up to commit `4477ec2` have these problems:

| Issue | Effect |
|---|---|
| `joining`, `minBy`, `maxBy`, `reducing` and `groupingBy` kept references to their parameters | Undefined behavior when the collector ran |
| `joining`, and `groupingBy` or `partitioningBy` with a downstream collector, on empty input | Undefined behavior |
| `UBStream::limit` on a source without an end | Never returned |
| A second `map` was checked against the type of the source instead of the first result | Valid chains did not compile |
| `collectors.h` used `std::optional` without including it | Did not compile with GCC 15 when included first |
| Copies of `Stream::View` and `ListIteratorView` referred to the elements of the original | Undefined behavior when the original was gone |
| `Collectors::toContainer` kept a reference to the container passed to it | Undefined behavior when given a temporary |
| Benchmarks counted the elements of a single iteration | Reported about 1.5M elements per second for everything |

## Pros and Cons

| | Pros | Cons |
|---|---|---|
| `for` loop | Fastest for simple work, no setup cost, easy to debug, full control over early exit | Steps get entangled, grouping and joining need boilerplate |
| C++20 ranges | Standard, lazy, no setup allocation, stops exactly when needed | Needs C++20 and for many operations C++23, which not every library has, no grouping by key, `filter` can repeat work, slower than a loop in some chains, long error messages |
| streams4cpp | Works with C++17, collectors for grouping, partitioning and joining, windows, combining streams, several threads with `parallel()`, a stream can be run repeatedly, simple type to return or store | Extra dependency, setup cost per stream, does not vectorize across operations, `Stream` is not suited to interactive sources, holds iterators to the source |

## Running the Comparison
```commandline
% cmake --build release/. --target streams4cpp.compare.b
% ./release/benchmark/streams4cpp.compare.b --benchmark_repetitions=5 --benchmark_report_aggregates_only=true
```
Compilers without C++20 ranges build it with the loops and streams only.
