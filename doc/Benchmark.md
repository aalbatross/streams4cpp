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
| Date | 2027-01-01 |

## Collectors Benchmark Results
Times are CPU time per iteration, as the median of 5 runs. Lower is better.

| Benchmark | Operation | Time (ms) | Elements per second |
|---|---|---:|---:|
| `BM_StreamGroupByOnSingleColumn` | `groupingBy`, 10 keys | 2.33 | 429M |
| `BM_StreamGroupByCascadingWithDuplicates` | `groupingBy` + `averaging`, 10 keys | 1.15 | 867M |
| `BM_StreamGroupByCascadingWithNoDuplicates` | `groupingBy` + `averaging`, 1M unique keys | 16.62 | 60M |
| `BM_StreamGroupByCascadingWithNoDuplicatesShuffled` | `groupingBy` + `averaging`, 1M unique keys, shuffled | 23.72 | 42M |
| `BM_StreamPartitionByCascadingWithDuplicates` | `partitioningBy` + `averaging`, 10 distinct values | 0.531 | 1,883M |
| `BM_StreamPartitionByCascadingWithNoDuplicates` | `partitioningBy` + `averaging`, 1M distinct values | 0.535 | 1,869M |
| `BM_StreamJoiningString` | `joining` | 5.93 | 169M |
| `BM_StreamCounting` | `counting` | < 0.001 | n/a |
| `BM_StreamSumming` | `summingLong` | 0.068 | 14,795M |
| `BM_StreamAveraging` | `averaging` | 0.498 | 2,010M |
| `BM_StreamToVector` | `toVector` | 0.090 | 11,058M |
| `BM_StreamToSet` | `toSet`, 1,000 distinct values | 1.20 | 836M |
| `BM_StreamToSetShuffled` | `toSet`, 1,000 distinct values, shuffled | 1.20 | 837M |
| `BM_StreamToList` | `toList` | 9.73 | 103M |
| `BM_StreamMapFilterMapSumming` | `map`, `filter`, `map`, `summingLong` | 0.314 | 3,182M |
| `BM_StreamMapFilterToVector` | `map`, `filter`, `toVector` | 0.359 | 2,785M |
| `BM_StreamFilterShuffledCounting` | `filter` keeping a random half, `counting` | 0.070 | 14,334M |
| `BM_StreamMapFilterStringJoining` | `map` to string, `filter`, `joining` | 11.73 | 85M |
| `BM_StreamMapLimit` | `map`, `limit(10)`, `toVector` | < 0.001 | n/a |
| `BM_StreamMapFilterHead` | `map`, `filter`, `head` | 0.001 | n/a |
| `BM_StreamFindHalfway` | `find`, match halfway | 0.060 | n/a |
| `BM_StreamAnyMatchWithoutMatch` | `anyMatch`, no match | 0.110 | 9,118M |
| `BM_StreamAllMatchFailingFirst` | `allMatch`, first element fails | < 0.001 | n/a |
| `BM_StreamTail` | `tail` | < 0.001 | n/a |
| `BM_StreamMax` | `max` | 0.115 | 8,695M |
| `BM_StreamMin` | `min` | 0.115 | 8,687M |
| `BM_UBStreamToVector` | `UBStream`: `toVector` | 1.72 | 581M |
| `BM_UBStreamFilterShuffledToVector` | `UBStream`: `filter` keeping a random half, `toVector` | 0.421 | 2,378M |
| `BM_UBStreamMapFilterMapSumming` | `UBStream`: `map`, `filter`, `map`, `summingLong` | 0.211 | 4,747M |
| `BM_UBStreamMapLimit` | `UBStream`: `map`, `limit(10)`, `toVector` | < 0.001 | n/a |
| `BM_UBStreamFixedWindowSumming` | `UBStream`: `fixed(10)`, `map`, `toVector` | 1.09 | 917M |
| `BM_UBStreamSlidingWindowSumming` | `UBStream`: `sliding(10)`, `map`, `toVector` | 4.19 | 239M |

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
| `groupingBy`, 10 keys | 4.99 |
| `groupingBy` + `averaging`, 10 keys | 3.84 |
| `groupingBy` + `averaging`, 1M unique keys | 81.35 |
| `groupingBy` + `averaging`, 1M unique keys, shuffled | 102.75 |
| `partitioningBy` + `averaging`, 10 distinct values | 1.55 |
| `partitioningBy` + `averaging`, 1M distinct values | 2.05 |
| `joining` | 11.32 |
| `counting` | < 0.001 |
| `summingLong` | 0.308 |
| `averaging` | 1.15 |
| `toVector` | 0.608 |
| `toSet`, 1,000 distinct values | 1.22 |
| `toSet`, 1,000 distinct values, shuffled | 1.26 |
| `toList` | 37.96 |
| `map`, `filter`, `map`, `summingLong` | 0.997 |
| `map`, `filter`, `toVector` | 1.15 |
| `filter` keeping a random half, `counting` | 0.581 |
| `map` to string, `filter`, `joining` | 31.77 |
| `map`, `limit(10)`, `toVector` | 0.001 |
| `map`, `filter`, `head` | 0.003 |
| `find`, match halfway | 0.197 |
| `anyMatch`, no match | 0.397 |
| `allMatch`, first element fails | < 0.001 |
| `tail` | 0.001 |
| `max` | 0.578 |
| `min` | 0.865 |
| `UBStream`: `toVector` | 2.22 |
| `UBStream`: `filter` keeping a random half, `toVector` | 1.12 |
| `UBStream`: `map`, `filter`, `map`, `summingLong` | 1.16 |
| `UBStream`: `map`, `limit(10)`, `toVector` | < 0.001 |
| `UBStream`: `fixed(10)`, `map`, `toVector` | 3.92 |
| `UBStream`: `sliding(10)`, `map`, `toVector` | 10.55 |

