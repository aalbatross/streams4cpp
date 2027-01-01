# User Guide
<!-- {% raw %} GitHub Pages would take double braces in the examples for template variables -->

## Introduction
streams4cpp processes the elements of containers, files and other sources with a chain of operations:

```c++
std::vector<int> data{12, 2, 13, 4, 5};
auto output = streams::Stream<int>(data.begin(), data.end())
                  .filter([](int element) { return element > 3; })
                  .map([](int element) { return element * 2; })
                  .toVector();
// output: {24, 26, 8, 10}
```

There are two kinds of operations:
1. **[Transformations](#transformations)** such as `map` and `filter` return a new stream. They are
   [lazy](https://en.wikipedia.org/wiki/Lazy_evaluation): nothing is processed yet.
2. **[Reductions](#reductions)** such as `toVector`, `reduce` and `collect` start the processing and return a result.

### Setup
The library is header only and needs C++17. The examples in this guide assume:

```c++
#include "aalbatross/utils/collection/streamablevector.h"
#include "aalbatross/utils/streams/collectors.h"
#include "aalbatross/utils/streams/stream.h"
#include "aalbatross/utils/streams/ub_stream.h"

using namespace aalbatross::utils;
using streams::Collectors;
```

Comments show results, with `{...}` for containers and `key: value` for the entries of maps.

### Stream or UBStream

| | `streams::Stream` | `streams::UBStream` |
|---|---|---|
| Meant for | Data that is complete, such as containers | Data that keeps arriving, or never ends |
| Processes | Chunks of up to 2,048 elements | One element at a time, as soon as it is read |
| Speed | Faster | Slower, see [the benchmarks](Benchmark.md) |
| Both have | `map`, `filter`, `skip`, `limit`, `takeWhile`, `takeUntil`, `skipWhile`, `scan`, `distinctUntilChanged`, `peek`, `concatWith`, `startWith`, `zipWith`, `index`, `defaultIfEmpty`, `repeat`, `range`, `generate`, `head`, `tail`, `find`, matches, `min`, `max`, `sum`, `count`, `reduce`, `forEach`, `toVector`, `toSet` and others, `collect` | |
| Only here | `sorted`, `distinct`, `reverse`, `groupedBy`, `view`, `parallel` | `flatten`, `sliding`, `fixed`, `buffer`, `bufferUntil`, `bufferWhile` |

See [Comparison](Comparison.md) for how both compare with loops and C++ ranges.

## Creating Streams
### From iterators
```c++
std::list<std::string> words{"apple", "boy", "cat"};
auto stream = streams::Stream<std::string>(words.begin(), words.end());
auto size = stream.count();
// size: 3

const int array[] = {1, 2, 3};
auto total = streams::Stream<int>(std::begin(array), std::end(array)).sum();
// total: 6
```
A stream refers to its source and does not copy it. The container must exist as long as the stream is used.

The elements of a source have to be copyable, so a container of `std::unique_ptr` cannot be a source.

### From streamable collections
`SVector`, `SList`, `SDeque`, `SSet`, `SUSet`, `SMap` and `SUMap` in the namespace `collection` are the standard
containers with an additional function `stream()`:

```c++
collection::SVector data{1, 2, 3, 4, 5};
data.push_back(6);
auto even = data.stream().filter([](int element) { return element % 2 == 0; }).toVector();
// even: {2, 4, 6}
```

### Using a stream several times
Every reduction starts again from the first element, so streams can be reused and extended in different ways:

```c++
collection::SVector prices{10.0, 25.0, 40.0};
auto withTax = prices.stream().map([](double price) { return price * 1.2; });
auto sum = withTax.sum();
auto highest = withTax.max();
auto cheap = withTax.filter([](double price) { return price < 35; }).count();
// sum: 90
// highest: 48
// cheap: 2
```
This does not work for sources that can only be read once, such as `std::istream_iterator`.

<a name="keeping-a-copy-with-view"></a>

### Storing a chain
Write chains as long as you like. Every operation becomes part of the type of the stream, which lets the compiler optimize
the chain as a whole. Therefore `auto` is the fastest way to store one, but two different chains have different types.

To store them in the same variable, member or container, or to return them from a function, name the simple type
`Stream<T>`. Every chain converts to it:
```c++
collection::SVector<int> data{1, 2, 3, 4, 5, 6};
const auto increment = [](int element) { return element + 1; };
const auto isEven = [](int element) { return element % 2 == 0; };

streams::Stream<int> stream = data.stream().map(increment);
stream = stream.filter(isEven);
auto output = stream.toVector();
// output: {2, 4, 6}

bool onlyEven = false;
streams::Stream<int> chosen = data.stream();
if (onlyEven) {
  chosen = chosen.filter(isEven);
}
auto count = chosen.count();
// count: 6
```
With `auto stream = data.stream().map(increment);` the assignment in the next line would not compile. The same goes for
`condition ? data.stream().map(increment) : data.stream().filter(isEven)`, and for lambdas that return two different chains without
naming the type.

If the operations change the type of the elements, name both types: `Stream<std::string, int>` is a stream of strings made from
a source of integers. For `UBStream`, these are the type of the elements, the type before the last operation and the type of the
source, such as `UBStream<std::string, int, int>`. The simple type costs a few function calls per chunk of a `Stream`, and one or
two per element of a `UBStream`.

GCC needs much longer for long chains in debug builds (`-g`): about 4 seconds for 8 operations of a `Stream`, but 44 seconds for
12. Storing the first half with a named type, such as `Stream<int>`, brings that down to about 2 seconds. Clang and builds without
debug information are not affected.

### Keeping a copy with view
A view has its own copy of the source, so it can be used after the source has changed or is gone:

```c++
auto makeView = [] {
  std::vector<int> temporary{1, 2, 3};
  return streams::Stream<int>(temporary.begin(), temporary.end()).view();
};
auto view = makeView();
auto output = view.stream().map([](int element) { return element * 10; }).toVector();
// output: {10, 20, 30}
```

### From a file
```c++
std::istringstream file("the cat and the dog");// or std::ifstream file("story.txt");
std::istream_iterator<std::string> begin(file);
std::istream_iterator<std::string> end;
auto words = streams::UBStream<std::string>(std::move(begin), std::move(end)).toVector();
// words: {"the", "cat", "and", "the", "dog"}
```

### From a range or a function
`range` creates ascending integers, from the first one to the one before the last, or without an end:

```c++
auto squares = streams::UBStream<int>::range(1, 6).map([](int element) { return element * element; }).toVector();
auto large = streams::UBStream<int>::range(1000).filter([](int element) { return element % 7 == 0; }).limit(2).toVector();
// squares: {1, 4, 9, 16, 25}
// large: {1001, 1008}
```

`generate` calls a function for every element. The function may keep a state in variables it captures by value, and the stream
starts with their initial values every time it is used. To end the stream, return a `std::optional` that is empty:

```c++
auto fibonacci = streams::UBStream<int>::generate([a = 0, b = 1]() mutable {
  const int result = a;
  a = b;
  b += result;
  return result;
});
auto first = fibonacci.limit(8).toVector();
auto countdown = streams::UBStream<int>::generate([n = 3]() mutable { return n > 0 ? std::optional<int>(n--) : std::nullopt; }).toVector();
// first: {0, 1, 1, 2, 3, 5, 8, 13}
// countdown: {3, 2, 1}
```
`Stream` has both functions as well, but calls the function for up to 2,048 elements ahead. Prefer `UBStream` if that has side
effects, waits for something, or calculates numbers that grow too large. Neither is divided between threads by `parallel()`.

### From your own source
Implement `iterators::Iterator` to read from anything else. The source may be endless, as long as an operation such as
`limit` or `find` ends the processing:

```c++
struct Counter : iterators::Iterator<int> {
  bool hasNext() override { return true; }
  std::optional<int> next() override { return ++current; }
  void reset() override { current = 0; }
  int current = 0;
};

streams::UBStream<int> numbers(std::make_shared<Counter>());
auto squares = numbers.map([](int element) { return element * element; }).limit(5).toVector();
// squares: {1, 4, 9, 16, 25}
auto divisible = numbers.find([](int element) { return element % 7 == 0 && element % 9 == 0; });
// divisible: 63
```

<a name="transformations"></a>

## Transformations
Transformations return a new stream, and leave the source and the stream they are called on unchanged.

### Map
Replaces every element by the result of a function, which may have another type:

```c++
collection::SVector data{1, 2, 3};
auto output = data.stream()
                  .map([](int element) { return element * 2; })
                  .map([](int element) { return element + 100; })
                  .map([](int element) { return std::to_string(element) + " times"; })
                  .toVector();
// output: {"102 times", "104 times", "106 times"}
```

### Filter
Keeps the elements for which a function returns true:

```c++
collection::SVector data{70, 80, 90, 100, 110, 120};
auto output = data.stream().filter([](int element) { return element >= 100; }).toVector();
// output: {100, 110, 120}
```

### Skip
Leaves out a number of elements at the start:

```c++
collection::SVector data{1, 2, 3, 4, 5, 6, 7, 8};
auto output = data.stream().skip(4).toVector();
// output: {5, 6, 7, 8}
```

### Limit
Keeps a number of elements at the start, and stops reading the source after them:

```c++
collection::SVector data{1, 2, 3, 4, 5, 6, 7, 8};
auto output = data.stream().limit(4).toVector();
auto secondPage = data.stream().skip(3).limit(3).toVector();
// output: {1, 2, 3, 4}
// secondPage: {4, 5, 6}
```

### Take While, Take Until and Skip While
`takeWhile` keeps the elements before the first one that does not fulfil a condition, and stops reading there. `skipWhile`
leaves these out and keeps the rest. `takeUntil` ends the stream too, but includes the element that fulfils its condition:

```c++
collection::SVector temperatures{18, 21, 24, 31, 22, 19};
auto beforeAlarm = temperatures.stream().takeWhile([](int element) { return element < 30; }).toVector();
auto untilAlarm = temperatures.stream().takeUntil([](int element) { return element >= 30; }).toVector();
auto sinceAlarm = temperatures.stream().skipWhile([](int element) { return element < 30; }).toVector();
// beforeAlarm: {18, 21, 24}
// untilAlarm: {18, 21, 24, 31}
// sinceAlarm: {31, 22, 19}
```

### Scan
Like [reduce](#reduce), but passes on the result so far for every element. The initial value itself is not passed on, and its
type is the type of the results:

```c++
std::vector<int> payments{100, -30, 50, -20};
streams::UBStream<int> stream(payments.begin(), payments.end());
auto balances = stream.scan(1000, [](int balance, int payment) { return balance + payment; }).toVector();
// balances: {1100, 1070, 1120, 1100}
```

### Distinct Until Changed
Leaves out elements that are equal to the one right before them, which requires `operator==`. Unlike `distinct`, this keeps the
order and remembers only one element, so it also suits sources without an end:

```c++
std::vector<std::string> states{"idle", "idle", "busy", "busy", "idle"};
streams::UBStream<std::string> stream(states.begin(), states.end());
auto changes = stream.distinctUntilChanged().toVector();
// changes: {"idle", "busy", "idle"}
```

### Peek
Calls a function with every element that passes, for example to log it, and passes on the same elements:

```c++
collection::SVector data{1, 2, 3, 4};
std::vector<int> seen;
auto even = data.stream().peek([&](int element) { seen.push_back(element); }).filter([](int element) { return element % 2 == 0; }).toVector();
// seen: {1, 2, 3, 4}
// even: {2, 4}
```
`Stream` processes chunks, so the function may see up to 2,048 elements even if a later operation such as `limit` needs fewer.
`UBStream` passes on one element at a time.

### Concat With and Start With
`concatWith` adds the elements of another stream at the end. `startWith` adds a stream or single values at the start:

```c++
collection::SVector morning{8, 9};
collection::SVector evening{19, 20};
auto both = morning.stream().concatWith(evening.stream()).toVector();
auto withStart = morning.stream().startWith(6, 7).toVector();
// both: {8, 9, 19, 20}
// withStart: {6, 7, 8, 9}
```

### Zip With
Combines the first elements of two streams, then the second ones, and so on, until one of the streams ends. Without a function,
the result consists of pairs:

```c++
std::vector<std::string> names{"disk", "memory", "network"};
std::vector<int> percentages{80, 35, 5};
streams::UBStream<std::string> stream(names.begin(), names.end());
streams::UBStream<int> usage(percentages.begin(), percentages.end());
auto texts = stream.zipWith(usage, [](const std::string &name, int percentage) { return name + " " + std::to_string(percentage) + "%"; }).toVector();
auto changes = usage.zipWith(usage.skip(1), [](int before, int after) { return after - before; }).toVector();
// texts: {"disk 80%", "memory 35%", "network 5%"}
// changes: {-45, -30}
```
`UBStream` reads both streams one element at a time, so both may be endless. If both have the same source, it has to be possible
to read that at two positions. This is not the case for files and for your own sources, unless they implement `restarted()`.
`zipWith` throws `std::invalid_argument` for these. `Stream` first reads the whole second stream into memory.

### Index
Numbers the elements, starting with 0. The results are pairs of a number and an element:

```c++
collection::SVector<std::string> lines{"first", "second"};
auto output = lines.stream().index().map([](const auto &line) { return std::to_string(line.first + 1) + ": " + line.second; }).toVector();
// output: {"1: first", "2: second"}
```

### Default If Empty
Returns a single value if there are no elements:

```c++
collection::SVector data{1, 2, 3};
auto output = data.stream().filter([](int element) { return element > 5; }).defaultIfEmpty(-1).toVector();
// output: {-1}
```

### Repeat
Starts over when the stream ends, either without an end or for a number of additional times. The source has to support being read
more than once, which files do not.

```c++
collection::SVector<std::string> colors{"red", "green"};
auto rows = colors.stream().repeat().limit(5).toVector();
auto twice = colors.stream().repeat(1).toVector();
// rows: {"red", "green", "red", "green", "red"}
// twice: {"red", "green", "red", "green"}
```

### Distinct
Removes duplicates. The remaining elements are sorted, which requires `operator<`. Only for `Stream`.

```c++
collection::SVector data{5, 3, 3, 1, 4, 4, 5};
auto output = data.stream().distinct().toVector();
// output: {1, 3, 4, 5}
```

### Sorted
Sorts the elements in ascending order, which requires `operator<`, or with a function telling whether the first of two
elements comes first. Only for `Stream`.

```c++
collection::SVector data{121, 12, 123, 41, 59};
auto ascending = data.stream().sorted().toVector();
auto descending = data.stream().sorted(std::greater<>()).toVector();
auto byLastDigit = data.stream().sorted([](int a, int b) { return a % 10 < b % 10; }).toVector();
// ascending: {12, 41, 59, 121, 123}
// descending: {123, 121, 59, 41, 12}
```
Elements that compare as equal, such as 121 and 41 by their last digit, may end up in any order.

### Reverse
Reverses the order. Only for `Stream`.

```c++
collection::SVector data{1, 2, 3, 4, 5};
auto output = data.stream().reverse().toVector();
// output: {5, 4, 3, 2, 1}
```

### Flatten
Replaces every container by its elements, after applying a function to them. Only for `UBStream`.

```c++
std::vector<std::vector<int>> data{{1, 2, 3}, {4, 5}, {}, {6}};
streams::UBStream<std::vector<int>> stream(data.begin(), data.end());
auto output = stream.flatten([](int element) { return element * 10; }).toVector();
// output: {10, 20, 30, 40, 50, 60}
```

### Sliding Window
Passes on the last elements together, for every new element. Only for `UBStream`.

```c++
std::vector<int> data{1, 2, 3, 4, 5};
streams::UBStream<int> stream(data.begin(), data.end());
auto output = stream.sliding(3).toVector();
// output: {{1, 2, 3}, {2, 3, 4}, {3, 4, 5}}
```
A window is a streamable collection. This calculates a moving average:

```c++
std::vector<double> prices{110, 214, 312, 412};
streams::UBStream<double> stream(prices.begin(), prices.end());
auto movingAverage = stream.sliding(2).map([](auto window) { return window.stream().collect(Collectors::averaging()); }).toVector();
// movingAverage: {162, 263, 362}
```

### Fixed Window
Passes on every group of elements once. Elements at the end that do not fill a window are left out. Only for `UBStream`.

```c++
std::vector<int> data{1, 2, 3, 4, 5, 6, 7};
streams::UBStream<int> stream(data.begin(), data.end());
auto output = stream.fixed(3).toVector();
// output: {{1, 2, 3}, {4, 5, 6}}
```

### Buffer
Like a window, but with any distance between the first elements of two groups, and including the elements at the end that do not
fill a group. Only for `UBStream`.

```c++
auto data = streams::UBStream<int>::range(1, 8);
auto pages = data.buffer(3).toVector();
auto overlapping = data.buffer(4, 3).toVector();
auto samples = data.buffer(1, 3).toVector();
// pages: {{1, 2, 3}, {4, 5, 6}, {7}}
// overlapping: {{1, 2, 3, 4}, {4, 5, 6, 7}, {7}}
// samples: {{1}, {4}, {7}}
```

### Buffer Until and Buffer While
Group elements by a condition. With `bufferUntil`, an element that fulfils it ends a group, or starts one if the second argument
is `true`. With `bufferWhile`, only elements that fulfil it are part of the groups, and all others separate them. Only for
`UBStream`.

```c++
std::vector<std::string> log{"start", "read", "start", "write", "close"};
streams::UBStream<std::string> stream(log.begin(), log.end());
auto runs = stream.bufferUntil([](const std::string &line) { return line == "start"; }, true).toVector();
auto between = stream.bufferWhile([](const std::string &line) { return line != "start"; }).toVector();
// runs: {{"start", "read"}, {"start", "write", "close"}}
// between: {{"read"}, {"write", "close"}}
```

<a name="reductions"></a>

## Reductions
Reductions process the stream and return a result. Only the matches, `head` and `find` can stop early. All others read every
element, so on a source without an end, use `limit` before them.

<a name="reduce"></a>

### Reduce
Combines all elements with a function, starting with an initial value.

```c++
collection::SVector data{1, 2, 3, 4, 5};
auto product = data.stream().reduce(1, [](int a, int b) { return a * b; });
// product: 120
```

### Sum and Count
```c++
collection::SVector data{12, 2, 13, 4, 5};
auto sum = data.stream().sum();
auto count = data.stream().filter([](int element) { return element > 4; }).count();
// sum: 36
// count: 3
```
The sum has the type of the elements, so a sum of many or large `int` values can overflow. Use `Collectors::summingLong`
for those:

```c++
collection::SVector large{2000000000, 2000000000, 2000000000};
auto total = large.stream().collect(Collectors::summingLong([](int element) { return element; }));
// total: 6000000000
```

### Min and Max
The result is empty if there are no elements. Elements are compared with `operator<`, see
[Smallest and largest](#smallest-and-largest) for other ways.

```c++
collection::SVector data{12, 2, 13, 4, 5};
auto smallest = data.stream().min();
auto largest = data.stream().max();
auto nothing = data.stream().filter([](int element) { return element > 100; }).max();
// smallest: 2
// largest: 13
// nothing: empty
```

Leave out floating point values that are not a number first, for example with `filter`. No value is smaller or larger than those, so
the result depends on their position, and can be another one with `parallel()`.

### Match
Checks whether all, any or none of the elements fulfil a condition. This stops as soon as the result is known.

```c++
collection::SVector data{21, 20, 10, 16, 40, 50};
auto all = data.stream().allMatch([](int element) { return element >= 10; });
auto any = data.stream().anyMatch([](int element) { return element > 50; });
auto none = data.stream().noneMatch([](int element) { return element < 0; });
// all: true
// any: false
// none: true
```

### Head, Tail and Find
Return the first element, the last one, and the first one that fulfils a condition. The result is empty if there is none.

```c++
collection::SVector data{21, 20, 10, 16, 40, 50};
auto first = data.stream().head();
auto last = data.stream().tail();
auto found = data.stream().find([](int element) { return element % 8 == 0; });
auto missing = data.stream().find([](int element) { return element > 50; }).value_or(-1);
// first: 21
// last: 50
// found: 16
// missing: -1
```

### For Each
Calls a function with every element, in order:

```c++
collection::SVector data{1, 2, 3};
std::ostringstream out;// or std::cout
data.stream().map([](int element) { return element * 2; }).forEach([&](int element) { out << element << ";"; });
auto text = out.str();
// text: "2;4;6;"
```

### Containers
`toVector`, `toList`, `toDeque`, `toSet` and `toUnorderedSet` return the elements in a container. For other containers
see [Collect as containers](#collect-as-containers).

```c++
collection::SVector data{3, 1, 2, 3, 1};
auto list = data.stream().toList();
auto set = data.stream().toSet();
// list: {3, 1, 2, 3, 1}
// set: {1, 2, 3}
```

### Grouped By
Groups elements into a `std::unordered_map`. Only for `Stream`. [The collectors](#group-by) can also process the groups.

```c++
collection::SVector data{1, 2, 3, 4, 5};
auto groups = data.stream().groupedBy([](int element) { return element % 2 == 0 ? "even" : "odd"; });
auto even = groups["even"];
auto odd = groups["odd"];
// even: {2, 4}
// odd: {1, 3, 5}
```

<a name="parallel-streams"></a>

## Parallel Streams
`parallel()` returns a stream that processes its elements on several threads. It applies to all operations, wherever it
is called, and results keep their order. Only for `Stream`.

```c++
collection::SVector data{1, 4, 9, 16, 25};
auto roots = data.stream().parallel().map([](int element) { return std::sqrt(element); }).toVector();
// at most 4 threads, including the calling one
auto sum = data.stream().parallel(4).map([](int element) { return std::sqrt(element); }).sum();
// roots: {1, 2, 3, 4, 5}
// sum: 15
```

### When to use it
Handing work to threads takes about 30 to 200 microseconds, so anything shorter gets slower. It helps with slow functions
or many elements. [The benchmarks](Benchmark.md) show what to expect.

This counts the prime numbers up to 20,000, which is slow enough to benefit:

```c++
std::vector<int> candidates(20000);
std::iota(candidates.begin(), candidates.end(), 1);
const auto isPrime = [](int number) {
  for (int divisor = 2; divisor * divisor <= number; divisor++) {
    if (number % divisor == 0) {
      return false;
    }
  }
  return number > 1;
};
auto primes = streams::Stream<int>(candidates.begin(), candidates.end()).parallel().filter(isPrime).count();
// primes: 2262
```

### What runs in parallel

| Operation | With `parallel()` |
|---|---|
| `map`, `filter`, `peek` | On several threads |
| `reduce`, `sum`, `count`, `min`, `max`, `head`, `tail`, `find`, matches | On several threads |
| `sorted` | On several threads, as are the operations before it. Operations after it use the calling thread |
| `distinct` | Like `sorted` for integers and strings. Otherwise only the operations before it use several threads |
| `reverse` | Only the operations before it use several threads |
| `collect` with `Collectors`, except `toContainer` | On several threads. They also combine the partial results of sets and groups, other results are combined on the calling thread |
| `groupedBy`, `toSet()`, `toUnorderedSet()` | Like the collectors |
| `collect` with `toContainer`, `forEach`, `toVector()`, `toList()`, `toDeque()` | `map` and `filter` use several threads, the rest the calling thread. The mapped elements are stored in between |
| `limit`, `skip`, `takeWhile`, `takeUntil`, `skipWhile`, `scan`, `distinctUntilChanged`, `concatWith`, `startWith`, `zipWith`, `index`, `defaultIfEmpty`, `repeat` | Operations before them use the calling thread |

Only vectors and arrays can be divided. Other sources work, but use the calling thread. To process them in parallel, copy
the elements first:

```c++
collection::SSet<int> numbers{1, 2, 3, 4, 5};
auto copy = numbers.stream().view();
auto sum = copy.stream().parallel().map([](int element) { return element * element; }).sum();
// sum: 55
```

Grouping and sets gain the most when there are few groups or many duplicates. With as many groups or distinct values as
elements, filling the resulting map or set takes most of the time, which only one thread can do. `parallel()` then helps
little, or not at all.

### Writing safe functions
Functions passed to `map`, `filter`, `peek`, `sorted`, `groupedBy`, `reduce`, `find`, the matches and `Collectors` run on several
threads at the same time. They must not modify shared data without synchronization. Often a collector does the same without
shared data:

```c++
collection::SVector words{"apple", "boy", "avocado", "cat", "banana"};

// wrong: several threads modify the map at the same time
// std::map<char, int> counts;
// words.stream().parallel().map([&](std::string word) { return ++counts[word[0]]; }).count();

auto counts = words.stream().parallel().collect(
    Collectors::groupingByOrdered<std::string>([](const std::string &word) { return word[0]; }, Collectors::counting()));
// counts: {'a': 2, 'b': 2, 'c': 1}
```

A `std::atomic` is enough for simple cases:

```c++
collection::SVector<std::string> inputs{"1", "2", "x", "4"};
std::atomic<int> invalid{0};
auto sum = inputs.stream().parallel().map([&](const std::string &input) {
  if (std::isdigit(static_cast<unsigned char>(input[0])) == 0) {
    ++invalid;
    return 0;
  }
  return std::stoi(input);
}).sum();
auto failures = invalid.load();
// sum: 7
// failures: 1
```

The function passed to `forEach` runs on the calling thread and in order, so it may modify anything:

```c++
collection::SVector data{1, 2, 3};
std::vector<int> collected;
data.stream().parallel().map([](int element) { return element * 2; }).forEach([&](int element) { collected.push_back(element); });
// collected: {2, 4, 6}
```

The functions passed to `reduce` and `Collectors::reducing` must be associative: `(a + b) + c` has to equal `a + (b + c)`. This
is true for sums, products, minimum, maximum and joining strings, but not for differences or averages. Sums of floating
point numbers may differ in the last digits.

### Exceptions
If functions throw, the calling thread receives the exception from the earliest part of the source that failed:

```c++
collection::SVector<std::string> inputs{"1", "two", "3"};
std::string message;
try {
  inputs.stream().parallel().map([](const std::string &input) {
    if (std::isdigit(static_cast<unsigned char>(input[0])) == 0) {
      throw std::invalid_argument("not a number: " + input);
    }
    return std::stoi(input);
  }).sum();
} catch (const std::invalid_argument &error) {
  message = error.what();
}
// message: "not a number: two"
```

### Using your own thread pool
All parallel streams share one pool, which starts threads when they are first needed and reuses them. Pass a `ThreadPool` to
use other threads:

```c++
streams::ThreadPool pool(4);
collection::SVector data{1, 2, 3, 4};
auto sum = data.stream().parallel(pool).map([](int element) { return element * element; }).sum();
auto large = data.stream().parallel(pool).filter([](int element) { return element > 2; }).toVector();
// sum: 30
// large: {3, 4}
```

This does not make a single stream faster, but it lets you

- limit the threads of several streams together: `parallel(4)` limits only one stream, while a pool of 4 never has more than 4
  threads, however many streams use it at the same time
- keep work apart, so that slow background work does not take threads away from other streams
- decide when the threads end: the destructor of the pool stops them, while the shared ones exist until the program ends.

Each thread that runs a stream takes part in the work, in addition to the threads of the pool. A stream using a pool of 4 runs on
up to 5 threads, and with `ThreadPool pool(0)` it runs on the calling thread only. If `parallel` is called more than once, the
last call counts.

The pool has to outlive the streams that use it. Several threads may use the same pool at the same time, but each of them needs
its own stream: a stream and its copies share their position in the source.

### Linking
Programs using streams may have to be linked with the thread library, for example with `-pthread`. The CMake target
`streams4cpp` does this.

## Tips for Speed
- **Build with optimization**, such as `-DCMAKE_BUILD_TYPE=Release`. Without it, streams are many times slower.
- **Pass lambdas instead of the names of functions.** Compilers often cannot look into a function that is passed by its name,
  because the stream only gets a pointer to it. With a lambda they can, and may process several elements at once:

```c++
struct Shapes {
  static double area(double radius) { return radius * radius * 3; }
};
collection::SVector radii{1.0, 2.0, 3.0};
auto slower = radii.stream().map(Shapes::area).sum();
auto faster = radii.stream().map([](double radius) { return Shapes::area(radius); }).sum();
// slower: 42
// faster: 42
```

- **End with `count` or `sum` right after a `filter`** if that is all you need. `Stream` then does not store the matches, and
  `UBStream` does not need the CPU to guess which elements match. This also works with `Collectors::counting()`, and with sums of
  integers. How much faster it is depends on the data: most if matches come in no particular order.
- **Prefer `sum` to `reduce` for adding up the results of a `map`.** `sum` uses them directly, while `reduce` stores them first.
- **Compile for your own CPU** with `-march=native` if the program only runs on that kind of machine. The compiler can then use its
  newest vector instructions.
- **Avoid streams for a few elements in hot code**, as creating a stream allocates memory.
- See [Parallel Streams](#parallel-streams) for using several threads.

## Collectors
Collectors are reductions for common tasks. They can be combined with each other, and work with `Stream` and `UBStream`.
Some of the examples use these blog posts:

```c++
enum BlogPostType { NEWS, REVIEW, GUIDE };

struct BlogPost {
  std::string title;
  std::string author;
  BlogPostType type;
  int likes;
};

collection::SVector<BlogPost> posts{
    {"Release 2", "Ada", NEWS, 10},
    {"Fast loops", "Bob", GUIDE, 40},
    {"New laptop", "Ada", REVIEW, 25},
    {"First steps", "Ada", GUIDE, 30},
    {"Conference", "Bob", NEWS, 6}};
```

<a name="group-by"></a>

### Group by
`groupingByOrdered` returns a `std::map`, and `groupingBy` a `std::unordered_map`, which is faster if the order of the keys
does not matter. The type of the elements has to be given.

#### Group by on Single Column
```c++
std::map<BlogPostType, std::vector<BlogPost>> byType = posts.stream().collect(
    Collectors::groupingByOrdered<BlogPost>([](const BlogPost &post) { return post.type; }));
auto guides = byType[GUIDE].size();
auto firstGuide = byType[GUIDE][0].title;
// guides: 2
// firstGuide: "Fast loops"
```

#### Group by on Several Columns
```c++
auto byTypeAndAuthor = posts.stream().collect(
    Collectors::groupingByOrdered<BlogPost>([](const BlogPost &post) { return std::pair{post.type, post.author}; }));
auto newsByAda = byTypeAndAuthor[{NEWS, "Ada"}][0].title;
// newsByAda: "Release 2"
```
With `groupingBy`, such a key needs a hash function, which can be passed after the other arguments.

#### Process the groups
A second collector processes the elements of every group:

```c++
auto likesByType = posts.stream().collect(
    Collectors::groupingByOrdered<BlogPost>([](const BlogPost &post) { return post.type; },
                                            Collectors::summingLong([](const BlogPost &post) { return post.likes; })));
// likesByType: {0: 16, 1: 25, 2: 70}

auto averageByAuthor = posts.stream().collect(
    Collectors::groupingByOrdered<BlogPost>([](const BlogPost &post) { return post.author; },
                                            Collectors::averaging([](const BlogPost &post) { return post.likes; })));
// averageByAuthor: {"Ada": 21.6667, "Bob": 23}

auto titlesByAuthor = posts.stream().collect(
    Collectors::groupingByOrdered<BlogPost>([](const BlogPost &post) { return post.author; },
                                            Collectors::mapping([](const BlogPost &post) { return post.title; }, Collectors::joining(", "))));
// titlesByAuthor: {"Ada": "Release 2, New laptop, First steps", "Bob": "Fast loops, Conference"}
```

#### Cascading Group by
The second collector may group again:

```c++
auto countByAuthorAndType = posts.stream().collect(
    Collectors::groupingByOrdered<BlogPost>([](const BlogPost &post) { return post.author; },
                                            Collectors::groupingByOrdered<BlogPost>([](const BlogPost &post) { return post.type; }, Collectors::counting())));
// countByAuthorAndType: {"Ada": {0: 1, 1: 1, 2: 1}, "Bob": {0: 1, 2: 1}}
```

### Partitioning by
Groups by a condition, into a `std::unordered_map<bool, ...>`:

```c++
collection::SVector data{21, 20, 29, 10, 17, 16, 40, 50};
auto parts = data.stream().collect(Collectors::partitioningBy<int>([](int element) { return element % 2 == 0; }));
auto even = parts[true];
auto odd = parts[false];
// even: {20, 10, 16, 40, 50}
// odd: {21, 29, 17}

auto counts = data.stream().collect(Collectors::partitioningBy<int>([](int element) { return element > 100; }, Collectors::counting()));
auto sides = counts.size();
// sides: 1
```
A side without elements is missing in the result, as in the second example, where no element is above 100.

### Mapping
Applies a function before another collector, which is most useful inside of `groupingBy`:

```c++
auto authors = posts.stream().collect(Collectors::mapping([](const BlogPost &post) { return post.author; }, Collectors::toSet<std::string>()));
// authors: {"Ada", "Bob"}
```

### Collecting and Then
Applies a function to the result of another collector:

```c++
struct Summary {
  size_t count;
  std::string best;
};
auto summaries = posts.stream().collect(Collectors::groupingByOrdered<BlogPost>(
    [](const BlogPost &post) { return post.author; },
    Collectors::collectingAndThen(Collectors::toVector<BlogPost>(), [](std::vector<BlogPost> group) {
      const auto best = std::max_element(group.begin(), group.end(), [](const auto &a, const auto &b) { return a.likes < b.likes; });
      return Summary{group.size(), best->title};
    })));
auto adaCount = summaries["Ada"].count;
auto adaBest = summaries["Ada"].best;
// adaCount: 3
// adaBest: "First steps"
```

### Joining string
The parameters are the delimiter, a space by default, a prefix and a suffix:

```c++
collection::SVector words{"apple", "boy", "cat"};
auto joined1 = words.stream().collect(Collectors::joining());
auto joined2 = words.stream().collect(Collectors::joining(","));
auto joined3 = words.stream().collect(Collectors::joining(", ", "[", "]"));
// joined1: "apple boy cat"
// joined2: "apple,boy,cat"
// joined3: "[apple, boy, cat]"
```

### Counting
```c++
auto count = posts.stream().collect(Collectors::counting());
// count: 5
```

<a name="summing"></a>

### Summing
`summingLong` converts every value to `long`, and `summingDouble` to `double`:

```c++
collection::SVector data{1.5, 2.5, 3.5};
auto sum1 = data.stream().collect(Collectors::summingDouble([](double element) { return element; }));
auto sum2 = data.stream().collect(Collectors::summingLong([](double element) { return element; }));
// sum1: 7.5
// sum2: 6
```

### Averaging
```c++
collection::SVector data{12, 2, 13, 4, 5};
auto average = data.stream().collect(Collectors::averaging([](int element) { return element; }));
// average: 7.2
```
The average of no elements is not a number, which `std::isnan` can check.

<a name="smallest-and-largest"></a>

### Smallest and largest
`minBy` and `maxBy` compare elements with a function. The result is empty if there are no elements, and the first one if
several are equal.

```c++
const auto byLikes = [](const BlogPost &a, const BlogPost &b) { return a.likes < b.likes; };
auto most = posts.stream().collect(Collectors::maxBy<BlogPost>(byLikes))->title;
auto fewest = posts.stream().collect(Collectors::minBy<BlogPost>(byLikes))->title;
// most: "Fast loops"
// fewest: "Conference"
```

### Reducing
Like [reduce](#reduce), but can be combined with other collectors:

```c++
collection::SVector data{1, 2, 3, 4, 5, 6};
auto products = data.stream().collect(Collectors::groupingByOrdered<int>(
    [](int element) { return element % 2 == 0; }, Collectors::reducing<int>(1, [](int a, int b) { return a * b; })));
// products: {false: 15, true: 48}
```

<a name="collect-as-containers"></a>

### Collect as containers
```c++
collection::SVector data{3, 1, 2, 3};
auto vector = data.stream().collect(Collectors::toVector<int>());
auto set = data.stream().collect(Collectors::toSet<int>());
auto descending = data.stream().collect(Collectors::toSet<int>(std::greater<int>()));
// vector: {3, 1, 2, 3}
// set: {1, 2, 3}
// descending: {3, 2, 1}
```

#### Collect as any container
`toContainer` adds the elements to a copy of the given container:

```c++
collection::SVector data{3, 1, 2, 3};
auto list = data.stream().collect(Collectors::toContainer(std::list<int>()));
auto extended = data.stream().collect(Collectors::toContainer(std::deque<int>{0, 0}));
// list: {3, 1, 2, 3}
// extended: {0, 0, 3, 1, 2, 3}
```

#### Collect as map
The parameters are functions returning the key and the value. If a key occurs several times, the last value is used, unless
a third function combines them. It gets the value so far and the next one:

```c++
auto lastTitle = posts.stream().collect(Collectors::toMap<BlogPost>([](const BlogPost &post) { return post.author; },
                                                                    [](const BlogPost &post) { return post.title; }));
auto likes = posts.stream().collect(Collectors::toMap<BlogPost>([](const BlogPost &post) { return post.author; },
                                                                [](const BlogPost &post) { return post.likes; },
                                                                [](int a, int b) { return a + b; }));
// lastTitle: {"Ada": "First steps", "Bob": "Conference"}
// likes: {"Ada": 65, "Bob": 46}
```

### Write your own Collector
A `streams::Collector` consists of three functions: one creating a container, one adding an element to it, and one turning
it into the result. An optional fourth function adds a container with later elements to one with earlier elements, and may
run on several threads at the same time, for different containers. With it,
[parallel streams](#parallel-streams) fill several containers at the same time. Without it, collecting takes place on the
calling thread.

This finds the smallest and largest element at once:

```c++
struct Range {
  int smallest = std::numeric_limits<int>::max();
  int largest = std::numeric_limits<int>::min();
};
const auto toRange = [] {
  return streams::Collector{[] { return Range(); },
                            [](Range &range, int element) {
                              range.smallest = std::min(range.smallest, element);
                              range.largest = std::max(range.largest, element);
                            },
                            [](Range &range) { return std::pair{range.smallest, range.largest}; },
                            [](Range &range, Range &&later) {
                              range.smallest = std::min(range.smallest, later.smallest);
                              range.largest = std::max(range.largest, later.largest);
                            }};
};
collection::SVector data{12, 2, 13, 4, 5};
auto range = data.stream().parallel().collect(toRange());
// range: (2, 13)
```
The first function must return an empty container, as it is called once for every part of the source.

## Common Mistakes
- **The source is gone.** A stream refers to its container. Do not create streams of temporary containers, and do not add
  or remove elements while a stream uses them. Use [view](#keeping-a-copy-with-view) if the source may change.
- **Nothing happens.** Transformations alone do not process anything. End the chain with a reduction such as `forEach`.
- **The result is not used.** `parallel()` and the transformations return a new stream, and do not change the existing one.
- **Side effects in `map` or `filter`.** `Stream` processes elements in chunks, so do not depend on the order in which
  different operations are called, or on every element being processed when `limit` or `find` ends early.
- **An empty result is read.** `head`, `tail`, `find`, `min` and `max` return a `std::optional`. Check it or use `value_or`.

<!-- {% endraw %} -->
