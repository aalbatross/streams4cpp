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
| Date | 2026-12-30 |

## Collectors Benchmark Results
Times are CPU time per iteration, as the median of 5 runs. Lower is better.

| Benchmark | Operation | Time (ms) | Elements per second |
|---|---|---:|---:|
| `BM_StreamGroupByOnSingleColumn` | `groupingBy`, 10 keys | 2.46 | 406M |
| `BM_StreamGroupByCascadingWithDuplicates` | `groupingBy` + `averaging`, 10 keys | 1.13 | 882M |
| `BM_StreamGroupByCascadingWithNoDuplicates` | `groupingBy` + `averaging`, 1M unique keys | 17.55 | 57M |
| `BM_StreamGroupByCascadingWithNoDuplicatesShuffled` | `groupingBy` + `averaging`, 1M unique keys, shuffled | 24.37 | 41M |
| `BM_StreamPartitionByCascadingWithDuplicates` | `partitioningBy` + `averaging`, 10 distinct values | 0.545 | 1,834M |
| `BM_StreamPartitionByCascadingWithNoDuplicates` | `partitioningBy` + `averaging`, 1M distinct values | 0.546 | 1,832M |
| `BM_StreamJoiningString` | `joining` | 6.15 | 162M |
| `BM_StreamCounting` | `counting` | < 0.001 | n/a |
| `BM_StreamSumming` | `summingLong` | 0.070 | 14,266M |
| `BM_StreamAveraging` | `averaging` | 0.509 | 1,964M |
| `BM_StreamToVector` | `toVector` | 0.094 | 10,636M |
| `BM_StreamToSet` | `toSet`, 1,000 distinct values | 2.20 | 454M |
| `BM_StreamToSetShuffled` | `toSet`, 1,000 distinct values, shuffled | 25.47 | 39M |
| `BM_StreamToList` | `toList` | 9.87 | 101M |
| `BM_StreamMapFilterMapSumming` | `map`, `filter`, `map`, `summingLong` | 0.584 | 1,713M |
| `BM_StreamMapFilterToVector` | `map`, `filter`, `toVector` | 0.633 | 1,581M |
| `BM_StreamFilterShuffledCounting` | `filter` keeping a random half, `counting` | 0.348 | 2,870M |
| `BM_StreamMapFilterStringJoining` | `map` to string, `filter`, `joining` | 13.08 | 76M |
| `BM_StreamMapLimit` | `map`, `limit(10)`, `toVector` | 0.001 | n/a |
| `BM_StreamMapFilterHead` | `map`, `filter`, `head` | 0.001 | n/a |
| `BM_StreamFindHalfway` | `find`, match halfway | 0.115 | n/a |
| `BM_StreamAnyMatchWithoutMatch` | `anyMatch`, no match | 0.344 | 2,905M |
| `BM_StreamAllMatchFailingFirst` | `allMatch`, first element fails | < 0.001 | n/a |
| `BM_StreamTail` | `tail` | 0.098 | 10,235M |
| `BM_StreamMax` | `max` | 0.215 | 4,650M |
| `BM_StreamMin` | `min` | 0.216 | 4,627M |
| `BM_UBStreamToVector` | `UBStream`: `toVector` | 2.75 | 363M |
| `BM_UBStreamMapFilterMapSumming` | `UBStream`: `map`, `filter`, `map`, `summingLong` | 5.28 | 189M |
| `BM_UBStreamMapLimit` | `UBStream`: `map`, `limit(10)`, `toVector` | < 0.001 | n/a |
| `BM_UBStreamFixedWindowSumming` | `UBStream`: `fixed(10)`, `map`, `toVector` | 2.13 | 470M |
| `BM_UBStreamSlidingWindowSumming` | `UBStream`: `sliding(10)`, `map`, `toVector` | 6.15 | 163M |

`counting` has no meaningful throughput: for a `std::vector` source the compiler can work out the count
without visiting the elements. The operations that
stop reading the source early have none either.

## Improvement Over the Previous Implementation
The previous implementation is the library as of commit `e604b8e`. Both versions were run alternately on the
machine above.

