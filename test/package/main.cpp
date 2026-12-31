#include "all_headers.h"

#include <iostream>
#include <vector>

int sumOfUnbounded(const std::vector<int> &data);

int main() {
  const std::vector<int> data{1, 2, 3, 4};
  const auto sum = aalbatross::utils::streams::Stream<int>(data.begin(), data.end()).parallel(2).map([](int x) { return x * 2; }).sum();
  std::cout << sum << " " << sumOfUnbounded(data) << "\n";
  return sum == 20 && sumOfUnbounded(data) == 10 ? 0 : 1;
}
