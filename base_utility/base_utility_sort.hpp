/**
 * @file base_utility_sort.hpp
 * @brief Internal, allocation-free sorting algorithms for base_utility.hpp.
 */
#ifndef BASE_UTILITY_SORT_HPP_
#define BASE_UTILITY_SORT_HPP_

#include <climits>
#include <cstddef>
#include <limits>
#include <memory>
#include <type_traits>
#include <utility>
#include <vector>

namespace Base {
namespace Utility {
namespace SortDetail {

// Reorder scalars with conditional selects. Avoid copying user-defined types.
template <typename T> inline void order(T &a, T &b, std::true_type) {
  const T left = a, right = b;
  const bool reverse = right < left;
  a = reverse ? right : left;
  b = reverse ? left : right;
}

template <typename T> inline void order(T &a, T &b, std::false_type) {
  if (b < a) {
    std::swap(a, b);
  }
}

// Each hexadecimal digit is an index. Braced initialization sequences the
// comparisons from left to right in C++11. Only short networks are expanded.
template <unsigned... Pairs> struct Network {
  template <typename T> static void run(T *a) {
    const char steps[] = {
        0, (order(a[Pairs >> 4], a[Pairs & 15], std::is_arithmetic<T>()),
            char(0))...};
    static_cast<void>(steps);
    static_cast<void>(a);
  }
};

constexpr std::size_t insertion_threshold = 20;

template <std::size_t N, bool Small = (N < insertion_threshold)> struct Fixed;
template <> struct Fixed<0> : Network<> {};
template <> struct Fixed<1> : Network<> {};
template <> struct Fixed<2> : Network<0x01> {};
template <> struct Fixed<3> : Network<0x01, 0x12, 0x01> {};
template <> struct Fixed<4> : Network<0x01, 0x23, 0x02, 0x13, 0x12> {};
template <>
struct Fixed<5>
    : Network<0x03, 0x14, 0x02, 0x13, 0x01, 0x24, 0x12, 0x34, 0x23> {};
template <>
struct Fixed<6> : Network<0x05, 0x13, 0x24, 0x12, 0x34, 0x03, 0x25, 0x01, 0x23,
                          0x45, 0x12, 0x34> {};
template <>
struct Fixed<7> : Network<0x02, 0x13, 0x46, 0x04, 0x15, 0x26, 0x01, 0x23, 0x45,
                          0x24, 0x35, 0x14, 0x36, 0x12, 0x34, 0x56> {};
template <>
struct Fixed<8>
    : Network<0x02, 0x13, 0x46, 0x57, 0x04, 0x15, 0x26, 0x37, 0x01, 0x23, 0x45,
              0x67, 0x24, 0x35, 0x14, 0x36, 0x12, 0x34, 0x56> {};

// [0, first) is sorted. Limit the number of insertions when probing a
// nearly sorted input. An interrupted probe always leaves a permutation.
template <typename T>
inline bool insertion(T *a, std::size_t first, std::size_t count,
                      std::size_t limit) {
  for (std::size_t i = first; i < count; ++i) {
    if (a[i] < a[i - 1]) {
      if (limit == 0) {
        return false;
      }
      --limit;
      T item = std::move(a[i]);
      a[i] = std::move(a[i - 1]);
      std::size_t gap = i - 1;
      for (; gap != 0 && item < a[gap - 1]; --gap) {
        a[gap] = std::move(a[gap - 1]);
      }
      a[gap] = std::move(item);
    }
  }
  return true;
}

// Sort an eight-element prefix without data-dependent branches for numbers.
template <typename T>
inline void short_sort(T *a, std::size_t n, std::true_type) {
  if (n >= 8) {
    Fixed<8>::run(a);
    insertion(a, 8, n, n);
  } else {
    insertion(a, 1, n, n);
  }
}

template <typename T>
inline void short_sort(T *a, std::size_t n, std::false_type) {
  insertion(a, 1, n, n);
}

template <typename T> inline bool finish_ordered(T *a, std::size_t count) {
  std::size_t i = 1;
  for (; i < count && !(a[i] < a[i - 1]); ++i) {
  }
  if (i == count) {
    return true;
  }
  if (i == 1) {
    std::size_t j = 2;
    for (; j < count && !(a[j - 1] < a[j]); ++j) {
    }
    if (j == count) {
      for (std::size_t k = 0; k < count / 2; ++k) {
        std::swap(a[k], a[count - 1 - k]);
      }
      return true;
    }
  }
  // The first and last inversions often identify a displaced pair.
  // Recheck the modified boundary before continuing insertion sort.
  std::size_t last = count - 1;
  for (; last > i && !(a[last] < a[last - 1]); --last) {
  }
  if (i < 8 && count - last < 8) {
    return false;
  }
  if (a[last] < a[i - 1]) {
    std::swap(a[last], a[i - 1]);
  }
  return insertion(a, i == 1 ? 1 : i - 1, count, 4);
}

template <typename T>
inline void sift_down(T *a, std::size_t root, std::size_t count) {
  T item = std::move(a[root]);
  // Check for a child before doubling the index, including on 16-bit targets.
  for (; root < count / 2;) {
    std::size_t child = 2 * root + 1;
    if (child + 1 < count && a[child] < a[child + 1]) {
      ++child;
    }
    if (!(item < a[child])) {
      break;
    }
    a[root] = std::move(a[child]);
    root = child;
  }
  a[root] = std::move(item);
}

template <typename T> inline void heap_sort(T *a, std::size_t count) {
  for (std::size_t i = count / 2; i != 0; --i) {
    sift_down(a, i - 1, count);
  }
  for (; count > 1; --count) {
    std::swap(a[0], a[count - 1]);
    sift_down(a, 0, count - 1);
  }
}

template <typename T> inline T &median(T &x, T &y, T &z) {
  if (x < y) {
    return y < z ? y : (x < z ? z : x);
  }
  return x < z ? x : (y < z ? z : y);
}

// Sample three points or the medians of three widely spaced triples.
template <typename T> inline T &choose_pivot(T *a, std::size_t count) {
  const std::size_t mid = count / 2, end = count - 1;
  if (count <= 128) {
    return median(a[mid / 2], a[mid], a[end - mid / 2]);
  }
  const std::size_t step = count / 8;
  return median(median(a[0], a[step], a[2 * step]),
                median(a[mid - step], a[mid], a[mid + step]),
                median(a[end - 2 * step], a[end - step], a[end]));
}

// The pivot stays at end (inclusive). For small scalars an unconditional
// exchange keeps unpredictable comparisons out of the control flow. The
// region [cut, i) contains only elements on the right side of the pivot.
template <bool EqualLeft, typename T>
inline std::size_t split(T *a, std::size_t end, std::true_type) {
  const T pivot = a[end];
  std::size_t cut = 0;
  for (std::size_t i = 0; i < end; ++i) {
    const T value = a[i];
    a[i] = a[cut];
    a[cut] = value;
    cut += EqualLeft ? !(pivot < value) : value < pivot;
  }
  std::swap(a[cut], a[end]);
  return cut;
}

template <bool EqualLeft, typename T>
inline std::size_t split(T *a, std::size_t end, std::false_type) {
  std::size_t cut = 0;
  for (std::size_t i = 0; i < end; ++i) {
    if (EqualLeft ? !(a[end] < a[i]) : a[i] < a[end]) {
      if (i != cut) {
        std::swap(a[i], a[cut]);
      }
      ++cut;
    }
  }
  if (cut != end) {
    std::swap(a[cut], a[end]);
  }
  return cut;
}

constexpr unsigned log2_floor(std::size_t n) {
  return n < 2 ? 0 : 1 + log2_floor(n / 2);
}

template <typename Index> struct Range {
  Index first;
  Index last;
  unsigned char depth;
};

// A pending range always belongs to a larger half. The active range at
// least halves on every push, so one slot per halving down to the insertion
// threshold suffices. All ranges are half-open.
template <typename Index, std::size_t Slots, typename T>
inline void introsort(T *a, std::size_t count, unsigned depth) {
  typedef Range<Index> Work;
  Work pending[Slots];
  pending[0] =
      Work{0, static_cast<Index>(count), static_cast<unsigned char>(depth)};
  for (std::size_t used = 1; used != 0;) {
    const Work next = pending[--used];
    std::size_t lo = next.first, hi = next.last;
    unsigned char remaining = next.depth;
    for (; hi - lo >= insertion_threshold && remaining != 0; --remaining) {
      T &pivot = choose_pivot(a + lo, hi - lo);
      if (std::addressof(pivot) != a + (hi - 1)) {
        std::swap(pivot, a[hi - 1]);
      }
      // A preceding pivot is a lower bound. If equal, the whole left
      // partition consists of equal keys and is finished in one pass.
      typedef std::is_arithmetic<T> Scalar;
      if (lo != 0 && !(a[lo - 1] < a[hi - 1])) {
        lo += 1 + split<true>(a + lo, hi - lo - 1, Scalar());
        continue;
      }
      const std::size_t cut = lo + split<false>(a + lo, hi - lo - 1, Scalar());
      const unsigned char budget = static_cast<unsigned char>(remaining - 1);
      if (cut - lo < hi - cut - 1) {
        pending[used++] =
            Work{static_cast<Index>(cut + 1), static_cast<Index>(hi), budget};
        hi = cut;
      } else {
        pending[used++] =
            Work{static_cast<Index>(lo), static_cast<Index>(cut), budget};
        lo = cut + 1;
      }
    }
    if (hi - lo >= insertion_threshold) {
      heap_sort(a + lo, hi - lo);
    } else {
      short_sort(a + lo, hi - lo, std::is_arithmetic<T>());
    }
  }
}

// Bound includes the one-past-the-end index. Both the index width and the
// maximum number of pending ranges are fixed at compile time.
template <std::size_t Bound, typename T>
inline void bounded_sort(T *a, std::size_t n, unsigned depth) {
  typedef typename std::conditional<
      (Bound <= UCHAR_MAX), unsigned char,
      typename std::conditional<(Bound <= USHRT_MAX), unsigned short,
                                std::size_t>::type>::type Index;
  constexpr std::size_t slots = 1 + log2_floor(Bound / insertion_threshold);
  introsort<Index, slots>(a, n, depth);
}

template <std::size_t N> struct Fixed<N, true> {
  template <typename T> static void run(T *a) {
    short_sort(a, N, std::is_arithmetic<T>());
  }
};

template <std::size_t N> struct Fixed<N, false> {
  template <typename T> static void run(T *a) {
    if (!finish_ordered(a, N)) {
      constexpr unsigned depth = 2 * log2_floor(N);
      bounded_sort<N>(a, N, depth);
    }
  }
};

template <typename T> inline void dynamic_length(T *a, std::size_t n) {
  if (n < insertion_threshold) {
    short_sort(a, n, std::is_arithmetic<T>());
  } else if (!finish_ordered(a, n)) {
    unsigned depth = 0;
    for (std::size_t len = n; len > 1; len /= 2) {
      depth += 2;
    }
    // Avoid reserving a size_t-wide work stack for typical vector sizes.
    if (n <= USHRT_MAX) {
      bounded_sort<USHRT_MAX>(a, n, depth);
    } else {
      bounded_sort<(std::numeric_limits<std::size_t>::max)()>(a, n, depth);
    }
  }
}

// std::vector<bool> uses proxy references and has no contiguous bool buffer.
inline void sort_bits(std::vector<bool> &bits, std::size_t first,
                      std::size_t last) {
  std::size_t zeros = first;
  for (std::size_t i = first; i < last; ++i) {
    zeros += !bits[i];
  }
  for (std::size_t i = first; i < last; ++i) {
    bits[i] = i >= zeros;
  }
}

template <std::size_t N, typename T>
inline void fixed_vector(std::vector<T> &v) {
  Fixed<N>::run(v.data());
}

template <std::size_t N> inline void fixed_vector(std::vector<bool> &v) {
  sort_bits(v, 0, N);
}

template <typename Container>
inline void sort_range(Container &input, std::size_t first, std::size_t last) {
  if (last - first > 1) {
    dynamic_length(input.data() + first, last - first);
  }
}

inline void sort_range(std::vector<bool> &input, std::size_t first,
                       std::size_t last) {
  sort_bits(input, first, last);
}

template <typename Container>
inline bool valid_range(const Container &input, int left, int right) {
  return left >= 0 && left <= right &&
         static_cast<unsigned int>(right) < input.size();
}

// Retain the public partition helper's rightmost pivot and inclusive bounds.
template <typename Container>
inline int partition(Container &input, int left, int right) {
  if (!valid_range(input, left, right)) {
    return -1;
  }
  typedef typename Container::value_type T;
  std::size_t cut = static_cast<std::size_t>(left);
  const std::size_t end = static_cast<std::size_t>(right);
  for (std::size_t i = cut; i <= end; ++i) {
    if (i == end || input[i] < input[end]) {
      if (cut != i) {
        T temp = std::move(input[cut]);
        input[cut] = std::move(input[i]);
        input[i] = std::move(temp);
      }
      if (i != end) {
        ++cut;
      }
    }
  }
  return static_cast<int>(cut);
}

} // namespace SortDetail
} // namespace Utility
} // namespace Base

#endif // BASE_UTILITY_SORT_HPP_
