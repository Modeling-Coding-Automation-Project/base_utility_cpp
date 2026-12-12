#ifndef BASE_UTILITY_SORT_TESTS_HPP_
#define BASE_UTILITY_SORT_TESTS_HPP_

#include "base_utility.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <initializer_list>
#include <iostream>
#include <limits>
#include <numeric>
#include <random>
#include <vector>

namespace SortTests {

// Reuse the vector's storage across inputs. Exact equality also checks that
// sorting did not lose or duplicate any values.
template <typename T, std::size_t N>
bool check_input(const std::array<T, N> &input, std::vector<T> &values) {
  std::array<T, N> expected = input;
  std::sort(expected.begin(), expected.end());
  std::array<T, N> actual = input;
  Base::Utility::sort(actual);
  if (actual != expected) {
    std::cerr << "sort(array) failed at N=" << N << '\n';
    return false;
  }

  const std::size_t capacity = values.capacity();
  for (bool fixed : {false, true}) {
    std::copy(input.begin(), input.end(), values.begin());
    if (fixed) {
      Base::Utility::sort<T, N>(values);
    } else {
      Base::Utility::sort(values);
    }
    if (values.size() != N || values.capacity() != capacity ||
        !std::equal(expected.begin(), expected.end(), values.begin())) {
      std::cerr << (fixed ? "sort<T, N>" : "sort")
                << "(vector) failed at N=" << N << '\n';
      return false;
    }
  }
  return true;
}

template <std::size_t N> bool check_length() {
  std::array<int, N> input = {};
  std::vector<int> values(N);
  std::iota(input.begin(), input.end(), 0);
  if (input.size() < 2) {
    return check_input(input, values);
  }
  if (input.size() <= 8) {
    for (bool more = true; more;
         more = std::next_permutation(input.begin(), input.end())) {
      if (!check_input(input, values)) {
        return false;
      }
    }
  }

  // Ascending, almost sorted, descending, constant and organ-pipe inputs.
  if (!check_input(input, values)) {
    return false;
  }
  std::swap(input[N / 2 - 1], input[N / 2]);
  if (!check_input(input, values)) {
    return false;
  }
  std::swap(input[N / 2 - 1], input[N / 2]);
  std::reverse(input.begin(), input.end());
  if (!check_input(input, values)) {
    return false;
  }
  input.fill(-1);
  if (!check_input(input, values)) {
    return false;
  }
  for (std::size_t i = 0; i < N; ++i) {
    input[i] = static_cast<int>(std::min(i, N - i - 1));
  }
  if (!check_input(input, values)) {
    return false;
  }
  std::minstd_rand random(42);
  for (int trial = 0; trial < 32; ++trial) {
    const int range = trial % 2 == 0 ? 5 : 100000;
    for (int &value : input) {
      value = static_cast<int>(random() % range) - range / 2;
    }
    if (!check_input(input, values)) {
      return false;
    }
  }
  return true;
}

template <std::size_t... N> bool check_lengths() {
  for (bool passed : {check_length<N>()...}) {
    if (!passed) {
      return false;
    }
  }
  return true;
}

template <typename T> bool check_floating_point() {
  const std::array<T, 5> simple = {{T(5), T(3), T(4), T(1), T(2)}};
  std::vector<T> simple_values(simple.size());
  const T inf = std::numeric_limits<T>::infinity();
  const std::array<T, 8> input = {
      {T(0.25), inf, T(-3.5), T(0), -inf, T(0.25), T(-0.125), T(100)}};
  std::vector<T> values(input.size());
  return check_input(simple, simple_values) && check_input(input, values);
}

// Exercise both sides of the 16-bit index limit in sort(vector).
template <std::size_t N> bool check_large_vector() {
  std::vector<int> input(N);
  std::iota(input.begin(), input.end(), 0);
  std::minstd_rand random(42);
  std::shuffle(input.begin(), input.end(), random);

  const int *storage = input.data();
  Base::Utility::sort(input);
  if (input.size() != N || input.data() != storage) {
    std::cerr << "Vector storage changed at N=" << N << '\n';
    return false;
  }
  for (std::size_t i = 0; i < N; ++i) {
    if (input[i] != static_cast<int>(i)) {
      std::cerr << "sort(vector) failed at N=" << N << ", i=" << i << '\n';
      return false;
    }
  }
  return true;
}

inline bool check_heap_fallback() {
  std::array<int, 1024> input;
  std::minstd_rand random(42);
  for (int &value : input) {
    value = static_cast<int>(random() % 101) - 50;
  }
  std::array<int, 1024> expected = input;
  std::sort(expected.begin(), expected.end());
  // Exhaust the depth budget immediately, independently of pivot selection.
  Base::Utility::SortDetail::bounded_sort<1024>(input.data(), input.size(), 0);
  return input == expected;
}

// Exercise move-only elements and a user-defined order. The comparison budget
// catches regressions to a quadratic sort on already ordered inputs.
struct Counted {
  std::size_t id;
  std::size_t *comparisons;

