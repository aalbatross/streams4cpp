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
| `map`, `filter`, `map`, sum | **0.21** | 2.44 | 0.30 |
| `map`, `filter`, collect into a vector | 2.70 | 2.56 | **0.37** |
| `filter`, count | 0.09 | 0.09 | **0.07** |
| `filter`, sum | 0.12 | 2.44 | **0.09** |
| Largest element | **0.12** | **0.12** | **0.12** |
| Convert to string, `filter`, join | **8.11** | 13.16 | 11.18 |
| Average per key, 10 keys | 1.97 | n/a | **1.54** |
| Average per key, 1M unique keys | 128.09 | n/a | **26.78** |
| Sum of every 10 neighbours (`UBStream`) | **2.02** | n/a | 4.97 |

C++20 ranges have no counterpart for grouping and sliding windows, so those have no result.

- **Loops win simple arithmetic on the Mac.** The compiler turns the whole loop into a few vector instructions. It sees all operations
  of a stream as well, but `filter` writes its matches to a small buffer for the next operation, except right before `sum` or
  `count`. With GCC on the Xeon, the stream is faster than the loop.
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
| `map`, `filter`, `map`, sum | **0.21** | 0.27 | 0.30 |
| `map`, `filter`, collect into a vector | 0.67 | 0.47 | **0.35** |
| `filter`, count | 0.09 | 0.09 | **0.07** |
| `filter`, sum | 0.13 | 0.37 | **0.09** |
| Largest element | **0.12** | **0.12** | **0.12** |
| Convert to string, `filter`, join | **7.73** | 12.33 | 10.59 |
| Average per key, 10 keys | 1.98 | n/a | **1.47** |
| Average per key, 1M unique keys | 34.17 | n/a | **19.84** |
| Sum of every 10 neighbours (`UBStream`) | **2.03** | n/a | 4.95 |

- **Ranges are 5 to 9 times faster in the first two tasks and the filtered sum than with shuffled data.** On the Mac, they then
  slightly beat streams4cpp in the first one. They branch for every element, and the CPU can only predict the branch if
  the matches follow a pattern.
- **streams4cpp takes almost the same time for both in these tasks.** Its filter for numbers writes every element and only moves
  on after a match, so there is no branch to predict.
- **Grouping by many keys is faster for keys in order**, as neighbouring keys are close to each other in memory. The loop gains
  most, but streams4cpp stays ahead.
- The other tasks hardly depend on the order.

### Limiting, Combining and Grouping 1 Million Elements, in Milliseconds

| Task | `for` loop | C++20 ranges | streams4cpp |
|---|---:|---:|---:|
| `takeWhile`, sum | 0.25 | 0.25 | **0.18** |
| `skipWhile`, sum | **0.07** | **0.07** | **0.07** |
| `scan`: running totals into a vector | 1.73 | n/a | **0.41** |
| `distinctUntilChanged` into a vector | **2.54** | **2.50** | 2.92 |
| `concatWith`, `map`, sum | **0.17** | 0.47 | **0.17** |
| `zipWith`: multiply two sequences, sum | **0.10** | n/a | 0.22 |
| `index`: multiply by the position, sum | **0.18** | n/a | 0.73 |
| `range`, `map`, `filter`, sum | **0.11** | 0.60 | 0.27 |
| `generate` pseudo random numbers, sum | **0.91** | n/a | 1.05 |
| `buffer`: sum of every 10 elements (`UBStream`) | **0.24** | n/a | 1.64 |
| `bufferUntil`: sum of groups of varying size (`UBStream`) | **0.82** | n/a | 2.66 |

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
| `map`, `filter`, `map`, sum | **3** | 4 | 43 |
| `map`, `filter`, collect into a vector | 52 | 55 | **46** |

Building a stream allocates memory, which costs more than processing a few elements. Avoid creating streams for
tiny inputs in hot code.

### On Linux With GCC
An Intel Xeon Platinum 8173M with Ubuntu 26.04 and GCC 15.2, as the median of 5 runs. Most conclusions are the same.
The exceptions are the first task, where streams4cpp beats the loop if the numbers are shuffled, joining strings, where it is
slower than the ranges instead of faster, and `scan`.

1 million elements in random order, in milliseconds:

| Task | `for` loop | C++20 ranges | streams4cpp |
|---|---:|---:|---:|
| `map`, `filter`, `map`, sum | 1.16 | 4.51 | **0.82** |
| `map`, `filter`, collect into a vector | 4.44 | 5.50 | **1.10** |
| `filter`, count | **0.44** | **0.44** | 0.58 |
| `filter`, sum | **0.58** | 3.92 | **0.58** |
| Largest element | **0.58** | **0.58** | **0.59** |
| Convert to string, `filter`, join | **14.80** | 21.82 | 23.29 |
| Average per key, 10 keys | 8.47 | n/a | **4.36** |
| Average per key, 1M unique keys | 365.60 | n/a | **120.49** |
| Sum of every 10 neighbours (`UBStream`) | **2.99** | n/a | 9.52 |

1 million elements in order, in milliseconds:

| Task | `for` loop | C++20 ranges | streams4cpp |
|---|---:|---:|---:|
| `map`, `filter`, `map`, sum | 1.15 | **0.73** | 0.81 |
| `map`, `filter`, collect into a vector | 1.22 | 1.67 | **1.14** |
| `filter`, count | **0.49** | **0.49** | 0.62 |
| `filter`, sum | 0.60 | **0.51** | 0.58 |
| Largest element | **0.58** | **0.58** | **0.58** |
| Convert to string, `filter`, join | **13.94** | 21.06 | 23.01 |
| Average per key, 10 keys | 8.51 | n/a | **4.35** |
| Average per key, 1M unique keys | 142.77 | n/a | **103.82** |
| Sum of every 10 neighbours (`UBStream`) | **2.99** | n/a | 9.53 |

