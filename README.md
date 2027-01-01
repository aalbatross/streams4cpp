[![CI](https://github.com/aalbatross/streams4cpp/actions/workflows/ci.yml/badge.svg?branch=main)](https://github.com/aalbatross/streams4cpp/actions/workflows/ci.yml)
[![Release](https://img.shields.io/github/v/release/aalbatross/streams4cpp)](https://github.com/aalbatross/streams4cpp/releases/latest)
[![C++17 and C++20](https://img.shields.io/badge/C%2B%2B-17%20%7C%2020-blue)](#quick-start)
[![Header only](https://img.shields.io/badge/header--only-yes-blue)](#quick-start)
[![Documentation](https://img.shields.io/badge/docs-user%20guide-blue)](https://aalbatross.github.io/streams4cpp/doc/UserGuide.html)
[![License: MIT](https://img.shields.io/github/license/aalbatross/streams4cpp)](LICENSE)

## Introduction

streams4cpp is a header only C++ library which implements [MapReduce](https://en.wikipedia.org/wiki/MapReduce) programming primitive in C++ 17. It aims to provide C++ programmers
with map/reduce style stream based one-liner operations on bounded and unbounded container of elements.

Streams differ from collections in several ways:

- **No storage**:  A stream does not store elements; instead, it transforms element from backing source such as a data structure, an array, a generator function, or an I/O channel, through a series of computational operations.
- **Functional in nature**: Streaming operations are defined as functions, which produces a result, but does not modify its source.
- **Lazy evaluation**: Stream is evaluated in lazily on reduce or collect operation, all the other operations like map, filter, distinct, sorted which are non-terminal operations only updates the internal computation. 
- **Possibly unbounded**: While collections have a finite size, streams need not. Short-circuiting operations such as limit(n) or findFirst() can allow computations on infinite streams to complete in finite time.
- **Consumable**: The elements of a stream are consumable w.r.t to operations defined in the pipeline.

## Features

- **Stream**: Perform map/reduce operation on the bounded/ unbounded data containers or Iterators.
- **Parallel Streams**: Process vectors and arrays on several threads with `parallel()`, keeping the order of the results.
- **Streamable Collection**: Streamable STL containers supporting functional style transforms.
- **Collectors**: Implementations of Collector that implement various useful common reduction operations.

<a name="quick-start"></a>

## Quick Start
Add this to your `CMakeLists.txt`. 
```cmake
include(FetchContent)
FetchContent_Declare(streams4cpp GIT_REPOSITORY https://github.com/aalbatross/streams4cpp.git GIT_TAG v0.2.6)
FetchContent_MakeAvailable(streams4cpp)

target_link_libraries(your_target PRIVATE streams4cpp::streams4cpp)
```

Or with [CPM.cmake](https://github.com/cpm-cmake/CPM.cmake):

```cmake
file(DOWNLOAD https://github.com/cpm-cmake/CPM.cmake/releases/download/v0.43.2/CPM.cmake ${CMAKE_BINARY_DIR}/CPM.cmake)
include(${CMAKE_BINARY_DIR}/CPM.cmake)
CPMAddPackage("gh:aalbatross/streams4cpp@0.2.6")

target_link_libraries(your_target PRIVATE streams4cpp::streams4cpp)
```

Then use it:

```cpp
#include "aalbatross/utils/streams/stream.h"

#include <iostream>
#include <vector>

int main() {
  std::vector<int> data{1, 2, 3, 4, 5};
  auto sum = aalbatross::utils::streams::Stream<int>(data.begin(), data.end())
                 .filter([](int x) { return x % 2 == 1; })
                 .map([](int x) { return x * x; })
                 .sum();
  std::cout << sum << "\n";// 35
}
```

## Quick Comparison
The same task as a `for` loop, with C++20 ranges and with streams4cpp:
```c++
// for loop
size_t sum = 0;
for (size_t element : data) {
  const size_t tripled = element * 3;
  if (tripled % 2 == 0) {
    sum += tripled + 1;
  }
}

// C++20 ranges
size_t sum = 0;
for (size_t element : data | std::views::transform(triple) | std::views::filter(isEven) | std::views::transform(increment)) {
  sum += element;
}

// streams4cpp, with C++17
size_t sum = Stream<size_t>(data.begin(), data.end()).map(triple).filter(isEven).map(increment).sum();
```

### 1 Million Elements, `-O3` Release Build, in Milliseconds
Numbers in random order, on one thread of an Apple M4 Pro. Everything was compiled with Apple clang 21 as a Release build
(`-O3 -DNDEBUG`). Lower is better, and the fastest (within 5%) are in bold.

| Task | `for` loop (ms) | C++20 ranges (ms) | streams4cpp (ms) |
|---|---:|---:|---:|
| `map`, `filter`, `map`, sum | **0.21** | 2.44 | 0.30 |
| `map`, `filter`, collect into a vector | 2.70 | 2.56 | **0.37** |
| `filter`, sum | 0.12 | 2.44 | **0.09** |
| Largest element | **0.12** | **0.12** | **0.12** |
| Convert to string, `filter`, join | **8.11** | 13.16 | 11.18 |
| Average per key, 10 keys | 1.97 | n/a | **1.54** |
| Average per key, 1M unique keys | 128.09 | n/a | **26.78** |
| Sum of every 10 neighbours (`UBStream`) | **2.02** | n/a | 4.97 |

C++20 ranges have no counterpart for grouping and sliding windows. They are much faster at filtering if the numbers are in order.

### What Makes It Fast
- **No guessing in filters:** numbers are filtered without branches, so the CPU loses no time on wrong guesses when the data is in
  random order.
- **Several numbers at once:** `sum`, `count`, `min` and `max` are written so that the compiler can use SIMD instructions.
- **Compact grouping:** groups are collected in a hash table that keeps them next to each other in memory, without allocating memory
  for each key.
- **Several threads:** add `.parallel()` to a `Stream`, and the work is split for you.

Loops still win some tasks, such as joining texts and sliding windows.

[The full comparison](doc/Comparison.md) has more tasks, data in order, several threads, results on Linux with GCC, and the pitfalls of
each style.

## Documentation
See [the user guide](doc/UserGuide.md) for all operations with examples, and [the changelog](CHANGELOG.md) for what changed
in each version.

Refer [documentation](https://aalbatross.github.io/streams4cpp/doc/html/index.html) for detailed API review.

See [the comparison with loops and C++ ranges](doc/Comparison.md) for when to use streams4cpp, and [the benchmarks](doc/Benchmark.md) for its performance.

## Illustrative Examples
### Word Count in a File
Counting frequency of each word in the file.
```c++
std::ifstream file("story.txt");
std::istream_iterator<std::string> begin_it(file);
std::istream_iterator<std::string> end_it;

streams::UBStream<std::string> newStream(std::move(begin_it), std::move(end_it));
  auto wordCount = newStream
                      .collect(streams::Collectors::groupingByOrdered<std::string>(
                        [] (auto element) {return element;},
                        streams::Collectors::counting()
                        ));

  for (const auto& word: wordCount) {
    std::cout << word.first << " -> " << word.second << std::endl;
  }
```
### Moving average on stream
Calculating moving average from prices in sliding window of 2.
```c++
std::vector<double> prices{110.0, 213.90, 311.69, 412.23, 512.1, 610.03, 1000.0, 2102.12};
streams::UBStream<double> stream(prices.begin(), prices.end());
auto movingAverageStream = stream
                              .sliding(2)
                              .map([](auto window) { return window.stream().collect(Collectors::averaging()); });
auto movingAverage = movingAverageStream.toVector();
```

### Using several threads
Counting the prime numbers up to 1 million. `parallel()` is all it takes to use every core.
```c++
std::vector<int> candidates(1000000);
std::iota(candidates.begin(), candidates.end(), 1);
const auto isPrime = [](int number) {
  for (int divisor = 2; divisor * divisor <= number; divisor++) {
    if (number % divisor == 0) {
      return false;
    }
  }
  return number > 1;
};
size_t primes = streams::Stream<int>(candidates.begin(), candidates.end()).parallel().filter(isPrime).count();
// 78498
```

### Reading CSV file line by line to POD(Plain Old data)
```c++
struct Employee {
  long employeeId;
  std::string firstName;
  std::string lastName;
  std::string email;
  std::string phoneNo;
  std::string hireDate;
  std::string jobId;
  long salary;
  long commissionPct;
  long managerId;
  long departmentId;

  friend std::ostream &operator<<(std::ostream &os, const Employee &employee) {
    os << "employeeId: " << employee.employeeId << " firstName: " << employee.firstName << " lastName: " << employee.lastName << " email: " << employee.email << " phoneNo: " << employee.phoneNo << " hireDate: " << employee.hireDate << " jobId: " << employee.jobId << " salary: " << employee.salary << " commissionPct: " << employee.commissionPct << " managerId: " << employee.managerId << " departmentId: " << employee.departmentId;
    return os;
  }
};

class Line: public std::string {
  friend std::istream & operator>>(std::istream & is, Line & line)
  {
    return std::getline(is, line);
  }
};

std::ifstream file("/path/to/file/employees.csv");
std::istream_iterator<Line> begin_it(file);
std::istream_iterator<Line> end_it;

streams::UBStream<Line> newStream(std::move(begin_it), std::move(end_it));
// skip 1 skips the header
auto employees = newStream.skip(1).map([](auto line) {
                                      size_t pos = 0;
                                      std::string token;
                                      std::vector<std::string> words;
                                      std::string delimiter = ",";
                                      while ((pos = line.find(delimiter)) != std::string::npos) {
                                        token = line.substr(0, pos);
                                        words.emplace_back(token);
                                        line.erase(0, pos + delimiter.length());
                                      }
                                      words.emplace_back(line);// the last column has no delimiter after it

                                      return Employee{
                                          std::strtol(words[0].c_str(), nullptr, 10),
                                          words[1],
                                          words[2],
                                          words[3],
                                          words[4],
                                          words[5],
                                          words[6],
                                          std::strtol(words[7].c_str(), nullptr, 10),
                                          std::strtol(words[8].c_str(), nullptr, 10),
                                          std::strtol(words[9].c_str(), nullptr, 10),
                                          std::strtol(words[10].c_str(), nullptr, 10)};
                                    })
                                    //filters all the employees whose salary is greater than equals to 10000
                                    .filter([](const auto emp) {return emp.salary >= 10000;})
                                    .toVector();

for (const auto &employee : employees) {
  std::cout << employee << std::endl;
}
```

## Installation Guide
The library is header only. It needs CMake 3.25 and a compiler with C++17, such as GCC 12 or Apple Clang 14.

### Install It
See [Quick Start](#quick-start) for using the library without installing it. To install it instead:

```commandline
% git clone https://github.com/aalbatross/streams4cpp.git
% cd streams4cpp
% cmake -S. -Brelease -DSTREAMS4CPP_BUILD_TESTS=OFF -DSTREAMS4CPP_BUILD_BENCHMARKS=OFF -DBUILD_DOC=OFF
% cmake --install release/. --prefix <folder>
```

Then find it with `CMAKE_PREFIX_PATH` set to that folder:

```cmake
find_package(streams4cpp 0.2 REQUIRED)
target_link_libraries(your_target PRIVATE streams4cpp::streams4cpp)
```

Without CMake, copy the folder `aalbatross` into your include path. On Linux, parallel streams may need `-pthread`.

### Build the Tests and Benchmarks
This also needs conan 2 and [ninja](https://ninja-build.org). Without ninja, leave out `-G Ninja`. doxygen 1.9.6, clang-format and
clang-tidy are optional. If you have not used conan before, create
its default profile once:

```commandline
% conan profile detect
```

```commandline
% cmake -S. -Brelease -G Ninja -DCMAKE_BUILD_TYPE=Release
% cmake --build release/.
% ctest --test-dir release/.
```