  Counted() = default;
  Counted(Counted &&) = default;
  Counted &operator=(Counted &&) = default;

  bool operator<(const Counted &other) const {
    ++(*comparisons);
    // Adjacent IDs compare equivalent, so their relative order is unspecified.
    return id / 2 > other.id / 2;
  }
};

inline bool check_comparisons() {
  std::size_t comparisons = 0;
  constexpr std::size_t length = 1024;
  std::array<Counted, length> input;
  for (std::size_t i = 0; i < input.size(); ++i) {
    input[i].id = i;
    input[i].comparisons = &comparisons;
  }
  for (int pass = 0; pass < 3; ++pass) {
    if (pass == 2) {
      std::minstd_rand random(42);
      std::shuffle(input.begin(), input.end(), random);
    }
    comparisons = 0;
    Base::Utility::sort(input);
    if (comparisons > 100 * input.size()) {
      return false;
    }
    std::array<bool, length> seen = {};
    for (std::size_t i = 0; i < input.size(); ++i) {
      const std::size_t id = input[i].id;
      if (id >= length || seen[id] || id / 2 != (length - i - 1) / 2) {
        return false;
      }
      seen[id] = true;
    }
  }
  return true;
}

template <typename Container> bool check_ranges(Container &values) {
  const Container original = values;
  Base::Utility::quick_sort(values, -1, 4);
  Base::Utility::quick_sort(values, 1, 7);
  Base::Utility::quick_sort(values, 5, 2);
  if (Base::Utility::partition_for_sort(values, -1, 4) != -1 ||
      Base::Utility::partition_for_sort(values, 1, 7) != -1 ||
      Base::Utility::partition_for_sort(values, 5, 2) != -1 ||
      values != original) {
    return false;
  }
  if (Base::Utility::partition_for_sort(values, 1, 5) != 3 || values[1] >= 3 ||
      values[2] >= 3 || values[3] != 3 || values[4] < 3 || values[5] < 3) {
    return false;
  }
  Base::Utility::quick_sort(values, 1, 5);
  const int expected[] = {99, -1, 1, 3, 3, 4, -99};
  return std::equal(values.begin(), values.end(), expected);
}

inline bool run() {
  std::array<int, 7> array = {{99, 4, 3, -1, 1, 3, -99}};
  std::vector<int> values(array.begin(), array.end());
  Base::Utility::sort<int, 6>(values);
  Base::Utility::sort<int, 8>(values);
  if (values.size() != array.size() ||
      !std::equal(array.begin(), array.end(), values.begin()) ||
      !check_ranges(array) || !check_ranges(values)) {
    std::cerr << "Sort range or fixed-size vector check failed.\n";
    return false;
  }
  if (!check_heap_fallback() || !check_comparisons()) {
    std::cerr << "Heap fallback, ordering or comparison budget check failed.\n";
    return false;
  }
  const std::array<int, 4> limits = {{0, std::numeric_limits<int>::max(), -1,
                                      std::numeric_limits<int>::min()}};
  std::vector<int> extremes(limits.size());
  std::array<bool, 129> bits = {};
  std::vector<bool> flags(bits.size());
  for (std::size_t i = 0; i < bits.size(); ++i) {
    bits[i] = i % 3 == 0;
  }
  return check_input(limits, extremes) && check_input(bits, flags) &&
         check_floating_point<float>() && check_floating_point<double>() &&
         check_large_vector<65535>() && check_large_vector<65536>() &&
         check_lengths<0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 15, 16, 17, 19, 20, 21, 23,
                       24, 25, 31, 32, 33, 63, 64, 65, 127, 128, 129, 255,
                       256, 257, 4097>();
}

} // namespace SortTests

#endif // BASE_UTILITY_SORT_TESTS_HPP_
