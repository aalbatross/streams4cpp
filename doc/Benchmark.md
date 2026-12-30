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
| `BM_StreamGroupByOnSingleColumn` | `groupingBy`, 10 keys | 2.21 | 453M |
| `BM_StreamGroupByCascadingWithDuplicates` | `groupingBy` + `averaging`, 10 keys | 1.07 | 935M |
| `BM_StreamGroupByCascadingWithNoDuplicates` | `groupingBy` + `averaging`, 1M unique keys | 15.97 | 63M |
| `BM_StreamGroupByCascadingWithNoDuplicatesShuffled` | `groupingBy` + `averaging`, 1M unique keys, shuffled | 24.28 | 41M |
| `BM_StreamPartitionByCascadingWithDuplicates` | `partitioningBy` + `averaging`, 10 distinct values | 0.509 | 1,966M |
| `BM_StreamPartitionByCascadingWithNoDuplicates` | `partitioningBy` + `averaging`, 1M distinct values | 0.512 | 1,954M |
| `BM_StreamJoiningString` | `joining` | 5.88 | 170M |
| `BM_StreamCounting` | `counting` | < 0.001 | n/a |
| `BM_StreamSumming` | `summingLong` | 0.066 | 15,232M |
| `BM_StreamAveraging` | `averaging` | 0.501 | 1,994M |
| `BM_StreamToVector` | `toVector` | 0.086 | 11,569M |
| `BM_StreamToSet` | `toSet`, 1,000 distinct values | 2.36 | 424M |
| `BM_StreamToSetShuffled` | `toSet`, 1,000 distinct values, shuffled | 25.28 | 40M |
| `BM_StreamToList` | `toList` | 9.37 | 107M |
| `BM_StreamMapFilterMapSumming` | `map`, `filter`, `map`, `summingLong` | 0.435 | 2,299M |
| `BM_StreamMapFilterToVector` | `map`, `filter`, `toVector` | 0.487 | 2,053M |
| `BM_StreamFilterShuffledCounting` | `filter` keeping a random half, `counting` | 0.230 | 4,347M |
| `BM_StreamMapFilterStringJoining` | `map` to string, `filter`, `joining` | 11.27 | 89M |
| `BM_StreamMapLimit` | `map`, `limit(10)`, `toVector` | < 0.001 | n/a |
| `BM_StreamMapFilterHead` | `map`, `filter`, `head` | 0.001 | n/a |
| `BM_StreamFindHalfway` | `find`, match halfway | 0.058 | n/a |
| `BM_StreamAnyMatchWithoutMatch` | `anyMatch`, no match | 0.105 | 9,496M |
| `BM_StreamAllMatchFailingFirst` | `allMatch`, first element fails | < 0.001 | n/a |
| `BM_StreamTail` | `tail` | < 0.001 | n/a |
| `BM_StreamMax` | `max` | 0.116 | 8,586M |
| `BM_StreamMin` | `min` | 0.117 | 8,566M |
| `BM_UBStreamToVector` | `UBStream`: `toVector` | 1.75 | 570M |
| `BM_UBStreamMapFilterMapSumming` | `UBStream`: `map`, `filter`, `map`, `summingLong` | 2.90 | 344M |
| `BM_UBStreamMapLimit` | `UBStream`: `map`, `limit(10)`, `toVector` | < 0.001 | n/a |
| `BM_UBStreamFixedWindowSumming` | `UBStream`: `fixed(10)`, `map`, `toVector` | 1.13 | 884M |
| `BM_UBStreamSlidingWindowSumming` | `UBStream`: `sliding(10)`, `map`, `toVector` | 4.64 | 215M |

`counting` and `tail` have no meaningful throughput: for a `std::vector` source they do not have to visit the elements. The
operations that stop reading the source early have none either.

## Improvement Over the Previous Implementation
The previous implementation is the library as of commit `e604b8e`. Both versions were run alternately on the
machine above.

