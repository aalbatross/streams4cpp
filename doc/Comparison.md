# Comparison With Loops and C++ Ranges
The same task can be written as a `for` loop, with C++20 ranges or with streams4cpp. This page compares their speed,
their correctness pitfalls and when to choose which.

### Sequential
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

### Parallel
Loops and ranges have no support for several threads, so you have to divide the data, start the threads and combine the
results. Both need this function:
```cpp
template<typename Work>
void onThreads(size_t threads, size_t size, const Work &work) {
  std::vector<std::thread> running;
  for (size_t i = 0; i < threads; i++) {
    running.emplace_back([&work, i, first = size * i / threads, last = size * (i + 1) / threads] { work(i, first, last); });
  }
  for (auto &thread : running) {
    thread.join();
  }
}
```

```cpp
// for loop
std::vector<size_t> sums(8);
onThreads(8, data.size(), [&](size_t index, size_t first, size_t last) {
  size_t sum = 0;
  for (size_t i = first; i < last; i++) {
    const size_t tripled = data[i] * 3;
    if (tripled % 2 == 0) {
      sum += tripled + 1;
    }
  }
  sums[index] = sum;
});
size_t sum = std::accumulate(sums.begin(), sums.end(), size_t{0});

// C++20 ranges
std::vector<size_t> sums(8);
onThreads(8, data.size(), [&](size_t index, size_t first, size_t last) {
  size_t sum = 0;
  for (size_t element : std::span(data).subspan(first, last - first) | std::views::transform(triple) | std::views::filter(isEven) | std::views::transform(increment)) {
    sum += element;
  }
  sums[index] = sum;
});
size_t sum = std::accumulate(sums.begin(), sums.end(), size_t{0});

// streams4cpp
size_t sum = Stream<size_t>(data.begin(), data.end()).parallel(8).map(triple).filter(isEven).map(increment).sum();
```

## In Short

| Choose | When |
|---|---|
| `for` loop | Speed of simple arithmetic matters most, inputs are tiny, or the logic does not split into steps |
| C++20 ranges | You want composable steps without a dependency, and mostly transform, filter and take, or can use C++23 |
| streams4cpp | You need several threads without writing them yourself, grouping, partitioning, joining, windows or running results, are limited to C++17, or want pipelines with a simple type |

