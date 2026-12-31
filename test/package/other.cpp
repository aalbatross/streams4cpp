#include "all_headers.h"

#include <vector>

int sumOfUnbounded(const std::vector<int> &data) {
  return aalbatross::utils::streams::UBStream<int>(data.begin(), data.end()).sum();
}