| Operation | Before (ms) | After (ms) | Speedup |
|---|---:|---:|---:|
| `groupingBy`, 10 keys | 10.08 | 2.21 | 4.6x |
| `groupingBy` + `averaging`, 10 keys | 10.97 | 1.07 | 10.3x |
| `groupingBy` + `averaging`, 1M unique keys | 65.24 | 15.97 | 4.1x |
| `groupingBy` + `averaging`, 1M unique keys, shuffled | 190.34 | 24.28 | 7.8x |
| `partitioningBy` + `averaging`, 10 distinct values | 10.12 | 0.509 | 19.9x |
| `partitioningBy` + `averaging`, 1M distinct values | 10.16 | 0.512 | 19.9x |
| `joining` | 23.97 | 5.88 | 4.1x |
| `counting` | 5.61 | < 0.001 | n/a |
| `summingLong` | 5.34 | 0.066 | 81.3x |
| `averaging` | 6.21 | 0.501 | 12.4x |
| `toVector` | 4.88 | 0.086 | 56.5x |
| `toSet`, 1,000 distinct values | 8.93 | 2.36 | 3.8x |
| `toSet`, 1,000 distinct values, shuffled | 29.38 | 25.28 | 1.2x |
| `toList` | 13.19 | 9.37 | 1.4x |
| `map`, `filter`, `map`, `summingLong` | 14.01 | 0.435 | 32.2x |
| `map`, `filter`, `toVector` | 12.54 | 0.487 | 25.7x |
| `filter` keeping a random half, `counting` | 9.76 | 0.230 | 42.4x |
| `map` to string, `filter`, `joining` | 35.49 | 11.27 | 3.1x |
| `map`, `limit(10)`, `toVector` | 6.43 | < 0.001 | n/a |
| `map`, `filter`, `head` | 10.54 | 0.001 | 12583.7x |
| `find`, match halfway | 5.25 | 0.058 | 89.9x |
| `anyMatch`, no match | 5.64 | 0.105 | 53.6x |
| `allMatch`, first element fails | 4.92 | < 0.001 | n/a |
| `tail` | 4.86 | < 0.001 | n/a |
| `max` | 5.44 | 0.116 | 46.7x |
| `min` | 5.39 | 0.117 | 46.2x |
| `UBStream`: `toVector` | 3.59 | 1.75 | 2.0x |
| `UBStream`: `map`, `filter`, `map`, `summingLong` | 13.08 | 2.90 | 4.5x |
| `UBStream`: `map`, `limit(10)`, `toVector` | 5.90 | < 0.001 | n/a |
| `UBStream`: `fixed(10)`, `map`, `toVector` | 15.31 | 1.13 | 13.5x |
| `UBStream`: `sliding(10)`, `map`, `toVector` | 114.12 | 4.64 | 24.6x |

All sources here are vectors, which `Stream` reads in place. `map` and `filter` pass small chunks of elements down the chain,
while `sorted`, `distinct` and `reverse` need all elements first. `UBStream` is meant for sources without an end, so it
passes on every element as soon as it is read instead of waiting for a chunk to fill. The operations are part of the type of
a stream, so the compiler can optimize a chain as a whole. Storing a chain as `Stream<T, S>` or
`UBStream<T, S, BASE>` gives up some of that, see the
[User Guide](UserGuide.md).

## Results on Linux With GCC
The same comparison on an Intel Xeon Platinum 8173M with Ubuntu 26.04 and GCC 15.2, as the median of 3 runs. The
previous implementation does not compile there without adding a missing `#include <optional>`, which was done for this
comparison.

| Operation | Before (ms) | After (ms) | Speedup |
|---|---:|---:|---:|
| `groupingBy`, 10 keys | 74.97 | 5.07 | 14.8x |
| `groupingBy` + `averaging`, 10 keys | 62.37 | 3.69 | 16.9x |
| `groupingBy` + `averaging`, 1M unique keys | 323.19 | 84.84 | 3.8x |
| `groupingBy` + `averaging`, 1M unique keys, shuffled | 477.15 | 116.89 | 4.1x |
| `partitioningBy` + `averaging`, 10 distinct values | 43.90 | 2.12 | 20.7x |
| `partitioningBy` + `averaging`, 1M distinct values | 40.06 | 2.24 | 17.9x |
| `joining` | 86.67 | 13.54 | 6.4x |
| `counting` | 16.65 | < 0.001 | n/a |
| `summingLong` | 17.92 | 0.349 | 51.3x |
| `averaging` | 19.27 | 1.25 | 15.4x |
| `toVector` | 16.03 | 0.622 | 25.8x |
| `toSet`, 1,000 distinct values | 44.07 | 6.88 | 6.4x |
| `toSet`, 1,000 distinct values, shuffled | 66.63 | 44.72 | 1.5x |
| `toList` | 51.95 | 39.71 | 1.3x |
| `map`, `filter`, `map`, `summingLong` | 38.95 | 1.47 | 26.5x |
| `map`, `filter`, `toVector` | 32.93 | 1.64 | 20.1x |
| `filter` keeping a random half, `counting` | 24.76 | 0.931 | 26.6x |
| `map` to string, `filter`, `joining` | 232.98 | 33.07 | 7.0x |
| `map`, `limit(10)`, `toVector` | 20.03 | 0.001 | 20372.2x |
| `map`, `filter`, `head` | 35.48 | 0.003 | 14176.8x |
| `find`, match halfway | 16.89 | 0.225 | 75.2x |
| `anyMatch`, no match | 18.34 | 0.474 | 38.7x |
| `allMatch`, first element fails | 16.21 | < 0.001 | n/a |
| `tail` | 15.81 | 0.002 | 10284.9x |
| `max` | 16.72 | 0.631 | 26.5x |
| `min` | 16.63 | 0.945 | 17.6x |
| `UBStream`: `toVector` | 14.29 | 2.39 | 6.0x |
| `UBStream`: `map`, `filter`, `map`, `summingLong` | 34.66 | 4.34 | 8.0x |
| `UBStream`: `map`, `limit(10)`, `toVector` | 19.29 | < 0.001 | n/a |
| `UBStream`: `fixed(10)`, `map`, `toVector` | 30.91 | 5.34 | 5.8x |
| `UBStream`: `sliding(10)`, `map`, `toVector` | 170.70 | 10.46 | 16.3x |

