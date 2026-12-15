#include "./Log.h"

#include <stdarg.h>

#include "./globals.h"

namespace {

// Never constructed, and named only to reach the logger's protected members:
// whether it takes a line of a level, and where a formatted line goes.
struct LoggerAccess : ILogger {
  using ILogger::_accepts;
  using ILogger::_logFormatted;
};

}  // namespace

// Into one line of the size the library formats into, as infoF() and the
// others do - with no copy of the format beside it (formatPacked()).
void logPacked(ILogger::Level level, PackedText format, ...) {
  ILogger& logger = Globals.logger;
  if (!(logger.*&LoggerAccess::_accepts)(level)) {
    return;  // a line the logger drops is not formatted either
  }
  char line[ILogger::LOG_MESSAGE_SIZE];
  va_list args;
  va_start(args, format);
  VaArguments arguments = {&args};
  formatPacked(line, sizeof(line), format, arguments);
  va_end(args);
  (logger.*&LoggerAccess::_logFormatted)(level, line);
}

// What infoF() and the others do with a line once it is formatted.
void logText(ILogger::Level level, const char* text) {
  ILogger& logger = Globals.logger;
  if ((logger.*&LoggerAccess::_accepts)(level)) {
    (logger.*&LoggerAccess::_logFormatted)(level, text);
  }
}