| Operation | Before (ms) | After (ms) | Speedup |
|---|---:|---:|---:|
| `groupingBy`, 10 keys | 10.08 | 2.46 | 4.1x |
| `groupingBy` + `averaging`, 10 keys | 10.97 | 1.13 | 9.7x |
| `groupingBy` + `averaging`, 1M unique keys | 65.24 | 17.55 | 3.7x |
| `groupingBy` + `averaging`, 1M unique keys, shuffled | 190.34 | 24.37 | 7.8x |
| `partitioningBy` + `averaging`, 10 distinct values | 10.12 | 0.545 | 18.6x |
| `partitioningBy` + `averaging`, 1M distinct values | 10.16 | 0.546 | 18.6x |
| `joining` | 23.97 | 6.15 | 3.9x |
| `counting` | 5.61 | < 0.001 | n/a |
| `summingLong` | 5.34 | 0.070 | 76.2x |
| `averaging` | 6.21 | 0.509 | 12.2x |
| `toVector` | 4.88 | 0.094 | 51.9x |
| `toSet`, 1,000 distinct values | 8.93 | 2.20 | 4.1x |
| `toSet`, 1,000 distinct values, shuffled | 29.38 | 25.47 | 1.2x |
| `toList` | 13.19 | 9.87 | 1.3x |
| `map`, `filter`, `map`, `summingLong` | 14.01 | 0.584 | 24.0x |
| `map`, `filter`, `toVector` | 12.54 | 0.633 | 19.8x |
| `filter` keeping a random half, `counting` | 9.76 | 0.348 | 28.0x |
| `map` to string, `filter`, `joining` | 35.49 | 13.08 | 2.7x |
| `map`, `limit(10)`, `toVector` | 6.43 | 0.001 | 5925.9x |
| `map`, `filter`, `head` | 10.54 | 0.001 | 9573.5x |
| `find`, match halfway | 5.25 | 0.115 | 45.6x |
| `anyMatch`, no match | 5.64 | 0.344 | 16.4x |
| `allMatch`, first element fails | 4.92 | < 0.001 | n/a |
| `tail` | 4.86 | 0.098 | 49.8x |
| `max` | 5.44 | 0.215 | 25.3x |
| `min` | 5.39 | 0.216 | 24.9x |
| `UBStream`: `toVector` | 3.59 | 2.75 | 1.3x |
| `UBStream`: `map`, `filter`, `map`, `summingLong` | 13.08 | 5.28 | 2.5x |
| `UBStream`: `map`, `limit(10)`, `toVector` | 5.90 | < 0.001 | n/a |
| `UBStream`: `fixed(10)`, `map`, `toVector` | 15.31 | 2.13 | 7.2x |
| `UBStream`: `sliding(10)`, `map`, `toVector` | 114.12 | 6.15 | 18.6x |

All sources here are vectors. Without intermediate operations `collect` reads them in place. `map`, `filter`,
`limit` and `skip` pass small chunks of elements down the chain, while `sorted`, `distinct` and `reverse` need
all elements first. `UBStream` is meant for sources without an end, so it
passes on every element as soon as it is read instead of waiting for a chunk to fill.

## Results on Linux With GCC
The same comparison on an Intel Xeon Platinum 8173M with Ubuntu 26.04 and GCC 15.2, as the median of 3 runs. The
previous implementation does not compile there without adding a missing `#include <optional>`, which was done for this
comparison.

| Operation | Before (ms) | After (ms) | Speedup |
|---|---:|---:|---:|
| `groupingBy`, 10 keys | 74.97 | 5.08 | 14.8x |
| `groupingBy` + `averaging`, 10 keys | 62.37 | 4.01 | 15.5x |
| `groupingBy` + `averaging`, 1M unique keys | 323.19 | 129.84 | 2.5x |
| `groupingBy` + `averaging`, 1M unique keys, shuffled | 477.15 | 106.81 | 4.5x |
| `partitioningBy` + `averaging`, 10 distinct values | 43.90 | 1.64 | 26.8x |
| `partitioningBy` + `averaging`, 1M distinct values | 40.06 | 1.65 | 24.4x |
| `joining` | 86.67 | 13.29 | 6.5x |
| `counting` | 16.65 | < 0.001 | n/a |
| `summingLong` | 17.92 | 0.353 | 50.8x |
| `averaging` | 19.27 | 1.23 | 15.6x |
| `toVector` | 16.03 | 0.633 | 25.3x |
| `toSet`, 1,000 distinct values | 44.07 | 6.61 | 6.7x |
| `toSet`, 1,000 distinct values, shuffled | 66.63 | 41.56 | 1.6x |
| `toList` | 51.95 | 40.10 | 1.3x |
| `map`, `filter`, `map`, `summingLong` | 38.95 | 2.06 | 18.9x |
| `map`, `filter`, `toVector` | 32.93 | 2.14 | 15.4x |
| `filter` keeping a random half, `counting` | 24.76 | 1.31 | 18.8x |
| `map` to string, `filter`, `joining` | 232.98 | 33.42 | 7.0x |
| `map`, `limit(10)`, `toVector` | 20.03 | 0.003 | 7417.8x |
| `map`, `filter`, `head` | 35.48 | 0.004 | 8064.8x |
| `find`, match halfway | 16.89 | 0.402 | 42.0x |
| `anyMatch`, no match | 18.34 | 0.734 | 25.0x |
| `allMatch`, first element fails | 16.21 | < 0.001 | n/a |
| `tail` | 15.81 | 0.377 | 42.0x |
| `max` | 16.72 | 1.00 | 16.7x |
| `min` | 16.63 | 1.27 | 13.1x |
| `UBStream`: `toVector` | 14.29 | 2.82 | 5.1x |
| `UBStream`: `map`, `filter`, `map`, `summingLong` | 34.66 | 10.42 | 3.3x |
| `UBStream`: `map`, `limit(10)`, `toVector` | 19.29 | < 0.001 | n/a |
| `UBStream`: `fixed(10)`, `map`, `toVector` | 30.91 | 5.26 | 5.9x |
| `UBStream`: `sliding(10)`, `map`, `toVector` | 170.70 | 12.40 | 13.8x |

