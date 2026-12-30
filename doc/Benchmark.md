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
| `BM_StreamGroupByOnSingleColumn` | `groupingBy`, 10 keys | 2.70 | 370M |
| `BM_StreamGroupByCascadingWithDuplicates` | `groupingBy` + `averaging`, 10 keys | 1.43 | 699M |
| `BM_StreamGroupByCascadingWithNoDuplicates` | `groupingBy` + `averaging`, 1M unique keys | 29.38 | 34M |
| `BM_StreamPartitionByCascadingWithDuplicates` | `partitioningBy` + `averaging`, 10 distinct values | 0.540 | 1,852M |
| `BM_StreamPartitionByCascadingWithNoDuplicates` | `partitioningBy` + `averaging`, 1M distinct values | 0.539 | 1,854M |
| `BM_StreamJoiningString` | `joining` | 6.13 | 163M |
| `BM_StreamCounting` | `counting` | < 0.001 | n/a |
| `BM_StreamSumming` | `summingLong` | 0.069 | 14,476M |
| `BM_StreamAveraging` | `averaging` | 0.496 | 2,015M |
| `BM_StreamToVector` | `toVector` | 0.092 | 10,890M |
| `BM_StreamToSet` | `toSet`, 1,000 distinct values | 6.12 | 163M |
| `BM_StreamToList` | `toList` | 9.70 | 103M |

`counting` has no meaningful throughput: for a `std::vector` source the compiler can work out the count
without visiting the elements.

## Improvement Over the Previous Implementation
The previous implementation is the library as of commit `e604b8e`. Both versions were run alternately on the
machine above.

| Operation | Before (ms) | After (ms) | Speedup |
|---|---:|---:|---:|
| `groupingBy`, 10 keys | 9.96 | 2.70 | 3.7x |
| `groupingBy` + `averaging`, 10 keys | 10.70 | 1.43 | 7.5x |
| `groupingBy` + `averaging`, 1M unique keys | 63.56 | 29.38 | 2.2x |
| `partitioningBy` + `averaging`, 10 distinct values | 10.02 | 0.540 | 18.6x |
| `partitioningBy` + `averaging`, 1M distinct values | 9.99 | 0.539 | 18.5x |
| `joining` | 23.37 | 6.13 | 3.8x |
| `counting` | 5.50 | < 0.001 | n/a |
| `summingLong` | 5.15 | 0.069 | 74.6x |
| `averaging` | 6.16 | 0.496 | 12.4x |
| `toVector` | 4.77 | 0.092 | 51.9x |
| `toSet`, 1,000 distinct values | 8.79 | 6.12 | 1.4x |
| `toList` | 13.34 | 9.70 | 1.4x |

The sources here are vectors with no intermediate operation, which `collect` reads in place. Streams that use
`map`, `filter` or similar, or that read from a container such as `std::list`, copy the elements first.

## Running the Benchmarks
Configure a Release build as described in the [README](../README.md), then run:
```commandline
% cmake --build release/. --target streams4cpp.b
% ./release/benchmark/streams4cpp.b --benchmark_repetitions=5 --benchmark_report_aggregates_only=true
```
