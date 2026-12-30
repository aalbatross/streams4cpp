# Benchmarks
The streams4cpp benchmarks use the [Google Benchmark](https://github.com/google/benchmark) suite.
Every benchmark processes 1 million elements per iteration. The source is
[benchmark_collectors.b.cpp](../benchmark/benchmark_collectors.b.cpp).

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
| `BM_StreamGroupByOnSingleColumn` | `groupingBy`, 10 keys | 2.43 | 411M |
| `BM_StreamGroupByCascadingWithDuplicates` | `groupingBy` + `averaging`, 10 keys | 1.13 | 884M |
| `BM_StreamGroupByCascadingWithNoDuplicates` | `groupingBy` + `averaging`, 1M unique keys | 17.29 | 58M |
| `BM_StreamGroupByCascadingWithNoDuplicatesShuffled` | `groupingBy` + `averaging`, 1M unique keys, shuffled | 24.28 | 41M |
| `BM_StreamPartitionByCascadingWithDuplicates` | `partitioningBy` + `averaging`, 10 distinct values | 0.544 | 1,837M |
| `BM_StreamPartitionByCascadingWithNoDuplicates` | `partitioningBy` + `averaging`, 1M distinct values | 0.546 | 1,832M |
| `BM_StreamJoiningString` | `joining` | 6.15 | 162M |
| `BM_StreamCounting` | `counting` | < 0.001 | n/a |
| `BM_StreamSumming` | `summingLong` | 0.070 | 14,222M |
| `BM_StreamAveraging` | `averaging` | 0.504 | 1,983M |
| `BM_StreamToVector` | `toVector` | 0.093 | 10,775M |
| `BM_StreamToSet` | `toSet`, 1,000 distinct values | 2.48 | 404M |
| `BM_StreamToSetShuffled` | `toSet`, 1,000 distinct values, shuffled | 25.49 | 39M |
| `BM_StreamToList` | `toList` | 9.80 | 102M |
| `BM_StreamMapFilterMapSumming` | `map`, `filter`, `map`, `summingLong` | 0.586 | 1,708M |
| `BM_StreamMapFilterToVector` | `map`, `filter`, `toVector` | 0.627 | 1,595M |
| `BM_StreamFilterShuffledCounting` | `filter` keeping a random half, `counting` | 0.348 | 2,876M |
| `BM_StreamMapFilterStringJoining` | `map` to string, `filter`, `joining` | 13.18 | 76M |
| `BM_StreamMapLimit` | `map`, `limit(10)`, `toVector` | 0.001 | n/a |
| `BM_StreamMapFilterHead` | `map`, `filter`, `head` | 0.001 | n/a |
| `BM_StreamFindHalfway` | `find`, match halfway | 0.114 | n/a |
| `BM_StreamAnyMatchWithoutMatch` | `anyMatch`, no match | 0.342 | 2,920M |
| `BM_StreamAllMatchFailingFirst` | `allMatch`, first element fails | < 0.001 | n/a |

`counting` has no meaningful throughput: for a `std::vector` source the compiler can work out the count
without visiting the elements. The operations that stop
reading the source early have none either.

## Improvement Over the Previous Implementation
The previous implementation is the library as of commit `e604b8e`. Both versions were run alternately on the
machine above.

| Operation | Before (ms) | After (ms) | Speedup |
|---|---:|---:|---:|
| `groupingBy`, 10 keys | 10.26 | 2.43 | 4.2x |
| `groupingBy` + `averaging`, 10 keys | 10.97 | 1.13 | 9.7x |
| `groupingBy` + `averaging`, 1M unique keys | 63.91 | 17.29 | 3.7x |
| `groupingBy` + `averaging`, 1M unique keys, shuffled | 194.29 | 24.28 | 8.0x |
| `partitioningBy` + `averaging`, 10 distinct values | 10.20 | 0.544 | 18.7x |
| `partitioningBy` + `averaging`, 1M distinct values | 10.16 | 0.546 | 18.6x |
| `joining` | 24.24 | 6.15 | 3.9x |
| `counting` | 5.59 | < 0.001 | n/a |
| `summingLong` | 5.30 | 0.070 | 75.4x |
| `averaging` | 6.15 | 0.504 | 12.2x |
| `toVector` | 4.86 | 0.093 | 52.3x |
| `toSet`, 1,000 distinct values | 8.98 | 2.48 | 3.6x |
| `toSet`, 1,000 distinct values, shuffled | 29.20 | 25.49 | 1.1x |
| `toList` | 13.14 | 9.80 | 1.3x |
| `map`, `filter`, `map`, `summingLong` | 14.15 | 0.586 | 24.2x |
| `map`, `filter`, `toVector` | 12.75 | 0.627 | 20.3x |
| `filter` keeping a random half, `counting` | 9.66 | 0.348 | 27.8x |
| `map` to string, `filter`, `joining` | 36.38 | 13.18 | 2.8x |
| `map`, `limit(10)`, `toVector` | 6.58 | 0.001 | 6024.3x |
| `map`, `filter`, `head` | 10.57 | 0.001 | 9409.3x |
| `find`, match halfway | 5.23 | 0.114 | 45.8x |
| `anyMatch`, no match | 5.59 | 0.342 | 16.3x |
| `allMatch`, first element fails | 4.82 | < 0.001 | n/a |

All sources here are vectors. Without intermediate operations `collect` reads them in place. `map`, `filter`,
`limit` and `skip` pass small chunks of elements down the chain, while `sorted`, `distinct` and `reverse` need
all elements first.

## Running the Benchmarks
Configure a Release build as described in the [README](../README.md), then run:
```commandline
% cmake --build release/. --target streams4cpp.b
% ./release/benchmark/streams4cpp.b --benchmark_repetitions=5 --benchmark_report_aggregates_only=true
```
