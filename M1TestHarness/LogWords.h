#ifndef LOG_WORDS_H
#define LOG_WORDS_H

// Which lines of the serial log pass their arguments to logWords() (Log.h),
// and the word each argument is passed as there. No Arduino dependency:
// test/test_log_words holds them to what a variadic call passes.

#include <stdint.h>

// Whether every argument is of two bytes or fewer - an int, a char, a bool,
// an enum, on the AVR a pointer - which a variadic call passes as a word
// (`char` and `bool` promoted to int, whose bits are those of the word).
template <typename... Args>
struct AllWords {
  static const bool value = true;
};
template <typename First, typename... Rest>
struct AllWords<First, Rest...> {
  static const bool value = sizeof(First) <= 2 && AllWords<Rest...>::value;
};

// One to four of them: what most lines have, and what logWords() takes.
template <typename... Args>
struct WordArguments {
  static const bool value =
      sizeof...(Args) >= 1 && sizeof...(Args) <= 4 && AllWords<Args...>::value;
};

// The word an argument of two bytes or fewer is passed to logWords() as: on
// the AVR, whose int is a word, the bits a variadic call passes for it.
template <typename T>
inline uint16_t wordOf(T argument) {
  return (uint16_t)argument;
}

#endif  // LOG_WORDS_H
