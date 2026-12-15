#ifndef CONTROL_LINES_H
#define CONTROL_LINES_H

// The pins of the twelve control lines, by ControlLine (ControlLine.h, which
// has their order and their masks).
//
// SYS_RES* and INT_ACK* are inputs of the harness only: config() and write()
// leave them alone.

#include <Arduino.h>

#include "./ControlLine.h"

namespace ControlLines {

// The level on the line: HIGH or LOW.
uint8_t read(ControlLine line);

// The direction of the harness's pin: INPUT or OUTPUT.
void config(ControlLine line, uint8_t mode);

// The level the pin drives as an output. On an input: HIGH switches the
// pull-up on, LOW off.
void write(ControlLine line, uint8_t level);

// Lets go of a line: input, pull-up off. Direction first, so that a pin which
// was driving HIGH never drives LOW on the way.
void release(ControlLine line);

// Lets go of a line as release() does; then, when `on`, the pin's pull-up
// comes on. For INT* and WAIT*, where nothing else may pull them up.
void releaseWithPullUp(ControlLine line, bool on);

// An input with its pull-up on. Direction first: the pin never drives HIGH
// on the way.
void pullUp(ControlLine line);

// Drives a line. Level before direction: the pin never drives the level
// its latch held from before.
void drive(ControlLine line, uint8_t level);

// The data or the address bus floating: every pin an input, pull-ups off.
// Direction first, then the latch cleared.
void floatDataBus();
void floatAddressBus();

// Lets go of RAS to OUT, in that order.
void releaseBusControl();

// The line's name, for every text that names it - a menu row, a result, a
// log line: "RAS*", "MUX", "CAS*", "RD*", "WR*", "IN*", "OUT*", "SYS_RES*",
// "INT_ACK*", "INT*", "TEST*", "WAIT*", from LineList::controlLineNames().
// The asterisk marks a line whose active level is LOW; MUX is the one that
// is active HIGH.
const __FlashStringHelper* name(ControlLine line);

// The line in at most three characters, for a label with no room for its
// name: "RAS", "MUX", "CAS", "RD", "WR", "IN", "OUT", "RST" (SYS_RES*), "IAK"
// (INT_ACK*), "INT", "TST" (TEST*), "WAI" (WAIT*).
const __FlashStringHelper* shortName(ControlLine line);

}  // namespace ControlLines

#endif  // CONTROL_LINES_H