## Benchmarks
CPU time, as the median of 5 runs, on an Apple M4 Pro with Apple clang 21 and a Release build (`-O3`). The fastest versions
(within 5%) are in bold. The source is [benchmark_comparison.b.cpp](https://github.com/aalbatross/streams4cpp/blob/main/benchmark/benchmark_comparison.b.cpp). Other
compilers and standard libraries can rank these differently.

### 1 Million Elements, in Milliseconds
The numbers are in random order, see [below](#data-in-order-and-shuffled) for the same with numbers in order.

| Task | `for` loop | C++20 ranges | streams4cpp |
|---|---:|---:|---:|
| `map`, `filter`, `map`, sum | **0.22** | 2.48 | 0.46 |
| `map`, `filter`, collect into a vector | 2.70 | 2.62 | **0.54** |
| `filter`, count | 0.09 | 0.09 | **0.07** |
| `filter`, sum | **0.09** | 2.45 | **0.09** |
| Largest element | **0.12** | **0.12** | **0.12** |
| Convert to string, `filter`, join | **8.30** | 13.14 | 10.89 |
| Average per key, 10 keys | 2.23 | n/a | **1.54** |
| Average per key, 1M unique keys | 143.25 | n/a | **28.32** |
| Sum of every 10 neighbours (`UBStream`) | **2.07** | n/a | 5.27 |

C++20 ranges have no counterpart for grouping and sliding windows, so those have no result.

- **Loops win simple arithmetic.** The compiler turns the whole loop into a few vector instructions. It sees all operations of a
  stream as well, but `map` and `filter` write their results to a small buffer for the next operation, except right before
  `sum`.
- **`count` and `sum` right after a `filter` are about as fast as a loop**, as they do not need that buffer either. On the Xeon, `count` is
  slower than a loop. Ranges branch for every element of the sum.
- **streams4cpp wins when filtering unpredictable data into a vector.** It filters numbers without branches, while the
  loop and the ranges depend on the CPU guessing which elements match. A loop written the same way would be as fast
  or faster.
- **streams4cpp wins grouping by many keys** because it accumulates in a more compact hash table than
  `std::unordered_map`. The loop is the straightforward version, and reserving space or using another hash table would
  speed it up.
- **`UBStream` handles one element at a time**, as it is meant for sources without an end. For data in memory, a loop
  is faster.

<a name="data-in-order-and-shuffled"></a>

### 1 Million Elements in Order, in Milliseconds
The same tasks with numbers in order instead of shuffled, measured in a separate run. The comparison of
[sequential and parallel](#sequential-and-parallel) versions uses numbers in order too, all other vectors are shuffled.

| Task | `for` loop | C++20 ranges | streams4cpp |
|---|---:|---:|---:|
| `map`, `filter`, `map`, sum | **0.22** | 0.28 | 0.46 |
| `map`, `filter`, collect into a vector | 0.69 | **0.47** | 0.51 |
| `filter`, count | 0.09 | 0.09 | **0.07** |
| `filter`, sum | **0.09** | 0.37 | **0.09** |
| Largest element | **0.12** | **0.12** | **0.12** |
| Convert to string, `filter`, join | **7.86** | 12.72 | 10.19 |
| Average per key, 10 keys | 2.21 | n/a | **1.44** |
| Average per key, 1M unique keys | 34.88 | n/a | **20.42** |
| Sum of every 10 neighbours (`UBStream`) | **2.07** | n/a | 5.20 |

- **Ranges are 3 to 9 times faster in the first two tasks and the filtered sum than with shuffled data.** On the Mac, they then beat
  streams4cpp in the first one, and slightly in the second. They branch for every element, and the CPU can only predict the branch if
  the matches follow a pattern.
- **streams4cpp takes almost the same time for both in these tasks.** Its filter for numbers writes every element and only moves
  on after a match, so there is no branch to predict.
- **Grouping by many keys is faster for keys in order**, as neighbouring keys are close to each other in memory. The loop gains
  most, but streams4cpp stays ahead.
- The other tasks hardly depend on the order.

### Limiting, Combining and Grouping 1 Million Elements, in Milliseconds

| Task | `for` loop | C++20 ranges | streams4cpp |
|---|---:|---:|---:|
| `takeWhile`, sum | 0.26 | 0.25 | **0.18** |
| `skipWhile`, sum | **0.07** | **0.07** | **0.07** |
| `scan`: running totals into a vector | 1.73 | n/a | **0.42** |
| `distinctUntilChanged` into a vector | **2.63** | **2.57** | 3.00 |
| `concatWith`, `map`, sum | **0.17** | 0.48 | **0.17** |
| `zipWith`: multiply two sequences, sum | **0.10** | n/a | 0.23 |
| `index`: multiply by the position, sum | **0.19** | n/a | 0.76 |
| `range`, `map`, `filter`, sum | **0.11** | 0.60 | 0.31 |
| `generate` pseudo random numbers, sum | **0.91** | n/a | 1.08 |
| `buffer`: sum of every 10 elements (`UBStream`) | **0.24** | n/a | 1.64 |
| `bufferUntil`: sum of groups of varying size (`UBStream`) | **0.85** | n/a | 2.69 |

C++20 has no view for the tasks without a result, see [below](#what-ranges-offer) for later standards. Repeated neighbours
were left out with the algorithm `std::ranges::unique_copy`, and the two sequences joined as an array of two `std::span`s.

- **Loops win most of these tasks**, as they are simple arithmetic again. The operations are mainly about convenience: they save
  indexes, flags and special cases for the last group.
- **`index` and the buffers cost the most** compared with a loop. `index` creates a pair for every element, and `buffer` and
  `bufferUntil` collect the elements of every group, while the loop only keeps a sum.
- **`skipWhile` and `concatWith` are as fast as a loop** on both machines. `generate` comes close on the Mac, and
  `takeWhile` and `scan` are faster there. On the Xeon, `scan` and `generate` take two to three times as long as a loop.
- `range` is faster than `std::views::iota` on the Mac, and slower on the Xeon.
- The loop for `takeWhile` varies between 0.25 and 0.45 ms, depending on what else is in the same program. Do not read
  too much into small differences.

### 10 Elements, in Nanoseconds

| Task | `for` loop | C++20 ranges | streams4cpp |
|---|---:|---:|---:|
| `map`, `filter`, `map`, sum | **3** | 4 | 49 |
| `map`, `filter`, collect into a vector | **51** | 56 | 60 |

Building a stream allocates memory, which costs more than processing a few elements. Avoid creating streams for
tiny inputs in hot code.

### On Linux With GCC
An Intel Xeon Platinum 8173M with Ubuntu 26.04 and GCC 15.2, as the median of 5 runs. Most conclusions are the same.
The exceptions are joining strings, where streams4cpp is slower than the ranges instead of faster, and `scan`.

1 million elements in random order, in milliseconds:

| Task | `for` loop | C++20 ranges | streams4cpp |
|---|---:|---:|---:|
| `map`, `filter`, `map`, sum | **1.23** | 4.74 | **1.25** |
| `map`, `filter`, collect into a vector | 4.79 | 5.86 | **1.63** |
| `filter`, count | **0.50** | **0.52** | 0.66 |
| `filter`, sum | **0.64** | 4.17 | **0.65** |
| Largest element | **0.61** | **0.62** | **0.63** |
| Convert to string, `filter`, join | **15.96** | 23.16 | 24.45 |
| Average per key, 10 keys | 8.83 | n/a | **4.30** |
| Average per key, 1M unique keys | 459.80 | n/a | **129.96** |
| Sum of every 10 neighbours (`UBStream`) | **3.15** | n/a | 10.91 |

1 million elements in order, in milliseconds:

| Task | `for` loop | C++20 ranges | streams4cpp |
|---|---:|---:|---:|
| `map`, `filter`, `map`, sum | 1.22 | **0.92** | 1.21 |
| `map`, `filter`, collect into a vector | **1.29** | 1.80 | 1.60 |
| `filter`, count | **0.51** | **0.52** | 0.65 |
| `filter`, sum | 0.65 | **0.58** | 0.64 |
| Largest element | **0.62** | **0.63** | **0.63** |
| Convert to string, `filter`, join | **15.80** | 21.66 | 24.17 |
| Average per key, 10 keys | 8.90 | n/a | **4.23** |
| Average per key, 1M unique keys | 165.12 | n/a | **110.72** |
| Sum of every 10 neighbours (`UBStream`) | **3.16** | n/a | 10.65 |

Limiting, combining and grouping 1 million elements, in milliseconds:

| Task | `for` loop | C++20 ranges | streams4cpp |
|---|---:|---:|---:|
| `takeWhile`, sum | **0.52** | 0.62 | 0.70 |
| `skipWhile`, sum | **0.35** | **0.35** | **0.35** |
| `scan`: running totals into a vector | **1.04** | n/a | 2.86 |
| `distinctUntilChanged` into a vector | **4.78** | 5.37 | 5.97 |
| `concatWith`, `map`, sum | **0.55** | 0.93 | **0.55** |
| `zipWith`: multiply two sequences, sum | **0.38** | n/a | 0.88 |
| `index`: multiply by the position, sum | **0.53** | n/a | 2.69 |
| `range`, `map`, `filter`, sum | **1.22** | **1.22** | 1.79 |
| `generate` pseudo random numbers, sum | **1.23** | n/a | 2.41 |
| `buffer`: sum of every 10 elements (`UBStream`) | **0.61** | n/a | 5.10 |
| `bufferUntil`: sum of groups of varying size (`UBStream`) | **2.25** | n/a | 5.40 |

10 elements, in nanoseconds:

| Task | `for` loop | C++20 ranges | streams4cpp |
|---|---:|---:|---:|
| `map`, `filter`, `map`, sum | **8** | 12 | 91 |
| `map`, `filter`, collect into a vector | **76** | **79** | 96 |

<a name="sequential-and-parallel"></a>

### Sequential and Parallel
Elapsed time instead of CPU time, on the same machines. Loops and ranges use the function `onThreads` from above. For 1 million
elements, the slow function takes 5 to 12 milliseconds on the Mac and 70 on the Xeon. The fastest sequential and the fastest parallel versions are in
bold. The source is
[benchmark_comparison_parallel.b.cpp](https://github.com/aalbatross/streams4cpp/blob/main/benchmark/benchmark_comparison_parallel.b.cpp).

1 million elements on the Mac, in milliseconds:

| Task | `for` loop | C++20 ranges | streams4cpp | `for` loop, 8 threads | C++20 ranges, 8 threads | streams4cpp, `parallel(8)` |
|---|---:|---:|---:|---:|---:|---:|
| `map`, `filter`, `map`, sum | **0.26** | 0.30 | 0.41 | **0.09** | 0.10 | **0.09** |
| Slow `map`, sum | **4.87** | **4.96** | 11.32 | **0.77** | **0.77** | 1.66 |
| Slow `map` as a lambda, sum | n/a | n/a | **4.91** | n/a | n/a | **0.74** |
| Slow `map`, `filter`, collect into a vector in order | **11.56** | 18.33 | **11.76** | **1.83** | 2.81 | **1.80** |
| Average per key, 10 keys | 2.23 | n/a | **1.83** | 0.52 | n/a | **0.28** |

1 million elements on the Xeon with GCC, in milliseconds:

| Task | `for` loop | C++20 ranges | streams4cpp | `for` loop, 8 threads | C++20 ranges, 8 threads | streams4cpp, `parallel(8)` |
|---|---:|---:|---:|---:|---:|---:|
| `map`, `filter`, `map`, sum | 1.22 | **0.55** | 1.19 | 1.09 | 0.57 | **0.21** |
| Slow `map`, sum | **70.35** | **71.38** | **72.11** | 24.37 | 24.13 | **20.31** |
| Slow `map` as a lambda, sum | n/a | n/a | **70.18** | n/a | n/a | **21.01** |
| Slow `map`, `filter`, collect into a vector in order | **74.85** | 118.85 | **75.09** | 27.42 | 32.45 | **23.66** |
| Average per key, 10 keys | 10.09 | n/a | **5.54** | 4.84 | n/a | **2.10** |

1 million elements with all 112 threads of the Xeon, in milliseconds:

| Task | `for` loop, 112 threads | C++20 ranges, 112 threads | streams4cpp, `parallel(112)` |
|---|---:|---:|---:|
| `map`, `filter`, `map`, sum | 5.32 | 4.67 | **0.38** |
| Slow `map`, sum | 7.47 | 8.79 | **1.51** |
| Slow `map` as a lambda, sum | n/a | n/a | **1.47** |
| Slow `map`, `filter`, collect into a vector in order | 9.44 | 15.83 | **3.47** |
| Average per key, 10 keys | 5.20 | n/a | **0.46** |

10,000 elements on the Mac, in microseconds:

| Task | `for` loop | C++20 ranges | streams4cpp | `for` loop, 8 threads | C++20 ranges, 8 threads | streams4cpp, `parallel(8)` |
|---|---:|---:|---:|---:|---:|---:|
| `map`, `filter`, `map`, sum | **2.1** | 3.0 | 4.3 | 51 | 52 | **40** |
| Slow `map`, sum | **49** | **49** | 114 | 61 | 61 | **46** |
| Slow `map` as a lambda, sum | n/a | n/a | **49** | n/a | n/a | **44** |
| Slow `map`, `filter`, collect into a vector in order | **116** | 185 | **116** | 86 | 94 | **54** |
| Average per key, 10 keys | 23 | n/a | **18** | 60 | n/a | **46** |

Lines of code of each function in the source:

| Task | `for` loop | C++20 ranges | streams4cpp | `for` loop, parallel | C++20 ranges, parallel | streams4cpp, parallel |
|---|---:|---:|---:|---:|---:|---:|
| `map`, `filter`, `map`, sum | 10 | 7 | 1 | 14 | 11 | 1 |
| Slow `map`, sum | 7 | 7 | 1 | 11 | 11 | 1 |
| Slow `map`, `filter`, collect into a vector in order | 10 | 5 | 1 | 18 | 13 | 1 |
| Average per key, 10 keys | 9 | n/a | 1 | 20 | n/a | 1 |

The parallel loops and ranges also need the 9 lines of `onThreads`, and grouping with loops 7 more lines for the averages. They do not
handle exceptions, which `parallel()` does.

- **Parallel streams are the fastest or close to it, except for the slow sum on the Mac.** There, loops and ranges take less than half the
  time, with one thread and with several: the compiler vectorizes the slow function for them, but `map(slow)` only passes a pointer
  to it. Passing a lambda that calls it makes the stream as fast as the loop, see "Slow `map` as a lambda" in the tables.
- **`parallel()` gains most with many threads.** It keeps its threads for the next stream instead of starting new ones, and hands out the
  work in small parts, so a slow thread holds up less. Starting 112 threads takes longer than the cheap sum itself.
- **Ranges are the slowest when a slow `map` is followed by a `filter`**, as they call the slow function again for every element that passes.
- **Threads do not pay off for little work.** With 10,000 elements on the Mac, one thread is much faster for the cheap sum and for
  grouping.
- The Xeon is shared with others. Its times with 8 threads can differ by a factor of two between runs.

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
| The first matches of an endless source | Up to you | `filter` with `take` searches for one match more, and never ends if there is none | `limit` ends after the last one |
| Source changes between two runs | Reads it again | `filter` starts at its old first match, even if that does not match any more | Reads it again |
| Reading more than needed | Never | One match ahead, see above | `Stream` may process a chunk of up to 2,048 elements, `UBStream` never does |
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
| How | Start threads, divide the data and combine the results yourself | The same, with a chain for every thread. C++26 adds parallel algorithms for ranges, but not for those with a `filter` | `parallel()`, for vectors and arrays |
| Order of the results | Up to you | Up to you | The same as without `parallel()` |
| Exceptions | Terminate the program unless caught in every thread | The same | Passed on to the calling thread |
| Your functions | Must not modify shared data without synchronization | The same | The same, except for `forEach`, which runs on the calling thread |

See [Sequential and Parallel](#sequential-and-parallel) for timings, and [the benchmarks](Benchmark.md) for the speedup of more operations.

## Pros and Cons

| | Pros | Cons |
|---|---|---|
| `for` loop | Fastest for simple work, no setup cost, easy to debug, full control over early exit | Steps get entangled, grouping, joining and several threads need boilerplate |
| C++20 ranges | Standard, lazy, no setup allocation, stops exactly when needed | Needs C++20 and for many operations C++23, which not every library has, no grouping by key, no support for several threads, `filter` can repeat work, slower than a loop in some chains, long error messages |
| streams4cpp | Works with C++17, collectors for grouping, partitioning and joining, windows, combining streams, several threads with `parallel()`, a stream can be run repeatedly, every chain converts to a simple type to return or store | Extra dependency, setup cost per stream, every chain has its own type unless you name a simple one, operations of `Stream` write to a buffer in between, `Stream` is not suited to interactive sources, holds iterators to the source |

## Running the Comparison
```commandline
% cmake --build release/. --target streams4cpp.compare.b
% ./release/benchmark/streams4cpp.compare.b --benchmark_repetitions=5 --benchmark_report_aggregates_only=true
```
Compilers without C++20 ranges build it with the loops and streams only. The comparison with several threads is a separate
program:
```commandline
% cmake --build release/. --target streams4cpp.compare.parallel.b
% ./release/benchmark/streams4cpp.compare.parallel.b --benchmark_repetitions=5 --benchmark_report_aggregates_only=true
```