## Operations of Stream and UBStream
Time in milliseconds for 1 million elements, as the median of 5 runs, on the two machines above. Almost all of them end with
`sum`, so its row shows what remains without the operation.

| Operation | Mac, `Stream` | Mac, `UBStream` | Xeon, `Stream` | Xeon, `UBStream` |
|---|---:|---:|---:|---:|
| `sum` | 0.156 | 0.709 | 0.803 | 1.89 |
| `count` | 0.100 | 0.699 | 0.353 | 1.67 |
| `toSet`, 1,000 distinct values, shuffled | 25.68 | 26.42 | 43.44 | 44.84 |
| `takeWhile`, `sum` | 0.276 | 0.969 | 1.15 | 2.55 |
| `takeUntil`, `sum` | 0.282 | 1.22 | 1.34 | 3.08 |
| `skipWhile` leaving out the first half, `sum` | 0.203 | 0.960 | 0.745 | 2.46 |
| `scan`, `sum` | 1.43 | 1.65 | 2.77 | 2.57 |
| `distinctUntilChanged`, every value 10 times, `sum` | 0.642 | 1.01 | 1.21 | 2.25 |
| `peek`, `sum` | 0.224 | 1.14 | 1.20 | 2.74 |
| `index`, `map`, `sum` | 1.97 | 2.21 | 3.52 | 5.43 |
| `defaultIfEmpty`, `sum` | 0.160 | 1.35 | 0.830 | 3.83 |
| `concatWith`, two halves, `sum` | 0.159 | 1.26 | 0.798 | 3.45 |
| `startWith`, two halves, `sum` | 0.160 | 1.26 | 0.798 | 3.43 |
| `zipWith` a second stream, `sum` | 0.528 | 3.71 | 2.33 | 10.82 |
| `repeat(9)` of 100,000 elements, `sum` | 0.162 | 1.48 | 0.589 | 3.86 |
| `range`, `sum` | 0.116 | 1.74 | 1.06 | 2.47 |
| `generate`, `limit`, `sum` | 0.950 | 1.42 | 1.69 | 3.66 |
| `buffer(10)`, `map`, `sum` | n/a | 2.57 | n/a | 7.14 |
| `buffer(10, 5)`, `map`, `sum` | n/a | 3.11 | n/a | 10.86 |
| `bufferUntil`, groups of 10, `map`, `sum` | n/a | 1.86 | n/a | 6.29 |
| `bufferWhile`, groups of 9, `map`, `sum` | n/a | 1.73 | n/a | 5.38 |

- `UBStream` passes on one element at a time. Most operations add up to 2 nanoseconds per element on the Mac and up to 4 on the
  Xeon, and less with `Stream`. With slower functions than these, the difference hardly matters.
- `zipWith` of `Stream` reads the second stream into memory first, which makes it fast, but needs a stream that ends.
- The `buffer` operations only exist in `UBStream`.
- Results of the windows and buffers vary by up to 20% with GCC, depending on what else is in the same source file.