## Operations of Stream and UBStream
Time in milliseconds for 1 million elements, as the median of 5 runs, on the two machines above. Almost all of them end with
`sum`, so its row shows what remains without the operation.

| Operation | Mac, `Stream` | Mac, `UBStream` | Xeon, `Stream` | Xeon, `UBStream` |
|---|---:|---:|---:|---:|
| `sum` | 0.069 | 0.068 | 0.308 | 0.308 |
| `count` | < 0.001 | < 0.001 | < 0.001 | < 0.001 |
| `toSet`, 1,000 distinct values, shuffled | 1.21 | 1.22 | 1.27 | 0.930 |
| `takeWhile`, `sum` | 0.165 | 0.245 | 0.598 | 0.578 |
| `takeUntil`, `sum` | 0.180 | 0.286 | 0.641 | 0.866 |
| `skipWhile` leaving out the first half, `sum` | 0.103 | 0.335 | 0.352 | 0.873 |
| `scan`, `sum` | 1.31 | 0.263 | 1.97 | 0.567 |
| `distinctUntilChanged`, every value 10 times, `sum` | 0.472 | 0.118 | 1.30 | 0.894 |
| `peek`, `sum` | 0.124 | 0.072 | 0.721 | 0.566 |
| `index`, `map`, `sum` | 0.739 | 0.183 | 2.57 | 0.514 |
| `defaultIfEmpty`, `sum` | 0.069 | 0.069 | 0.316 | 0.308 |
| `concatWith`, two halves, `sum` | 0.069 | 0.068 | 0.308 | 0.444 |
| `startWith`, two halves, `sum` | 0.069 | 0.068 | 0.359 | 0.509 |
| `zipWith` a second stream, `sum` | 0.447 | 2.52 | 1.72 | 5.50 |
| `repeat(9)` of 100,000 elements, `sum` | 0.069 | 0.068 | 0.218 | 0.439 |
| `range`, `sum` | 0.117 | < 0.001 | 0.794 | 0.217 |
| `generate`, `limit`, `sum` | 0.954 | 1.09 | 1.43 | 2.33 |
| `buffer(10)`, `map`, `sum` | n/a | 1.09 | n/a | 5.06 |
| `buffer(10, 5)`, `map`, `sum` | n/a | 1.63 | n/a | 7.35 |
| `bufferUntil`, groups of 10, `map`, `sum` | n/a | 0.664 | n/a | 3.88 |
| `bufferWhile`, groups of 9, `map`, `sum` | n/a | 0.600 | n/a | 3.47 |

- Operations that only pass elements on, such as `concatWith` or `defaultIfEmpty`, cost almost nothing. `count` without other
  operations only looks at the size of the vector.
