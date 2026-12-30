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
| `BM_StreamGroupByOnSingleColumn` | `groupingBy`, 10 keys | 2.48 | 404M |
| `BM_StreamGroupByCascadingWithDuplicates` | `groupingBy` + `averaging`, 10 keys | 1.13 | 881M |
| `BM_StreamGroupByCascadingWithNoDuplicates` | `groupingBy` + `averaging`, 1M unique keys | 17.18 | 58M |
| `BM_StreamGroupByCascadingWithNoDuplicatesShuffled` | `groupingBy` + `averaging`, 1M unique keys, shuffled | 24.33 | 41M |
| `BM_StreamPartitionByCascadingWithDuplicates` | `partitioningBy` + `averaging`, 10 distinct values | 0.546 | 1,832M |
| `BM_StreamPartitionByCascadingWithNoDuplicates` | `partitioningBy` + `averaging`, 1M distinct values | 0.548 | 1,825M |
| `BM_StreamJoiningString` | `joining` | 6.34 | 158M |
| `BM_StreamCounting` | `counting` | < 0.001 | n/a |
| `BM_StreamSumming` | `summingLong` | 0.071 | 14,064M |
| `BM_StreamAveraging` | `averaging` | 0.506 | 1,978M |
| `BM_StreamToVector` | `toVector` | 0.094 | 10,625M |
| `BM_StreamToSet` | `toSet`, 1,000 distinct values | 2.54 | 393M |
| `BM_StreamToSetShuffled` | `toSet`, 1,000 distinct values, shuffled | 26.48 | 38M |
| `BM_StreamToList` | `toList` | 9.94 | 101M |
| `BM_StreamMapFilterMapSumming` | `map`, `filter`, `map`, `summingLong` | 0.592 | 1,689M |
| `BM_StreamMapFilterToVector` | `map`, `filter`, `toVector` | 0.633 | 1,580M |
| `BM_StreamFilterShuffledCounting` | `filter` keeping a random half, `counting` | 0.351 | 2,847M |
| `BM_StreamMapFilterStringJoining` | `map` to string, `filter`, `joining` | 13.66 | 73M |
| `BM_StreamMapLimit` | `map`, `limit(10)`, `toVector` | 0.001 | n/a |

`counting` has no meaningful throughput: for a `std::vector` source the compiler can work out the count
without visiting the elements. `limit` has none either, as it stops reading the source early.

## Improvement Over the Previous Implementation
The previous implementation is the library as of commit `e604b8e`. Both versions were run alternately on the
machine above.

| Operation | Before (ms) | After (ms) | Speedup |
|---|---:|---:|---:|
| `groupingBy`, 10 keys | 10.33 | 2.48 | 4.2x |
| `groupingBy` + `averaging`, 10 keys | 11.22 | 1.13 | 9.9x |
| `groupingBy` + `averaging`, 1M unique keys | 65.57 | 17.18 | 3.8x |
| `groupingBy` + `averaging`, 1M unique keys, shuffled | 187.33 | 24.33 | 7.7x |
| `partitioningBy` + `averaging`, 10 distinct values | 10.42 | 0.546 | 19.1x |
| `partitioningBy` + `averaging`, 1M distinct values | 10.32 | 0.548 | 18.8x |
| `joining` | 24.00 | 6.34 | 3.8x |
| `counting` | 5.74 | < 0.001 | n/a |
| `summingLong` | 5.50 | 0.071 | 77.3x |
| `averaging` | 6.41 | 0.506 | 12.7x |
| `toVector` | 5.00 | 0.094 | 53.1x |
| `toSet`, 1,000 distinct values | 9.63 | 2.54 | 3.8x |
| `toSet`, 1,000 distinct values, shuffled | 30.16 | 26.48 | 1.1x |
| `toList` | 13.67 | 9.94 | 1.4x |
| `map`, `filter`, `map`, `summingLong` | 14.26 | 0.592 | 24.1x |
| `map`, `filter`, `toVector` | 12.84 | 0.633 | 20.3x |
| `filter` keeping a random half, `counting` | 9.87 | 0.351 | 28.1x |
| `map` to string, `filter`, `joining` | 36.44 | 13.66 | 2.7x |
| `map`, `limit(10)`, `toVector` | 6.62 | 0.001 | 5996.0x |

All sources here are vectors. Without intermediate operations `collect` reads them in place. `map`, `filter`,
`limit` and `skip` pass small chunks of elements down the chain, while `sorted`, `distinct` and `reverse` need
all elements first.

## Running the Benchmarks
Configure a Release build as described in the [README](../README.md), then run:
```commandline
% cmake --build release/. --target streams4cpp.b
% ./release/benchmark/streams4cpp.b --benchmark_repetitions=5 --benchmark_report_aggregates_only=true
```
