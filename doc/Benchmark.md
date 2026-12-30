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
| `BM_StreamGroupByOnSingleColumn` | `groupingBy`, 10 keys | 2.37 | 421M |
| `BM_StreamGroupByCascadingWithDuplicates` | `groupingBy` + `averaging`, 10 keys | 1.13 | 884M |
| `BM_StreamGroupByCascadingWithNoDuplicates` | `groupingBy` + `averaging`, 1M unique keys | 17.37 | 58M |
| `BM_StreamGroupByCascadingWithNoDuplicatesShuffled` | `groupingBy` + `averaging`, 1M unique keys, shuffled | 24.51 | 41M |
| `BM_StreamPartitionByCascadingWithDuplicates` | `partitioningBy` + `averaging`, 10 distinct values | 0.545 | 1,834M |
| `BM_StreamPartitionByCascadingWithNoDuplicates` | `partitioningBy` + `averaging`, 1M distinct values | 0.545 | 1,836M |
| `BM_StreamJoiningString` | `joining` | 6.32 | 158M |
| `BM_StreamCounting` | `counting` | < 0.001 | n/a |
| `BM_StreamSumming` | `summingLong` | 0.071 | 14,168M |
| `BM_StreamAveraging` | `averaging` | 0.498 | 2,008M |
| `BM_StreamToVector` | `toVector` | 0.094 | 10,691M |
| `BM_StreamToSet` | `toSet`, 1,000 distinct values | 2.21 | 453M |
| `BM_StreamToSetShuffled` | `toSet`, 1,000 distinct values, shuffled | 25.68 | 39M |
| `BM_StreamToList` | `toList` | 9.95 | 101M |
| `BM_StreamMapFilterMapSumming` | `map`, `filter`, `map`, `summingLong` | 0.590 | 1,696M |
| `BM_StreamMapFilterToVector` | `map`, `filter`, `toVector` | 0.628 | 1,593M |
| `BM_StreamFilterShuffledCounting` | `filter` keeping a random half, `counting` | 0.352 | 2,844M |
| `BM_StreamMapFilterStringJoining` | `map` to string, `filter`, `joining` | 13.21 | 76M |
| `BM_StreamMapLimit` | `map`, `limit(10)`, `toVector` | 0.001 | n/a |
| `BM_StreamMapFilterHead` | `map`, `filter`, `head` | 0.001 | n/a |
| `BM_StreamFindHalfway` | `find`, match halfway | 0.116 | n/a |
| `BM_StreamAnyMatchWithoutMatch` | `anyMatch`, no match | 0.342 | 2,925M |
| `BM_StreamAllMatchFailingFirst` | `allMatch`, first element fails | < 0.001 | n/a |
| `BM_StreamTail` | `tail` | 0.099 | 10,148M |
| `BM_StreamMax` | `max` | 0.216 | 4,639M |
| `BM_StreamMin` | `min` | 0.215 | 4,653M |
| `BM_UBStreamToVector` | `UBStream`: `toVector` | 4.42 | 226M |
| `BM_UBStreamMapFilterMapSumming` | `UBStream`: `map`, `filter`, `map`, `summingLong` | 13.08 | 76M |
| `BM_UBStreamMapLimit` | `UBStream`: `map`, `limit(10)`, `toVector` | 6.17 | n/a |
| `BM_UBStreamFixedWindowSumming` | `UBStream`: `fixed(10)`, `map`, `toVector` | 15.38 | 65M |
| `BM_UBStreamSlidingWindowSumming` | `UBStream`: `sliding(10)`, `map`, `toVector` | 116.43 | 9M |

`counting` has no meaningful throughput: for a `std::vector` source the compiler can work out the count
without visiting the elements. The `Stream` operations that
stop reading the source early have none either.

## Improvement Over the Previous Implementation
The previous implementation is the library as of commit `e604b8e`. Both versions were run alternately on the
machine above.

| Operation | Before (ms) | After (ms) | Speedup |
|---|---:|---:|---:|
| `groupingBy`, 10 keys | 10.25 | 2.37 | 4.3x |
| `groupingBy` + `averaging`, 10 keys | 10.97 | 1.13 | 9.7x |
| `groupingBy` + `averaging`, 1M unique keys | 64.42 | 17.37 | 3.7x |
| `groupingBy` + `averaging`, 1M unique keys, shuffled | 187.67 | 24.51 | 7.7x |
| `partitioningBy` + `averaging`, 10 distinct values | 10.18 | 0.545 | 18.7x |
| `partitioningBy` + `averaging`, 1M distinct values | 10.21 | 0.545 | 18.7x |
| `joining` | 23.68 | 6.32 | 3.7x |
| `counting` | 5.56 | < 0.001 | n/a |
| `summingLong` | 5.37 | 0.071 | 76.0x |
| `averaging` | 6.27 | 0.498 | 12.6x |
| `toVector` | 4.91 | 0.094 | 52.5x |
| `toSet`, 1,000 distinct values | 8.97 | 2.21 | 4.1x |
| `toSet`, 1,000 distinct values, shuffled | 29.46 | 25.68 | 1.1x |
| `toList` | 13.18 | 9.95 | 1.3x |
| `map`, `filter`, `map`, `summingLong` | 14.02 | 0.590 | 23.8x |
| `map`, `filter`, `toVector` | 12.53 | 0.628 | 20.0x |
| `filter` keeping a random half, `counting` | 9.71 | 0.352 | 27.6x |
| `map` to string, `filter`, `joining` | 35.74 | 13.21 | 2.7x |
| `map`, `limit(10)`, `toVector` | 6.44 | 0.001 | 5805.0x |
| `map`, `filter`, `head` | 10.54 | 0.001 | 9402.4x |
| `find`, match halfway | 5.25 | 0.116 | 45.3x |
| `anyMatch`, no match | 5.58 | 0.342 | 16.3x |
| `allMatch`, first element fails | 4.94 | < 0.001 | n/a |
| `tail` | 4.92 | 0.099 | 50.0x |
| `max` | 5.32 | 0.216 | 24.7x |
| `min` | 5.30 | 0.215 | 24.7x |
| `UBStream`: `toVector` | 3.59 | 4.42 | 0.8x |
| `UBStream`: `map`, `filter`, `map`, `summingLong` | 13.07 | 13.08 | 1.0x |
| `UBStream`: `map`, `limit(10)`, `toVector` | 5.97 | 6.17 | 1.0x |
| `UBStream`: `fixed(10)`, `map`, `toVector` | 15.46 | 15.38 | 1.0x |
| `UBStream`: `sliding(10)`, `map`, `toVector` | 115.50 | 116.43 | 1.0x |

All sources here are vectors. Without intermediate operations `collect` reads them in place. `map`, `filter`,
`limit` and `skip` pass small chunks of elements down the chain, while `sorted`, `distinct` and `reverse` need
all elements first. `UBStream` passes single elements down the chain and reads the whole source, even with `limit`.

The code of `UBStream` is the same in both versions. Compiled on its own, `UBStream`: `toVector` runs at the same
speed in both, so its difference above comes from how the compiler arranges the full benchmark program.

## Running the Benchmarks
Configure a Release build as described in the [README](../README.md), then run:
```commandline
% cmake --build release/. --target streams4cpp.b
% ./release/benchmark/streams4cpp.b --benchmark_repetitions=5 --benchmark_report_aggregates_only=true
```
