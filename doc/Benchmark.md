# Benchmarks
The streams4cpp benchmarks use the [Google Benchmark](https://github.com/google/benchmark) suite.
Every benchmark processes 1 million elements per iteration. The source is
[benchmark_collectors.b.cpp](../benchmark/benchmark_collectors.b.cpp).
See [Comparison](Comparison.md) for how streams4cpp performs next to loops and C++ ranges.

## Environment
| | |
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

## Running the Benchmarks
Configure a Release build as described in the [README](../README.md), then run:
```commandline
% cmake --build release/. --target streams4cpp.b
% ./release/benchmark/streams4cpp.b --benchmark_repetitions=5 --benchmark_report_aggregates_only=true
```
