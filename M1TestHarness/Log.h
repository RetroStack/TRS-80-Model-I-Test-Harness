#ifndef LOG_H
#define LOG_H

// The harness's own calls into the serial log, beside the library's
// Globals.logger.infoF() and the others: lines from a packed format
// (PackedText.h), a line at the level of an outcome, and the debug lines.
// What a line may cost is in docs/conventions.md, section 3.3. globals.h
// includes this, so that every file that has Globals has them; the logger
// they write to is Globals.logger. Defined in Log.cpp.

#include <ILogger.h>

#include "./LogWords.h"
#include "./PackedText.h"
#include "./test_types.h"

// A debug-level line in the serial log, for detail that is only wanted when
// something is being investigated:
//
//   LOG_DEBUG(F("Detect: probing %04X"), address);
//
// Every build writes them, beside the library's own [DBUG] lines.
#define LOG_DEBUG(...) Globals.logger.debugF(__VA_ARGS__)

// Whether none of a log call's arguments is a packed text: printf would
// print a packed %S argument's packed bytes (PackedText.h).
template <typename T>
struct IsPackedText {
  static const bool value = false;
};
template <>
struct IsPackedText<PackedText> {
  static const bool value = true;
};
template <typename... Args>
struct NonePacked {
  static const bool value = true;
};
template <typename First, typename... Rest>
struct NonePacked<First, Rest...> {
  static const bool value = !IsPackedText<First>::value && NonePacked<Rest...>::value;
};

// A line in the serial log from a packed format (PackedText.h), as
// Globals.logger.infoF() writes one from a format in flash:
//
//   logInfo(TX("Bus: ROM canary cannot judge (%S), no ROM answers"), who);
//
// The line is formatted as the library formats one, into a buffer of the
// same size, a conversion at a time (formatPacked()): about 40 bytes of
// stack more than an F() format (conventions 3.3). An argument cannot be a
// packed text: %S reads its text from flash as it is, so it stays F().
void logPacked(ILogger::Level level, PackedText format, ...);

#ifdef __AVR__
// The same with one to four arguments of a word or less each - what most
// lines have - passed in registers, and pushed for logPacked() in one place:
// a variadic call pushes each argument, the level and the format, and takes
// them off the stack again, at every call. Each argument is the word a
// variadic call would have passed (wordOf(), LogWords.h). Three bytes of
// stack more than logPacked() at the line, five with three arguments.
void logWords(ILogger::Level level, PackedText format, uint16_t a);
void logWords(ILogger::Level level, PackedText format, uint16_t a, uint16_t b);
void logWords(ILogger::Level level, PackedText format, uint16_t a, uint16_t b, uint16_t c);
void logWords(ILogger::Level level, PackedText format, uint16_t a, uint16_t b, uint16_t c,
              uint16_t d);
#endif

// Whether a line's arguments go to logWords(): on the AVR, when they are
// one to four words (WordArguments, LogWords.h). Otherwise, and on the host,
// whose int is not a word, logPacked().
template <typename... Args>
struct LogWords {
#ifdef __AVR__
  static const bool value = WordArguments<Args...>::value;
#else
  static const bool value = false;
#endif
};

// Where logInfo() and the others send a line: to logPacked(), or, when its
// arguments are words (LogWords), to logWords().
template <bool WORDS>
struct LogSend {
  template <typename... Args>
  static void send(ILogger::Level level, PackedText format, Args... args) {
    logPacked(level, format, args...);
  }
};
#ifdef __AVR__
template <>
struct LogSend<true> {
  template <typename... Args>
  static void send(ILogger::Level level, PackedText format, Args... args) {
    logWords(level, format, wordOf(args)...);
  }
};
#endif

// A line that is formatted already, as it is: where Globals.logger.infoF(
// F("%s"), text) would copy it into a second buffer of LOG_MESSAGE_SIZE bytes
// first (the ledger's lines, LedgerLog.h). The text is at most
// LOG_MESSAGE_SIZE - 1 characters, as that copy would cut it.
void logText(ILogger::Level level, const char* text);

// A line with no argument: the format alone, passed in registers to one
// function per level that pushes it for logPacked() - a variadic call would
// push the level and the format, and take them off again, at every call.
// Chosen over the templates below for a call with the format alone.
void logInfo(PackedText format);
void logWarn(PackedText format);
void logErr(PackedText format);

template <typename... Args>
void logInfo(PackedText format, Args... args) {
  static_assert(NonePacked<Args...>::value, "a %S argument cannot be packed: F() it");
  LogSend<LogWords<Args...>::value>::send(ILogger::LOGGER_LEVEL_INFO, format, args...);
}

template <typename... Args>
void logWarn(PackedText format, Args... args) {
  static_assert(NonePacked<Args...>::value, "a %S argument cannot be packed: F() it");
  LogSend<LogWords<Args...>::value>::send(ILogger::LOGGER_LEVEL_WARN, format, args...);
}

template <typename... Args>
void logErr(PackedText format, Args... args) {
  static_assert(NonePacked<Args...>::value, "a %S argument cannot be packed: F() it");
  LogSend<LogWords<Args...>::value>::send(ILogger::LOGGER_LEVEL_ERROR, format, args...);
}

// The level of an outcome's line: PASS info, INCONCLUSIVE a warning, FAIL
// an error (docs/conventions.md, 3.2). Comparisons, not a switch: a switch
// that only maps values can become a table in RAM.
inline ILogger::Level levelOf(TestOutcome outcome) {
  return outcome == TestOutcome::PASS           ? ILogger::LOGGER_LEVEL_INFO
         : outcome == TestOutcome::INCONCLUSIVE ? ILogger::LOGGER_LEVEL_WARN
                                                : ILogger::LOGGER_LEVEL_ERROR;
}

// One line at the level of an outcome (levelOf()), where only the level is
// chosen at run time: the arguments are passed once, not once for each
// level.
template <typename... Args>
void logByOutcome(TestOutcome outcome, PackedText format, Args... args) {
  static_assert(NonePacked<Args...>::value, "a %S argument cannot be packed: F() it");
  LogSend<LogWords<Args...>::value>::send(levelOf(outcome), format, args...);
}

#endif  // LOG_H
