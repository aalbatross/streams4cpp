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
| C++20 ranges | You want composable steps without a dependency, and only need to transform, filter and take |
| streams4cpp | You need grouping, partitioning, joining or windows, are limited to C++17, or want pipelines with a simple type |

## Benchmarks
CPU time, as the median of 5 runs, on an Apple M4 Pro with Apple clang 21 and a Release build. The fastest versions
(within 5%) are in bold. The source is [benchmark_comparison.b.cpp](../benchmark/benchmark_comparison.b.cpp). Other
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

C++20 ranges have no counterpart for grouping and sliding windows, so those have no result. C++23 adds
`std::views::slide`.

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

### 10 Elements, in Nanoseconds
| Task | `for` loop | C++20 ranges | streams4cpp |
|---|---:|---:|---:|
| `map`, `filter`, `map`, sum | **3** | 4 | 159 |
| `map`, `filter`, collect into a vector | **48** | 54 | 89 |

Building a stream allocates memory, which costs far more than processing a few elements. Avoid creating streams for
tiny inputs in hot code.

## Correctness
### Pitfalls of Each Style
| Situation | `for` loop | C++20 ranges | streams4cpp |
|---|---|---|---|
| Source destroyed before use | Hard to get wrong: runs immediately | Undefined behavior: views refer to the source | Undefined behavior: streams refer to the source |
| Source grows before use | Safe, if it does not grow during the loop | Safe for views of the container itself | Undefined behavior: streams hold its iterators |
| Calls of the `map` function | Once per element | Again for elements that pass a later `filter` | Once per element |
| Reading more than needed | Never | Never | `Stream` may process a chunk of up to 2,048 elements, `UBStream` never does |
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

### Fixed Issues
Versions up to commit `4477ec2` have these problems:

| Issue | Effect |
|---|---|
| `joining`, `minBy`, `maxBy`, `reducing` and `groupingBy` kept references to their parameters | Undefined behavior when the collector ran |
| `joining`, and `groupingBy` or `partitioningBy` with a downstream collector, on empty input | Undefined behavior |
| `UBStream::limit` on a source without an end | Never returned |
| A second `map` was checked against the type of the source instead of the first result | Valid chains did not compile |
| Benchmarks counted the elements of a single iteration | Reported about 1.5M elements per second for everything |

### Known Issues
AddressSanitizer confirms these uses of memory after it was freed:

| Issue | Workaround |
|---|---|
| A copy of a `Stream::View` refers to the elements of the original | Do not copy views, or keep the original alive |
| A copy of a `ListIteratorView` refers to the elements of the original | Do not copy it, or keep the original alive |
| `Collectors::toContainer` keeps a reference to the container passed to it | Pass a named container that outlives the collector |

## Pros and Cons
| | Pros | Cons |
|---|---|---|
| `for` loop | Fastest for simple work, no setup cost, easy to debug, full control over early exit | Steps get entangled, grouping and joining need boilerplate |
| C++20 ranges | Standard, lazy, no setup allocation, stops exactly when needed | Needs C++20, no grouping, `filter` can repeat work, slower than a loop in some chains, long error messages |
| streams4cpp | Works with C++17, collectors for grouping, partitioning and joining, windows, a stream can be run repeatedly, simple type to return or store | Extra dependency, setup cost per stream, does not vectorize across operations, `Stream` is not suited to interactive sources, holds iterators to the source |

## Running the Comparison
```commandline
% cmake --build release/. --target streams4cpp.compare.b
% ./release/benchmark/streams4cpp.compare.b --benchmark_repetitions=5 --benchmark_report_aggregates_only=true
```
Compilers without C++20 ranges build it with the loops and streams only.
