#ifndef COUNT_OF_H
#define COUNT_OF_H

#include <stddef.h>
#include <stdint.h>

// The number of elements of an array, known at compile time. For the counts
// that go with a list of menu items or button labels: typed in by hand, a
// count has to be kept in step with its list, and nothing notices when it is
// not. Only accepts a real array; a pointer does not compile.
template <typename T, size_t N>
constexpr uint8_t countOf(T (&)[N]) {
  static_assert(N <= 255, "countOf() returns a uint8_t");
  return (uint8_t)N;
}

#endif  // COUNT_OF_H