## Operations of Stream and UBStream
Time in milliseconds for 1 million elements, as the median of 5 runs, on the two machines above. Almost all of them end with
`sum`, so its row shows what remains without the operation.

| Operation | Mac, `Stream` | Mac, `UBStream` | Xeon, `Stream` | Xeon, `UBStream` |
|---|---:|---:|---:|---:|
| `sum` | 0.066 | 0.065 | 0.350 | 0.508 |
| `count` | < 0.001 | < 0.001 | < 0.001 | < 0.001 |
| `toSet`, 1,000 distinct values, shuffled | 25.52 | 26.23 | 44.11 | 42.48 |
| `takeWhile`, `sum` | 0.170 | 0.352 | 0.686 | 1.58 |
| `takeUntil`, `sum` | 0.197 | 0.264 | 0.684 | 0.622 |
| `skipWhile` leaving out the first half, `sum` | 0.093 | 0.362 | 0.409 | 1.24 |
| `scan`, `sum` | 1.32 | 0.375 | 2.06 | 1.66 |
| `distinctUntilChanged`, every value 10 times, `sum` | 0.443 | 0.277 | 1.39 | 0.518 |
| `peek`, `sum` | 0.119 | 0.356 | 0.733 | 1.60 |
| `index`, `map`, `sum` | 0.757 | 1.07 | 2.67 | 1.62 |
| `defaultIfEmpty`, `sum` | 0.066 | 0.067 | 0.353 | 0.539 |
| `concatWith`, two halves, `sum` | 0.066 | 0.066 | 0.352 | 0.528 |
| `startWith`, two halves, `sum` | 0.067 | 0.067 | 0.353 | 0.538 |
| `zipWith` a second stream, `sum` | 0.428 | 2.43 | 1.80 | 5.88 |
| `repeat(9)` of 100,000 elements, `sum` | 0.066 | 0.066 | 0.253 | 0.487 |
| `range`, `sum` | 0.115 | 1.71 | 0.867 | 2.51 |
| `generate`, `limit`, `sum` | 0.915 | 1.03 | 1.54 | 2.49 |
| `buffer(10)`, `map`, `sum` | n/a | 1.25 | n/a | 5.81 |
| `buffer(10, 5)`, `map`, `sum` | n/a | 1.87 | n/a | 7.90 |
| `bufferUntil`, groups of 10, `map`, `sum` | n/a | 1.79 | n/a | 3.66 |
| `bufferWhile`, groups of 9, `map`, `sum` | n/a | 0.802 | n/a | 3.30 |

- Operations that only pass elements on, such as `concatWith` or `defaultIfEmpty`, cost almost nothing. `count` without other
  operations only looks at the size of the vector.
- `UBStream` passes on one element at a time and is slower for `takeWhile`, `skipWhile`, `peek`, `zipWith` and `range`, but as fast or
  faster for `scan`, `takeUntil` and `distinctUntilChanged`, where chunks do not help.
- `zipWith` of `Stream` reads the second stream into memory first, which makes it fast, but needs a stream that ends.
- The `buffer` operations only exist in `UBStream`.
- Results of the windows and buffers vary by up to 20% with GCC, depending on what else is in the same source file.

