#ifndef SERIAL_COMMANDS_H
#define SERIAL_COMMANDS_H

// What a character typed on the serial port does (1.8.0): the sketch's
// loop() reads one at a time, between two runs of the screen's own work, and
// answers it here. Two commands, both only writing to the log: 'r' the
// system report, as About's RIGHT sends it, and '?' a line that lists them.
// No command may take the bus, drive a pin or change a setting
// (docs/constraints.md, section 6).
//
// The report is the deepest the stack goes, and it is asked for from the
// other end of a cable, by someone who need not see the panel: 'r' is
// answered only while a menu is shown - not a test, a viewer or the keyboard
// tester at their work - and the harness holds no bus, through a BusScope
// or raw (Signal Gen leaves TEST* LOW in its menus). Otherwise one line says
// so. Every other byte - a line's end, what a terminal sends as it opens, a
// letter that is no command - is passed over without a word.
//
// No Arduino dependency: test/test_serial_commands runs it.

#include <stdint.h>

namespace SerialCommands {

enum class Answer : uint8_t {
  NOTHING,  // not a command: passed over
  REPORT,   // 'r': the system report
  BUSY,     // 'r' while the bus is held or no menu is shown: one line why not
  HELP,     // '?': the commands
};

const uint8_t REPORT_KEY = 'r';
const uint8_t HELP_KEY = '?';

// The answer to one byte, with the harness as it is when it is read.
inline Answer answerTo(uint8_t byte, bool busHeld, bool menuShown) {
  if (byte == HELP_KEY) {
    return Answer::HELP;
  }
  if (byte != REPORT_KEY) {
    return Answer::NOTHING;
  }
  return busHeld || !menuShown ? Answer::BUSY : Answer::REPORT;
}

}  // namespace SerialCommands

#endif  // SERIAL_COMMANDS_H
