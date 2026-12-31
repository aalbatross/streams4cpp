# Benchmarks
The streams4cpp benchmarks use the [Google Benchmark](https://github.com/google/benchmark) suite.
Every benchmark processes 1 million elements per iteration. The source is
[benchmark_collectors.b.cpp](https://github.com/aalbatross/streams4cpp/blob/main/benchmark/benchmark_collectors.b.cpp).
See [Comparison](Comparison.md) for how streams4cpp performs next to loops and C++ ranges.

## Environment

| Part | Used |
|---|---|
| CPU | Apple M4 Pro |
| OS | macOS 27.3.1 |
| Compiler | Apple clang 21.0.0, C++17, Release build |
| Google Benchmark | 1.7.1 |
| Date | 2026-12-31 |

## Collectors Benchmark Results
Times are CPU time per iteration, as the median of 5 runs. Lower is better.

| Benchmark | Operation | Time (ms) | Elements per second |
|---|---|---:|---:|
| `BM_StreamGroupByOnSingleColumn` | `groupingBy`, 10 keys | 2.48 | 403M |
| `BM_StreamGroupByCascadingWithDuplicates` | `groupingBy` + `averaging`, 10 keys | 1.14 | 880M |
| `BM_StreamGroupByCascadingWithNoDuplicates` | `groupingBy` + `averaging`, 1M unique keys | 18.02 | 55M |
| `BM_StreamGroupByCascadingWithNoDuplicatesShuffled` | `groupingBy` + `averaging`, 1M unique keys, shuffled | 25.06 | 40M |
| `BM_StreamPartitionByCascadingWithDuplicates` | `partitioningBy` + `averaging`, 10 distinct values | 0.544 | 1,838M |
| `BM_StreamPartitionByCascadingWithNoDuplicates` | `partitioningBy` + `averaging`, 1M distinct values | 0.547 | 1,827M |
| `BM_StreamJoiningString` | `joining` | 6.25 | 160M |
| `BM_StreamCounting` | `counting` | < 0.001 | n/a |
| `BM_StreamSumming` | `summingLong` | 0.071 | 13,989M |
| `BM_StreamAveraging` | `averaging` | 0.500 | 2,001M |
| `BM_StreamToVector` | `toVector` | 0.094 | 10,604M |
| `BM_StreamToSet` | `toSet`, 1,000 distinct values | 2.31 | 432M |
| `BM_StreamToSetShuffled` | `toSet`, 1,000 distinct values, shuffled | 26.00 | 38M |
| `BM_StreamToList` | `toList` | 10.21 | 98M |
| `BM_StreamMapFilterMapSumming` | `map`, `filter`, `map`, `summingLong` | 0.473 | 2,116M |
| `BM_StreamMapFilterToVector` | `map`, `filter`, `toVector` | 0.532 | 1,878M |
| `BM_StreamFilterShuffledCounting` | `filter` keeping a random half, `counting` | 0.072 | 13,845M |
| `BM_StreamMapFilterStringJoining` | `map` to string, `filter`, `joining` | 12.33 | 81M |
| `BM_StreamMapLimit` | `map`, `limit(10)`, `toVector` | < 0.001 | n/a |
| `BM_StreamMapFilterHead` | `map`, `filter`, `head` | 0.001 | n/a |
| `BM_StreamFindHalfway` | `find`, match halfway | 0.064 | n/a |
| `BM_StreamAnyMatchWithoutMatch` | `anyMatch`, no match | 0.126 | 7,957M |
| `BM_StreamAllMatchFailingFirst` | `allMatch`, first element fails | < 0.001 | n/a |
| `BM_StreamTail` | `tail` | < 0.001 | n/a |
| `BM_StreamMax` | `max` | 0.121 | 8,266M |
| `BM_StreamMin` | `min` | 0.121 | 8,268M |
| `BM_UBStreamToVector` | `UBStream`: `toVector` | 1.77 | 565M |
| `BM_UBStreamMapFilterMapSumming` | `UBStream`: `map`, `filter`, `map`, `summingLong` | 2.89 | 346M |
| `BM_UBStreamMapLimit` | `UBStream`: `map`, `limit(10)`, `toVector` | < 0.001 | n/a |
| `BM_UBStreamFixedWindowSumming` | `UBStream`: `fixed(10)`, `map`, `toVector` | 1.10 | 908M |
| `BM_UBStreamSlidingWindowSumming` | `UBStream`: `sliding(10)`, `map`, `toVector` | 4.46 | 224M |

`counting` and `tail` have no meaningful throughput: for a `std::vector` source they do not have to visit the elements. The
operations that stop reading the source early have none either.

All sources here are vectors, which `Stream` reads in place. `map` and `filter` pass small chunks of elements down the chain,
while `sorted`, `distinct` and `reverse` need all elements first. `UBStream` is meant for sources without an end, so it
passes on every element as soon as it is read instead of waiting for a chunk to fill. The operations are part of the type of
a stream, so the compiler can optimize a chain as a whole. Storing a chain as `Stream<T, S>` or
`UBStream<T, S, BASE>` gives up some of that, see the
[User Guide](UserGuide.md).

## Results on Linux With GCC
The same benchmarks on an Intel Xeon Platinum 8173M with Ubuntu 26.04 and GCC 15.2, as the median of 5 runs.

| Operation | Time (ms) |
|---|---:|
| `groupingBy`, 10 keys | 4.85 |
| `groupingBy` + `averaging`, 10 keys | 3.67 |
| `groupingBy` + `averaging`, 1M unique keys | 134.37 |
| `groupingBy` + `averaging`, 1M unique keys, shuffled | 112.44 |
| `partitioningBy` + `averaging`, 10 distinct values | 2.18 |
| `partitioningBy` + `averaging`, 1M distinct values | 2.17 |
| `joining` | 14.07 |
| `counting` | < 0.001 |
| `summingLong` | 0.355 |
| `averaging` | 1.22 |
| `toVector` | 0.625 |
| `toSet`, 1,000 distinct values | 6.20 |
| `toSet`, 1,000 distinct values, shuffled | 44.26 |
| `toList` | 40.22 |
| `map`, `filter`, `map`, `summingLong` | 1.43 |
| `map`, `filter`, `toVector` | 1.62 |
| `filter` keeping a random half, `counting` | 0.652 |
| `map` to string, `filter`, `joining` | 33.96 |
| `map`, `limit(10)`, `toVector` | 0.001 |
| `map`, `filter`, `head` | 0.002 |
| `find`, match halfway | 0.227 |
| `anyMatch`, no match | 0.472 |
| `allMatch`, first element fails | < 0.001 |
| `tail` | 0.002 |
| `max` | 0.618 |
| `min` | 0.926 |
| `UBStream`: `toVector` | 2.33 |
| `UBStream`: `map`, `filter`, `map`, `summingLong` | 4.27 |
| `UBStream`: `map`, `limit(10)`, `toVector` | < 0.001 |
| `UBStream`: `fixed(10)`, `map`, `toVector` | 4.35 |
| `UBStream`: `sliding(10)`, `map`, `toVector` | 11.48 |

## Operations of Stream and UBStream
Time in milliseconds for 1 million elements, as the median of 5 runs, on the two machines above. Almost all of them end with
`sum`, so its row shows what remains without the operation.

| Operation | Mac, `Stream` | Mac, `UBStream` | Xeon, `Stream` | Xeon, `UBStream` |
|---|---:|---:|---:|---:|
| `sum` | 0.072 | 0.071 | 0.354 | 0.525 |
| `count` | < 0.001 | < 0.001 | < 0.001 | < 0.001 |
| `toSet`, 1,000 distinct values, shuffled | 26.85 | 25.25 | 44.91 | 42.08 |
| `takeWhile`, `sum` | 0.182 | 0.382 | 0.679 | 1.60 |
| `takeUntil`, `sum` | 0.183 | 0.282 | 0.670 | 0.919 |
| `skipWhile` leaving out the first half, `sum` | 0.100 | 0.388 | 0.408 | 1.18 |
| `scan`, `sum` | 1.36 | 0.680 | 2.09 | 1.72 |
| `distinctUntilChanged`, every value 10 times, `sum` | 0.483 | 0.294 | 0.957 | 0.541 |
| `peek`, `sum` | 0.128 | 0.383 | 0.747 | 1.62 |
| `index`, `map`, `sum` | 0.760 | 0.476 | 2.69 | 1.60 |
| `defaultIfEmpty`, `sum` | 0.071 | 0.071 | 0.352 | 0.522 |
| `concatWith`, two halves, `sum` | 0.071 | 0.071 | 0.354 | 0.535 |
| `startWith`, two halves, `sum` | 0.072 | 0.072 | 0.353 | 0.515 |
| `zipWith` a second stream, `sum` | 0.504 | 2.57 | 1.77 | 5.83 |
| `repeat(9)` of 100,000 elements, `sum` | 0.071 | 0.070 | 0.216 | 0.474 |
| `range`, `sum` | 0.122 | < 0.001 | 0.836 | 0.234 |
| `generate`, `limit`, `sum` | 0.987 | 1.11 | 1.52 | 2.46 |
| `buffer(10)`, `map`, `sum` | n/a | 1.34 | n/a | 5.10 |
| `buffer(10, 5)`, `map`, `sum` | n/a | 2.04 | n/a | 7.70 |
| `bufferUntil`, groups of 10, `map`, `sum` | n/a | 1.89 | n/a | 3.62 |
| `bufferWhile`, groups of 9, `map`, `sum` | n/a | 0.826 | n/a | 2.95 |

- Operations that only pass elements on, such as `concatWith` or `defaultIfEmpty`, cost almost nothing. `count` without other
  operations only looks at the size of the vector.
- `UBStream` passes on one element at a time and is slower for `takeWhile`, `takeUntil`, `skipWhile`, `peek` and `zipWith`, but
  faster for `scan`, `distinctUntilChanged` and `index`, where chunks do not help.
- For `range` followed by `sum`, Apple clang replaces the loop of `UBStream` with a formula. That does not work with most other
  operations in between: with a `map`, it takes about 0.2 ms on the Mac.
- `zipWith` of `Stream` reads the second stream into memory first, which makes it fast, but needs a stream that ends.
- The `buffer` operations only exist in `UBStream`.
- Results of the windows and buffers vary by up to 20% with GCC, depending on what else is in the same source file.
  `scan`, `index` and `takeUntil` of `UBStream` vary even more, up to a factor of two on the Mac.

## Parallel Streams
Speedup of `parallel()` over the same stream without it, for 1 million elements. Times are elapsed time, as the median of
5 runs. The slow function takes about 12 milliseconds for 1 million elements on the Mac and 70 on the Xeon. The source is
[benchmark_parallel.b.cpp](https://github.com/aalbatross/streams4cpp/blob/main/benchmark/benchmark_parallel.b.cpp).

Apple M4 Pro, 14 cores of which 10 are fast:

| Operation | Sequential (ms) | 2 threads | 4 threads | 8 threads | 14 threads |
|---|---:|---:|---:|---:|---:|
| `map` with a slow function, `sum` | 11.89 | 2.0x | 3.5x | 6.8x | 8.4x |
| `map` with a slow function, `filter`, `toVector` | 6.04 | 1.0x | 1.8x | 3.2x | 3.8x |
| `map` with a slow function, `find`, match at 90% | 3.42 | 0.9x | 1.5x | 2.8x | 4.2x |
| `map` to string, `toVector` | 7.69 | 1.5x | 2.2x | 3.0x | 3.3x |
| `map`, `filter`, `sum` | 0.219 | 1.6x | 2.3x | 3.3x | 3.1x |
| `summingDouble` with a slow function | 11.86 | 1.9x | 3.6x | 6.8x | 8.4x |
| `averaging` | 0.508 | 1.7x | 2.9x | 4.7x | 5.1x |
| `map` to string, `joining` | 12.86 | 1.9x | 3.5x | 6.3x | 8.0x |
| `toSet`, 1,000 distinct values | 6.23 | 1.9x | 3.3x | 5.0x | 5.4x |
| `toSet`, 100,000 distinct values | 39.09 | 0.8x | 0.9x | 1.1x | 1.2x |
| `groupingBy` + `averaging`, 10 keys | 1.80 | 1.9x | 3.6x | 6.4x | 7.5x |
| `groupingBy`, 10 keys | 2.65 | 1.7x | 3.0x | 4.2x | 4.5x |
| `groupingBy` + `averaging`, 1M unique keys | 20.86 | 1.0x | 1.1x | 1.1x | 1.0x |

Intel Xeon Platinum 8173M, 112 threads, GCC 15.2:

| Operation | Sequential (ms) | 2 threads | 4 threads | 8 threads | 112 threads |
|---|---:|---:|---:|---:|---:|
| `map` with a slow function, `sum` | 70.62 | 2.0x | 3.4x | 7.6x | 52.9x |
| `map` with a slow function, `filter`, `toVector` | 74.86 | 1.5x | 2.2x | 3.1x | 16.5x |
| `map` with a slow function, `find`, match at 90% | 41.21 | 1.4x | 2.0x | 2.5x | 37.8x |
| `map` to string, `toVector` | 59.71 | 1.1x | 1.6x | 2.0x | 4.5x |
| `map`, `filter`, `sum` | 1.15 | 0.9x | 1.3x | 1.9x | 2.9x |
| `summingDouble` with a slow function | 69.77 | 1.6x | 2.2x | 3.4x | 55.0x |
| `averaging` | 1.24 | 1.0x | 1.5x | 2.2x | 3.1x |
| `map` to string, `joining` | 34.15 | 1.2x | 1.6x | 2.2x | 7.7x |
| `toSet`, 1,000 distinct values | 32.42 | 1.2x | 1.7x | 2.3x | 3.2x |
| `toSet`, 100,000 distinct values | 75.15 | 0.3x | 0.4x | 0.5x | 0.6x |
| `groupingBy` + `averaging`, 10 keys | 4.32 | 1.0x | 1.2x | 2.1x | 9.5x |
| `groupingBy`, 10 keys | 4.72 | 0.8x | 1.0x | 1.5x | 1.9x |
| `groupingBy` + `averaging`, 1M unique keys | 112.08 | 0.8x | 1.0x | 1.0x | 1.0x |

- Without `parallel()`, the compiler vectorizes the slow function on the Mac if `filter` or `find` follow it, but it does not do so
  for the threads. That halves the sequential time, so two threads gain nothing there.
- Slow functions gain the most. Results that take a lot of memory, such as strings, gain less.
- Large sets are a poor fit: combining them takes longer than filling a single one.
- Combining a million groups takes as long as grouping on one thread, so there is nothing to gain.

Handing the work to other threads takes time, so short computations get slower. In microseconds, with 4 threads:

| Summing | Mac, sequential | Mac, parallel | Xeon, sequential | Xeon, parallel |
|---|---:|---:|---:|---:|
| Slow function, 100 elements | 1.2 | 27.0 | 7.1 | 183 |
| Slow function, 1,000 elements | 11.9 | 31.5 | 71.4 | 183 |
| Slow function, 10,000 elements | 118 | 65.8 | 702 | 553 |
| Slow function, 100,000 elements | 1,182 | 367 | 7,071 | 4,576 |
| Fast function, 100 elements | 0.1 | 21.2 | 0.2 | 185 |
| Fast function, 1,000 elements | 0.3 | 24.9 | 1.4 | 190 |
| Fast function, 10,000 elements | 2.4 | 27.9 | 12.0 | 184 |
| Fast function, 100,000 elements | 22.8 | 34.9 | 115 | 204 |

## Running the Benchmarks
Configure a Release build as described in the [README](../README.md), then run:
```commandline
% cmake --build release/. --target streams4cpp.b
% ./release/benchmark/streams4cpp.b --benchmark_repetitions=5 --benchmark_report_aggregates_only=true
```
And for parallel streams:
```commandline
% cmake --build release/. --target streams4cpp.parallel.b
% ./release/benchmark/streams4cpp.parallel.b --benchmark_repetitions=5 --benchmark_report_aggregates_only=true
```