## Parallel Streams
Speedup of `parallel()` over the same stream without it, for 1 million elements. Times are elapsed time, as the median of
5 runs. The slow function takes about 12 milliseconds for 1 million elements on the Mac and 70 on the Xeon. The source is
[benchmark_parallel.b.cpp](https://github.com/aalbatross/streams4cpp/blob/main/benchmark/benchmark_parallel.b.cpp).

Apple M4 Pro, 14 cores of which 10 are fast:

| Operation | Sequential (ms) | 2 threads | 4 threads | 8 threads | 14 threads |
|---|---:|---:|---:|---:|---:|
| `map` with a slow function, `sum` | 11.98 | 2.0x | 3.5x | 6.9x | 8.4x |
| `map` with a slow function, `filter`, `toVector` | 6.12 | 1.0x | 1.8x | 3.3x | 3.9x |
| `map` with a slow function, `find`, match at 90% | 3.38 | 0.8x | 1.5x | 2.7x | 4.1x |
| `map` to string, `toVector` | 7.34 | 1.5x | 2.1x | 2.8x | 3.1x |
| `map`, `filter`, `sum` | 0.360 | 1.6x | 2.5x | 3.8x | 4.1x |
| `summingDouble` with a slow function | 11.91 | 1.9x | 3.6x | 6.8x | 8.4x |
| `averaging` | 0.505 | 1.7x | 2.9x | 4.7x | 5.1x |
| `map` to string, `joining` | 12.24 | 1.9x | 3.4x | 6.1x | 7.7x |
| `toSet`, 1,000 distinct values | 6.12 | 1.9x | 3.1x | 4.6x | 4.9x |
| `toSet`, 100,000 distinct values | 35.77 | 0.8x | 0.8x | 1.0x | 1.1x |
| `groupingBy` + `averaging`, 10 keys | 1.78 | 1.9x | 3.6x | 6.3x | 7.5x |
| `groupingBy`, 10 keys | 2.62 | 1.8x | 3.0x | 4.3x | 4.6x |
| `groupingBy` + `averaging`, 1M unique keys | 19.24 | 1.0x | 1.0x | 1.0x | 1.0x |

Intel Xeon Platinum 8173M, 112 threads, GCC 15.2:

| Operation | Sequential (ms) | 2 threads | 4 threads | 8 threads | 112 threads |
|---|---:|---:|---:|---:|---:|
| `map` with a slow function, `sum` | 70.07 | 1.9x | 3.8x | 7.6x | 50.9x |
| `map` with a slow function, `filter`, `toVector` | 81.32 | 1.5x | 2.5x | 3.2x | 17.4x |
| `map` with a slow function, `find`, match at 90% | 41.36 | 1.3x | 2.0x | 2.4x | 38.5x |
| `map` to string, `toVector` | 70.27 | 1.1x | 2.0x | 2.4x | 5.4x |
| `map`, `filter`, `sum` | 1.14 | 0.9x | 1.3x | 2.0x | 3.0x |
| `summingDouble` with a slow function | 73.91 | 1.8x | 2.5x | 3.1x | 58.2x |
| `averaging` | 1.22 | 0.9x | 1.5x | 2.2x | 2.6x |
| `map` to string, `joining` | 33.41 | 1.2x | 1.6x | 2.1x | 7.7x |
| `toSet`, 1,000 distinct values | 34.63 | 1.3x | 2.0x | 2.4x | 3.2x |
| `toSet`, 100,000 distinct values | 76.48 | 0.5x | 0.5x | 0.4x | 0.6x |
| `groupingBy` + `averaging`, 10 keys | 4.25 | 1.0x | 1.2x | 1.9x | 8.6x |
| `groupingBy`, 10 keys | 4.66 | 0.8x | 1.1x | 1.5x | 1.9x |
| `groupingBy` + `averaging`, 1M unique keys | 103.73 | 0.9x | 0.9x | 0.9x | 1.0x |

- Without `parallel()`, the compiler vectorizes the slow function on the Mac if `filter` or `find` follow it, but it does not do so
  for the threads. That halves the sequential time, so two threads gain nothing there.
- Slow functions gain the most. Results that take a lot of memory, such as strings, gain less.
- Large sets are a poor fit: combining them takes longer than filling a single one.
- Combining a million groups takes as long as grouping on one thread, so there is nothing to gain.

Handing the work to other threads takes time, so short computations get slower. In microseconds, with 4 threads:

| Summing | Mac, sequential | Mac, parallel | Xeon, sequential | Xeon, parallel |
|---|---:|---:|---:|---:|
| Slow function, 100 elements | 1.2 | 28.6 | 7.4 | 183 |
| Slow function, 1,000 elements | 11.9 | 31.8 | 69.6 | 182 |
| Slow function, 10,000 elements | 118 | 67.0 | 714 | 561 |
| Slow function, 100,000 elements | 1,192 | 367 | 7,023 | 4,899 |
| Fast function, 100 elements | 0.1 | 21.1 | 0.2 | 181 |
| Fast function, 1,000 elements | 0.4 | 25.8 | 1.3 | 189 |
| Fast function, 10,000 elements | 3.7 | 28.7 | 11.9 | 185 |
| Fast function, 100,000 elements | 37.4 | 37.4 | 111 | 206 |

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