- `UBStream` passes on one element at a time. On the Mac it is slower for `takeWhile`, `takeUntil`, `skipWhile` and `zipWith`, but
  faster for `peek`, `scan`, `distinctUntilChanged` and `index`, where chunks do not help.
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
| `map` with a slow function, `sum` | 11.43 | 2.0x | 3.6x | 6.8x | 8.3x |
| `map` with a slow function, `filter`, `toVector` | 11.86 | 1.9x | 3.5x | 6.3x | 7.6x |
| `map` with a slow function, `find`, match at 90% | 6.81 | 1.7x | 3.0x | 5.5x | 7.9x |
| `map` to string, `toVector` | 7.85 | 1.4x | 2.2x | 2.9x | 3.2x |
| `map`, `filter`, `sum` | 0.171 | 1.5x | 2.2x | 3.0x | 2.5x |
| `summingDouble` with a slow function | 11.91 | 1.9x | 3.5x | 6.8x | 8.3x |
| `averaging` | 0.509 | 1.7x | 2.9x | 4.8x | 5.2x |
| `map` to string, `joining` | 12.92 | 1.9x | 3.4x | 6.1x | 7.5x |
| `toSet`, 1,000 distinct values | 0.518 | 1.5x | 2.3x | 3.0x | 2.8x |
| `toSet`, 100,000 distinct values | 19.52 | 1.5x | 2.3x | 3.3x | 4.1x |
| `groupingBy` + `averaging`, 10 keys | 1.88 | 1.9x | 3.6x | 6.3x | 7.6x |
| `groupingBy`, 10 keys | 2.64 | 1.8x | 3.1x | 4.6x | 5.1x |
| `groupingBy` + `averaging`, 1M unique keys | 20.72 | 1.0x | 1.0x | 1.2x | 1.0x |
| `map`, `sorted`, `toVector` | 15.89 | 1.8x | 3.2x | 5.4x | 5.0x |
| `map`, `distinct`, `toVector`, 100,000 distinct values | 13.85 | 1.6x | 2.6x | 4.2x | 3.9x |

Intel Xeon Platinum 8173M, 112 threads, GCC 15.2:

| Operation | Sequential (ms) | 2 threads | 4 threads | 8 threads | 112 threads |
|---|---:|---:|---:|---:|---:|
| `map` with a slow function, `sum` | 65.76 | 2.0x | 3.8x | 7.3x | 53.4x |
| `map` with a slow function, `filter`, `toVector` | 75.81 | 1.6x | 2.4x | 3.3x | 15.7x |
| `map` with a slow function, `find`, match at 90% | 39.21 | 1.3x | 1.9x | 2.4x | 34.7x |
| `map` to string, `toVector` | 67.76 | 1.6x | 1.9x | 2.3x | 5.1x |
| `map`, `filter`, `sum` | 1.11 | 0.8x | 1.3x | 1.9x | 2.7x |
| `summingDouble` with a slow function | 66.34 | 1.6x | 2.4x | 3.2x | 55.4x |
| `averaging` | 1.15 | 1.0x | 1.4x | 2.0x | 3.0x |
| `map` to string, `joining` | 33.50 | 1.3x | 1.6x | 2.0x | 7.8x |
| `toSet`, 1,000 distinct values | 2.96 | 1.0x | 1.0x | 1.7x | 2.7x |
| `toSet`, 100,000 distinct values | 74.20 | 1.2x | 1.8x | 2.2x | 4.0x |
| `groupingBy` + `averaging`, 10 keys | 4.37 | 0.9x | 1.2x | 1.9x | 9.8x |
| `groupingBy`, 10 keys | 4.91 | 0.8x | 1.0x | 1.2x | 1.9x |
| `groupingBy` + `averaging`, 1M unique keys | 88.59 | 0.5x | 0.6x | 0.8x | 0.9x |
| `map`, `sorted`, `toVector` | 63.34 | 1.4x | 1.9x | 2.7x | 9.6x |
| `map`, `distinct`, `toVector`, 100,000 distinct values | 67.20 | 1.2x | 1.7x | 2.4x | 8.3x |

- Slow functions gain the most. Results that take a lot of memory, such as strings, gain less.
- Sets gain less than sums, as only one thread can fill the resulting `std::set`. With 1,000 distinct values, collecting them is so
  fast that the Xeon needs 8 threads to gain anything.
- A million groups gain nothing, and take longer on the Xeon: one thread has to fill the resulting map, which takes most of the time.

Handing the work to other threads takes time, so short computations get slower. In microseconds, with 4 threads:

| Summing | Mac, sequential | Mac, parallel | Xeon, sequential | Xeon, parallel |
|---|---:|---:|---:|---:|
| Slow function, 100 elements | 1.2 | 26.4 | 6.7 | 194 |
| Slow function, 1,000 elements | 11.6 | 30.7 | 65.7 | 176 |
| Slow function, 10,000 elements | 114 | 60.7 | 656 | 552 |
| Slow function, 100,000 elements | 1,145 | 351 | 6,623 | 4,725 |
| Fast function, 100 elements | 0.04 | 16.0 | 0.2 | 195 |
| Fast function, 1,000 elements | 0.2 | 17.7 | 1.2 | 194 |
| Fast function, 10,000 elements | 1.7 | 27.4 | 11.2 | 190 |
| Fast function, 100,000 elements | 16.8 | 32.5 | 111 | 189 |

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
