#ifndef LOG_H
#define LOG_H

// The harness's own calls into the serial log, beside the library's
// Globals.logger.infoF() and the others: lines from a packed format
// (PackedText.h), a line at the level of an outcome, and the debug lines.
// What a line may cost is in docs/conventions.md, section 3.3. globals.h
// includes this, so that every file that has Globals has them; the logger
// they write to is Globals.logger. Defined in Log.cpp.

#include <ILogger.h>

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

// A line that is formatted already, as it is: where Globals.logger.infoF(
// F("%s"), text) would copy it into a second buffer of LOG_MESSAGE_SIZE bytes
// first (the ledger's lines, LedgerLog.h). The text is at most
// LOG_MESSAGE_SIZE - 1 characters, as that copy would cut it.
void logText(ILogger::Level level, const char* text);

template <typename... Args>
void logInfo(PackedText format, Args... args) {
  static_assert(NonePacked<Args...>::value, "a %S argument cannot be packed: F() it");
  logPacked(ILogger::LOGGER_LEVEL_INFO, format, args...);
}

template <typename... Args>
void logWarn(PackedText format, Args... args) {
  static_assert(NonePacked<Args...>::value, "a %S argument cannot be packed: F() it");
  logPacked(ILogger::LOGGER_LEVEL_WARN, format, args...);
}

template <typename... Args>
void logErr(PackedText format, Args... args) {
  static_assert(NonePacked<Args...>::value, "a %S argument cannot be packed: F() it");
  logPacked(ILogger::LOGGER_LEVEL_ERROR, format, args...);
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
  logPacked(levelOf(outcome), format, args...);
}

#endif  // LOG_H
