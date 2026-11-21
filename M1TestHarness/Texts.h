#ifndef TEXTS_H
#define TEXTS_H

// Texts that several screens show. Each is stored once, in flash, so that its
// wording cannot drift from screen to screen (docs/conventions.md, section 2).
//
// They are functions, defined in Texts.cpp, and not F() strings in this
// header: a flash string inside an inline function ends up once in every
// source file that calls it.

#include <Arduino.h>

class ContentScreen;

namespace Text {

// "TRS-80 Model I Test Harness"
const __FlashStringHelper* productName();

// Where the project lives, in the two parts a console prints on two lines:
// "github.com/RetroStack/" and "TRS-80-Model-I-Test-Harness".
const __FlashStringHelper* repositoryHost();
const __FlashStringHelper* repositoryName();

// "Press any button for the main menu."
const __FlashStringHelper* pressForMainMenu();

}  // namespace Text

// Footer hints: what a button does on this screen, as "<button>:<verb>".
namespace Hint {

// "M:Back" - MENU leaves the screen for the one above it.
const __FlashStringHelper* back();

}  // namespace Hint

// The footer of a menu: MENU leaves it, LEFT and RIGHT select the marked row.
// The library's own footer offers LEFT as a way out, which it is not.
// withBack: false for the main menu, which has nothing above it.
void setMenuFooter(ContentScreen& menu, bool withBack = true);

#endif  // TEXTS_H
