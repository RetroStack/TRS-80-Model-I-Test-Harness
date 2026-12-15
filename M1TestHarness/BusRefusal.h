#ifndef BUS_REFUSAL_H
#define BUS_REFUSAL_H

// A refused bus as the operator sees it: what a screen shows, and the line
// in the log, when BusScope::acquire() (BusScope.h) did not take the bus.
// BusScope.h includes this, so that every caller of acquire() has it.
// Defined in BusRefusal.cpp, so that each flash string exists once.

#include <Arduino.h>

#include "./RefusedRow.h"
#include "./test_types.h"

class BusScope;
class ConsoleScreen;
class MenuScreen;

// What a screen shows instead of a result when acquire() was refused, by
// the cause: the target is an interface's outward connector, or TEST* -
// read LOW already, or not going LOW when driven. At most 19 characters: a
// notification fits a 240-pixel panel.
const __FlashStringHelper* busRefusedText();
// The same on a console, with a line on what to do about it.
void printBusRefused(ConsoleScreen& screen);
// The same as a menu row's value (RefusedRow.h): "No bus".
const __FlashStringHelper* busRefusedRowValue();
// A run that could not take the bus ends with this: the refusal on the
// screen, "<tag>: RESULT SKIPPED bus not available" in the log, the LED off
// and the prompt to go back. It clears no kept result: a run whose result
// is kept elsewhere - a RAM suite's, cleared at the start of a whole run -
// takes this form.
void showBusRefused(ConsoleScreen& screen, const __FlashStringHelper* tag);
// The same for a test whose last result is kept for its menu row
// (GlobalsClass::setLastOutcome()): a run without a verdict leaves none, so
// this clears the result of `area` too.
void showBusRefused(ConsoleScreen& screen, const __FlashStringHelper* tag, TestArea area);
// Its line in the log alone, for a run that says so on screen its own way.
void logBusSkipped(const __FlashStringHelper* tag);

// A menu row whose action takes the bus: acquire(`who`) on `bus`, which the
// caller keeps for as long as it uses the bus. Refused, the row reads "No
// bus" until the next press (refuseRow()), and the answer is false.
bool acquireForRow(BusScope& bus, const __FlashStringHelper* who, MenuScreen& menu,
                   RefusedRow& refused, uint8_t row);
// Row `row` refused: marked, drawn again, and the refusal in a notification
// on the panels that show one (notifyIfShown(), Texts.h).
void refuseRow(MenuScreen& menu, RefusedRow& refused, uint8_t row);
// At any press on the menu: a row that read "No bus" shows its value again.
void clearRefusedRow(MenuScreen& menu, RefusedRow& refused);

#endif  // BUS_REFUSAL_H
