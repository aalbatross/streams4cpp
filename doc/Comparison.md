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
| `map`, `filter`, `map`, sum | **0.21** | 2.47 | 0.45 |
| `map`, `filter`, collect into a vector | 2.72 | 2.56 | **0.50** |
| `filter`, count | **0.09** | **0.09** | 0.24 |
| Largest element | **0.11** | **0.11** | **0.12** |
| Convert to string, `filter`, join | **7.87** | 12.48 | 10.42 |
| Average per key, 10 keys | 1.95 | n/a | **1.51** |
| Average per key, 1M unique keys | 138.43 | n/a | **26.60** |
| Sum of every 10 neighbours (`UBStream`) | **1.99** | n/a | 4.93 |

C++20 ranges have no counterpart for grouping and sliding windows, so those have no result.

- **Loops win simple arithmetic.** The compiler turns the whole loop into a few vector instructions. It sees all operations of a
  stream as well, but `map` and `filter` write their results to a small buffer for the next operation.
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
| `takeWhile`, sum | 0.45 | 0.24 | **0.18** |
| `skipWhile`, sum | **0.07** | **0.07** | **0.07** |
| `scan`: running totals into a vector | 1.73 | n/a | **0.40** |
| `distinctUntilChanged` into a vector | **2.64** | **2.59** | 3.23 |
| `concatWith`, `map`, sum | **0.17** | 0.48 | 0.21 |
| `zipWith`: multiply two sequences, sum | **0.09** | n/a | 0.22 |
| `index`: multiply by the position, sum | **0.18** | n/a | 0.78 |
| `range`, `map`, `filter`, sum | **0.11** | 0.61 | 0.45 |
| `generate` pseudo random numbers, sum | **0.91** | n/a | 1.02 |
| `buffer`: sum of every 10 elements (`UBStream`) | **0.23** | n/a | 1.69 |
| `bufferUntil`: sum of groups of varying size (`UBStream`) | **0.82** | n/a | 2.60 |

C++20 has no view for the tasks without a result, see [below](#what-ranges-offer) for later standards. Repeated neighbours
were left out with the algorithm `std::ranges::unique_copy`, and the two sequences joined as an array of two `std::span`s.

- **Loops win most of these tasks**, as they are simple arithmetic again. The operations are mainly about convenience: they save
  indexes, flags and special cases for the last group.
- **`index` and the buffers cost the most** compared with a loop. `index` creates a pair for every element, and `buffer` and
  `bufferUntil` collect the elements of every group, while the loop only keeps a sum.
- **`skipWhile` is as fast as a loop** on both machines. `takeWhile`, `concatWith` and `generate` come close on the Mac, and
  `scan` is faster there. On the Xeon, `scan` and `generate` take two to three times as long as a loop.
- `range` is faster than `std::views::iota` on the Mac, and slower on the Xeon.
- The loop for `takeWhile` varies between 0.25 and 0.45 ms, depending on what else is in the same program. Do not read
  too much into small differences.

### 10 Elements, in Nanoseconds

| Task | `for` loop | C++20 ranges | streams4cpp |
|---|---:|---:|---:|
| `map`, `filter`, `map`, sum | **3** | 4 | 51 |
| `map`, `filter`, collect into a vector | **46** | 53 | 57 |

Building a stream allocates memory, which costs more than processing a few elements. Avoid creating streams for
tiny inputs in hot code.

### On Linux With GCC
An Intel Xeon Platinum 8173M with Ubuntu 26.04 and GCC 15.2, as the median of 3 runs. Most conclusions are the same.
The exceptions are joining strings, where streams4cpp is slower than the ranges instead of faster, and `scan`.

1 million elements, in milliseconds:

| Task | `for` loop | C++20 ranges | streams4cpp |
|---|---:|---:|---:|
| `map`, `filter`, `map`, sum | **1.22** | 5.00 | 1.34 |
| `map`, `filter`, collect into a vector | 4.72 | 6.05 | **1.64** |
| `filter`, count | **0.52** | **0.50** | 0.93 |
| Largest element | **0.62** | **0.62** | **0.62** |
| Convert to string, `filter`, join | **14.44** | 21.81 | 25.18 |
| Average per key, 10 keys | 9.22 | n/a | **4.57** |
| Average per key, 1M unique keys | 429.85 | n/a | **127.96** |
| Sum of every 10 neighbours (`UBStream`) | **3.12** | n/a | 10.71 |

Limiting, combining and grouping 1 million elements, in milliseconds:

| Task | `for` loop | C++20 ranges | streams4cpp |
|---|---:|---:|---:|
| `takeWhile`, sum | **0.52** | 0.62 | 0.70 |
| `skipWhile`, sum | **0.37** | **0.37** | **0.37** |
| `scan`: running totals into a vector | **1.08** | n/a | 2.95 |
| `distinctUntilChanged` into a vector | **4.75** | **4.59** | 5.92 |
| `concatWith`, `map`, sum | **0.56** | 0.91 | 0.73 |
| `zipWith`: multiply two sequences, sum | **0.40** | n/a | 0.89 |
| `index`: multiply by the position, sum | **0.55** | n/a | 2.77 |
| `range`, `map`, `filter`, sum | **1.26** | **1.25** | 1.80 |
| `generate` pseudo random numbers, sum | **1.22** | n/a | 2.43 |
| `buffer`: sum of every 10 elements (`UBStream`) | **0.61** | n/a | 5.32 |
| `bufferUntil`: sum of groups of varying size (`UBStream`) | **2.20** | n/a | 5.81 |

10 elements, in nanoseconds:

| Task | `for` loop | C++20 ranges | streams4cpp |
|---|---:|---:|---:|
| `map`, `filter`, `map`, sum | **8** | 12 | 87 |
| `map`, `filter`, collect into a vector | **69** | 77 | 87 |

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
| streams4cpp | Works with C++17, collectors for grouping, partitioning and joining, windows, combining streams, several threads with `parallel()`, a stream can be run repeatedly, every chain converts to a simple type to return or store | Extra dependency, setup cost per stream, every chain has its own type unless you name a simple one, operations of `Stream` write to a buffer in between, `Stream` is not suited to interactive sources, holds iterators to the source |

## Running the Comparison
```commandline
% cmake --build release/. --target streams4cpp.compare.b
% ./release/benchmark/streams4cpp.compare.b --benchmark_repetitions=5 --benchmark_report_aggregates_only=true
```
Compilers without C++20 ranges build it with the loops and streams only.