## Parallel Streams
Speedup of `parallel()` over the same stream without it, for 1 million elements. Times are elapsed time, as the median of
5 runs. The slow function takes about 12 nanoseconds per element on the Mac and 70 on the Xeon. The source is
[benchmark_parallel.b.cpp](https://github.com/aalbatross/streams4cpp/blob/main/benchmark/benchmark_parallel.b.cpp).

Apple M4 Pro, 14 cores of which 10 are fast:

| Operation | Sequential (ms) | 2 threads | 4 threads | 8 threads | 14 threads |
|---|---:|---:|---:|---:|---:|
| `map` with a slow function, `sum` | 12.17 | 2.0x | 3.6x | 6.9x | 8.4x |
| `map` with a slow function, `filter`, `toVector` | 11.94 | 1.9x | 3.5x | 6.3x | 7.5x |
| `map` with a slow function, `find`, match at 90% | 6.85 | 1.7x | 3.0x | 5.5x | 8.4x |
| `map` to string, `toVector` | 7.66 | 1.5x | 2.2x | 3.0x | 3.2x |
| `map`, `filter`, `sum` | 0.438 | 1.7x | 2.8x | 4.3x | 4.4x |
| `summingDouble` with a slow function | 11.86 | 1.9x | 3.6x | 6.8x | 8.3x |
| `averaging` | 0.508 | 1.7x | 2.9x | 4.6x | 5.0x |
| `map` to string, `joining` | 12.56 | 1.9x | 3.4x | 6.1x | 7.7x |
| `toSet`, 1,000 distinct values | 5.97 | 1.8x | 3.0x | 4.4x | 4.8x |
| `toSet`, 100,000 distinct values | 33.85 | 0.7x | 0.8x | 0.9x | 1.0x |
| `groupingBy` + `averaging`, 10 keys | 1.80 | 1.9x | 3.6x | 6.4x | 7.7x |
| `groupingBy`, 10 keys | 2.61 | 1.8x | 3.1x | 4.7x | 5.1x |
| `groupingBy` + `averaging`, 1M unique keys | 20.65 | 1.0x | 1.0x | 1.1x | 1.1x |

Intel Xeon Platinum 8173M, 112 threads, GCC 15.2:

| Operation | Sequential (ms) | 2 threads | 4 threads | 8 threads | 112 threads |
|---|---:|---:|---:|---:|---:|
| `map` with a slow function, `sum` | 72.01 | 2.0x | 3.8x | 6.5x | 49.4x |
| `map` with a slow function, `filter`, `toVector` | 80.00 | 1.6x | 2.1x | 3.2x | 17.6x |
| `map` with a slow function, `find`, match at 90% | 41.65 | 1.3x | 2.1x | 2.6x | 32.3x |
| `map` to string, `toVector` | 66.53 | 1.7x | 2.1x | 2.6x | 5.9x |
| `map`, `filter`, `sum` | 1.55 | 1.1x | 1.5x | 2.3x | 4.3x |
| `summingDouble` with a slow function | 69.71 | 1.5x | 2.6x | 3.4x | 56.0x |
| `averaging` | 1.22 | 1.1x | 1.5x | 2.2x | 3.4x |
| `map` to string, `joining` | 32.01 | 1.1x | 1.5x | 2.0x | 7.6x |
| `toSet`, 1,000 distinct values | 33.11 | 1.5x | 1.9x | 2.3x | 3.3x |
| `toSet`, 100,000 distinct values | 76.78 | 0.4x | 0.4x | 0.6x | 0.6x |
| `groupingBy` + `averaging`, 10 keys | 4.40 | 0.9x | 1.2x | 2.0x | 9.6x |
| `groupingBy`, 10 keys | 4.68 | 0.9x | 1.2x | 1.4x | 1.9x |
| `groupingBy` + `averaging`, 1M unique keys | 94.15 | 0.9x | 0.8x | 0.9x | 0.9x |

- Slow functions gain the most. Results that take a lot of memory, such as strings, gain less.
- Large sets are a poor fit: combining them takes longer than filling a single one.
- Combining a million groups takes as long as grouping on one thread, so there is nothing to gain.

Handing the work to other threads takes time, so short computations get slower. In microseconds, with 4 threads:

| Summing | Mac, sequential | Mac, parallel | Xeon, sequential | Xeon, parallel |
|---|---:|---:|---:|---:|
| Slow function, 100 elements | 1.3 | 28.8 | 7.2 | 185 |
| Slow function, 1,000 elements | 12.0 | 32.1 | 70.4 | 187 |
| Slow function, 10,000 elements | 120 | 68.8 | 714 | 573 |
| Slow function, 100,000 elements | 1,194 | 369 | 7,131 | 3,917 |
| Fast function, 100 elements | 0.2 | 26.3 | 0.4 | 182 |
| Fast function, 1,000 elements | 0.6 | 27.4 | 1.7 | 190 |
| Fast function, 10,000 elements | 4.5 | 29.3 | 14.3 | 188 |
| Fast function, 100,000 elements | 45.4 | 39.7 | 146 | 216 |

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
