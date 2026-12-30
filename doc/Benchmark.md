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
| `BM_StreamGroupByOnSingleColumn` | `groupingBy`, 10 keys | 2.51 | 398M |
| `BM_StreamGroupByCascadingWithDuplicates` | `groupingBy` + `averaging`, 10 keys | 1.13 | 884M |
| `BM_StreamGroupByCascadingWithNoDuplicates` | `groupingBy` + `averaging`, 1M unique keys | 17.94 | 56M |
| `BM_StreamGroupByCascadingWithNoDuplicatesShuffled` | `groupingBy` + `averaging`, 1M unique keys, shuffled | 24.75 | 40M |
| `BM_StreamPartitionByCascadingWithDuplicates` | `partitioningBy` + `averaging`, 10 distinct values | 0.544 | 1,839M |
| `BM_StreamPartitionByCascadingWithNoDuplicates` | `partitioningBy` + `averaging`, 1M distinct values | 0.546 | 1,833M |
| `BM_StreamJoiningString` | `joining` | 6.38 | 157M |
| `BM_StreamCounting` | `counting` | < 0.001 | n/a |
| `BM_StreamSumming` | `summingLong` | 0.070 | 14,196M |
| `BM_StreamAveraging` | `averaging` | 0.507 | 1,971M |
| `BM_StreamToVector` | `toVector` | 0.094 | 10,611M |
| `BM_StreamToSet` | `toSet`, 1,000 distinct values | 2.50 | 400M |
| `BM_StreamToSetShuffled` | `toSet`, 1,000 distinct values, shuffled | 26.70 | 37M |
| `BM_StreamToList` | `toList` | 9.87 | 101M |

`counting` has no meaningful throughput: for a `std::vector` source the compiler can work out the count
without visiting the elements.

## Improvement Over the Previous Implementation
The previous implementation is the library as of commit `e604b8e`. Both versions were run alternately on the
machine above.

| Operation | Before (ms) | After (ms) | Speedup |
|---|---:|---:|---:|
| `groupingBy`, 10 keys | 10.39 | 2.51 | 4.1x |
| `groupingBy` + `averaging`, 10 keys | 11.14 | 1.13 | 9.8x |
| `groupingBy` + `averaging`, 1M unique keys | 65.01 | 17.94 | 3.6x |
| `groupingBy` + `averaging`, 1M unique keys, shuffled | 195.75 | 24.75 | 7.9x |
| `partitioningBy` + `averaging`, 10 distinct values | 10.09 | 0.544 | 18.6x |
| `partitioningBy` + `averaging`, 1M distinct values | 10.17 | 0.546 | 18.6x |
| `joining` | 23.97 | 6.38 | 3.8x |
| `counting` | 5.53 | < 0.001 | n/a |
| `summingLong` | 5.27 | 0.070 | 74.8x |
| `averaging` | 6.18 | 0.507 | 12.2x |
| `toVector` | 4.89 | 0.094 | 51.9x |
| `toSet`, 1,000 distinct values | 8.99 | 2.50 | 3.6x |
| `toSet`, 1,000 distinct values, shuffled | 29.41 | 26.70 | 1.1x |
| `toList` | 13.09 | 9.87 | 1.3x |

The sources here are vectors with no intermediate operation, which `collect` reads in place. Streams that use
`map`, `filter` or similar, or that read from a container such as `std::list`, copy the elements first.

## Running the Benchmarks
Configure a Release build as described in the [README](../README.md), then run:
```commandline
% cmake --build release/. --target streams4cpp.b
% ./release/benchmark/streams4cpp.b --benchmark_repetitions=5 --benchmark_report_aggregates_only=true
```