Limiting, combining and grouping 1 million elements, in milliseconds:

| Task | `for` loop | C++20 ranges | streams4cpp |
|---|---:|---:|---:|
| `takeWhile`, sum | **0.44** | 0.59 | 0.67 |
| `skipWhile`, sum | **0.34** | **0.34** | **0.34** |
| `scan`: running totals into a vector | **1.05** | n/a | 2.69 |
| `distinctUntilChanged` into a vector | **4.52** | **4.43** | 5.05 |
| `concatWith`, `map`, sum | **0.53** | 0.88 | **0.53** |
| `zipWith`: multiply two sequences, sum | **0.38** | n/a | 0.84 |
| `index`: multiply by the position, sum | **0.52** | n/a | 2.55 |
| `range`, `map`, `filter`, sum | **1.15** | **1.16** | 1.74 |
| `generate` pseudo random numbers, sum | **1.16** | n/a | 2.27 |
| `buffer`: sum of every 10 elements (`UBStream`) | **0.57** | n/a | 5.22 |
| `bufferUntil`: sum of groups of varying size (`UBStream`) | **2.13** | n/a | 5.27 |

10 elements, in nanoseconds:

| Task | `for` loop | C++20 ranges | streams4cpp |
|---|---:|---:|---:|
| `map`, `filter`, `map`, sum | **7** | 10 | 82 |
| `map`, `filter`, collect into a vector | **70** | 74 | 83 |

<a name="sequential-and-parallel"></a>

### Sequential and Parallel
Elapsed time instead of CPU time, on the same machines. Loops and ranges use the function `onThreads` from above. For 1 million
elements, the slow function takes 5 to 12 milliseconds on the Mac and 70 on the Xeon. The fastest sequential and the fastest parallel versions are in
bold. The source is
[benchmark_comparison_parallel.b.cpp](https://github.com/aalbatross/streams4cpp/blob/main/benchmark/benchmark_comparison_parallel.b.cpp).

1 million elements on the Mac, in milliseconds:

| Task | `for` loop | C++20 ranges | streams4cpp | `for` loop, 8 threads | C++20 ranges, 8 threads | streams4cpp, `parallel(8)` |
|---|---:|---:|---:|---:|---:|---:|
| `map`, `filter`, `map`, sum | **0.21** | 0.30 | 0.43 | **0.09** | 0.10 | **0.09** |
| Slow `map`, sum | **4.93** | **5.16** | 11.57 | **0.77** | **0.78** | 1.68 |
| Slow `map` as a lambda, sum | n/a | n/a | **6.16** | n/a | n/a | **0.92** |
| Slow `map`, `filter`, collect into a vector in order | **11.62** | 19.00 | **12.12** | **1.82** | 2.81 | **1.80** |
| Average per key, 10 keys | 2.25 | n/a | **1.90** | 0.63 | n/a | **0.30** |

1 million elements on the Xeon with GCC, in milliseconds:

| Task | `for` loop | C++20 ranges | streams4cpp | `for` loop, 8 threads | C++20 ranges, 8 threads | streams4cpp, `parallel(8)` |
|---|---:|---:|---:|---:|---:|---:|
| `map`, `filter`, `map`, sum | 1.15 | **0.51** | 1.23 | 1.16 | 0.53 | **0.19** |
| Slow `map`, sum | **66.46** | **66.60** | **67.82** | **24.20** | **23.33** | **23.36** |
| Slow `map` as a lambda, sum | n/a | n/a | **67.03** | n/a | n/a | **22.69** |
| Slow `map`, `filter`, collect into a vector in order | **70.35** | 103.34 | **70.24** | 27.24 | 29.75 | **22.40** |
| Average per key, 10 keys | 9.08 | n/a | **5.39** | 4.76 | n/a | **2.10** |

1 million elements with all 112 threads of the Xeon, in milliseconds:

| Task | `for` loop, 112 threads | C++20 ranges, 112 threads | streams4cpp, `parallel(112)` |
|---|---:|---:|---:|
| `map`, `filter`, `map`, sum | 5.09 | 4.57 | **0.38** |
| Slow `map`, sum | 7.46 | 9.31 | **1.46** |
| Slow `map` as a lambda, sum | n/a | n/a | **1.32** |
| Slow `map`, `filter`, collect into a vector in order | 12.75 | 16.31 | **3.40** |
| Average per key, 10 keys | 5.39 | n/a | **0.44** |

10,000 elements on the Mac, in microseconds:

| Task | `for` loop | C++20 ranges | streams4cpp | `for` loop, 8 threads | C++20 ranges, 8 threads | streams4cpp, `parallel(8)` |
|---|---:|---:|---:|---:|---:|---:|
| `map`, `filter`, `map`, sum | **2.1** | 2.9 | 4.6 | 53 | 62 | **39** |
| Slow `map`, sum | **49** | **51** | 115 | 60 | 63 | **46** |
| Slow `map` as a lambda, sum | n/a | n/a | **61** | n/a | n/a | **43** |
| Slow `map`, `filter`, collect into a vector in order | **117** | 187 | **117** | 86 | 92 | **52** |
| Average per key, 10 keys | 23 | n/a | **19** | 65 | n/a | **45** |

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
  to it. Passing a lambda that calls it makes the stream almost as fast as the loop, see "Slow `map` as a lambda" in the tables.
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
