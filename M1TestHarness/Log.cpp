#include "./Log.h"

#include <stdarg.h>

#include "./globals.h"

namespace {

// Never constructed, and named only to reach the logger's protected members
// (ConsoleAccess.h): whether it takes a line of a level, and where a
// formatted line goes.
struct LoggerAccess : ILogger {
  static bool accepts(const ILogger& logger, ILogger::Level level) {
    return (logger.*&LoggerAccess::_accepts)(level);
  }
  static void logFormatted(ILogger& logger, ILogger::Level level, const char* line) {
    (logger.*&LoggerAccess::_logFormatted)(level, line);
  }
};

}  // namespace

// Into one line of the size the library formats into, as infoF() and the
// others do - with no copy of the format beside it (formatPacked()).
void logPacked(ILogger::Level level, PackedText format, ...) {
  ILogger& logger = Globals.logger;
  if (!LoggerAccess::accepts(logger, level)) {
    return;  // a line the logger drops is not formatted either
  }
  char line[ILogger::LOG_MESSAGE_SIZE];
  va_list args;
  va_start(args, format);
  VaArguments arguments = {&args};
  formatPacked(line, sizeof(line), format, arguments);
  va_end(args);
  LoggerAccess::logFormatted(logger, level, line);
}

// What infoF() and the others do with a line once it is formatted.
void logText(ILogger::Level level, const char* text) {
  ILogger& logger = Globals.logger;
  if (LoggerAccess::accepts(logger, level)) {
    LoggerAccess::logFormatted(logger, level, text);
  }
}
