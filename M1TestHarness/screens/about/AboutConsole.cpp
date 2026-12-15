#include "./AboutConsole.h"

#include <Arduino.h>
#include <M1Shield.h>
#include <Model1.h>

#include "../../Buttons.h"
#include "../../ConsoleFit.h"
#include "../../ConsoleStyle.h"
#include "../../CountOf.h"
#include "../../FreeRam.h"
#include "../../QrPicture.h"
#include "../../ScreenFactory.h"
#include "../../SystemReport.h"
#include "../../Texts.h"
#include "../../globals.h"
#include "../MainMenu.h"
#include "../common/QrDraw.h"

namespace {

// The processor's SRAM, from its own header: 8192 bytes on the ATmega2560.
constexpr uint16_t ABOUT_SRAM_BYTES = RAMEND - RAMSTART + 1;

// The Help page's lines. The first character says the ink of the line's
// first word, up to and with its colon - the LED's colour, in that colour -
// and is not drawn: B blue, Y yellow, G green, R red, S a heading, P a
// prompt, T plain text. The short form fits 11 columns, beside the code on
// the narrow panels; yellow says "your turn, or INCONCLUSIVE" in it too.
const char ABOUT_HELP_S1[] PROGMEM = "SGuide:";
const char ABOUT_HELP_S2[] PROGMEM = "Tretrostack.";
const char ABOUT_HELP_S3[] PROGMEM = "Tgithub.io/h";
const char ABOUT_HELP_S4[] PROGMEM = "BBlu: busy";
const char ABOUT_HELP_S5[] PROGMEM = "YYel:you,INC";
const char ABOUT_HELP_S6[] PROGMEM = "GGrn: PASS";
const char ABOUT_HELP_S7[] PROGMEM = "RRed: FAIL";
const char* const ABOUT_HELP_SHORT[] PROGMEM = {ABOUT_HELP_S1, ABOUT_HELP_S2, ABOUT_HELP_S3,
                                                ABOUT_HELP_S4, ABOUT_HELP_S5, ABOUT_HELP_S6,
                                                ABOUT_HELP_S7};
const char ABOUT_HELP_L1[] PROGMEM = "SThe guide:";
const char ABOUT_HELP_L2[] PROGMEM = "Tretrostack.github.io/h";
const char ABOUT_HELP_L3[] PROGMEM = "T";
const char ABOUT_HELP_L4[] PROGMEM = "SThe LED:";
const char ABOUT_HELP_L5[] PROGMEM = "BBlue:   busy, bus held";
const char ABOUT_HELP_L6[] PROGMEM = "YYellow: your turn, or";
const char ABOUT_HELP_L7[] PROGMEM = "T        INCONCLUSIVE";
const char ABOUT_HELP_L8[] PROGMEM = "GGreen:  PASS";
const char ABOUT_HELP_L9[] PROGMEM = "RRed:    FAIL";
const char ABOUT_HELP_L10[] PROGMEM = "TOff:    nothing to report";
const char* const ABOUT_HELP_LONG[] PROGMEM = {
    ABOUT_HELP_L1, ABOUT_HELP_L2, ABOUT_HELP_L3, ABOUT_HELP_L4, ABOUT_HELP_L5,
    ABOUT_HELP_L6, ABOUT_HELP_L7, ABOUT_HELP_L8, ABOUT_HELP_L9, ABOUT_HELP_L10};
const char ABOUT_HELP_BACK[] PROGMEM = "PM: back";  // where no footer says it

// Every line of each form fits its columns, by its sizeof: the code and the
// closing nul are not drawn.
constexpr bool aboutFitsShort(size_t size) {
  return size <= QrPicture::SHORT_COLUMNS + 2u;
}
constexpr bool aboutFitsLong(size_t size) {
  return size <= QrPicture::LONG_COLUMNS + 2u;
}
static_assert(aboutFitsShort(sizeof(ABOUT_HELP_S1)) && aboutFitsShort(sizeof(ABOUT_HELP_S2)) &&
                  aboutFitsShort(sizeof(ABOUT_HELP_S3)) && aboutFitsShort(sizeof(ABOUT_HELP_S4)) &&
                  aboutFitsShort(sizeof(ABOUT_HELP_S5)) && aboutFitsShort(sizeof(ABOUT_HELP_S6)) &&
                  aboutFitsShort(sizeof(ABOUT_HELP_S7)) && aboutFitsShort(sizeof(ABOUT_HELP_BACK)),
              "short form too wide");
static_assert(aboutFitsLong(sizeof(ABOUT_HELP_L1)) && aboutFitsLong(sizeof(ABOUT_HELP_L2)) &&
                  aboutFitsLong(sizeof(ABOUT_HELP_L3)) && aboutFitsLong(sizeof(ABOUT_HELP_L4)) &&
                  aboutFitsLong(sizeof(ABOUT_HELP_L5)) && aboutFitsLong(sizeof(ABOUT_HELP_L6)) &&
                  aboutFitsLong(sizeof(ABOUT_HELP_L7)) && aboutFitsLong(sizeof(ABOUT_HELP_L8)) &&
                  aboutFitsLong(sizeof(ABOUT_HELP_L9)) && aboutFitsLong(sizeof(ABOUT_HELP_L10)),
              "long form too wide");
static_assert(sizeof(ABOUT_HELP_LONG) / sizeof(ABOUT_HELP_LONG[0]) <= QrPicture::LONG_LINES,
              "long form too high");

// The LED's blue, light enough to read on black.
constexpr uint16_t ABOUT_HELP_BLUE = 0x051F;

uint16_t aboutHelpInk(char code) {
  if (code == 'B') {
    return ABOUT_HELP_BLUE;
  }
  if (code == 'Y') {
    return Ink::YELLOW;
  }
  if (code == 'G') {
    return Ink::GREEN;
  }
  if (code == 'R') {
    return Ink::RED;
  }
  if (code == 'S') {
    return Ink::STEP;
  }
  if (code == 'P') {
    return Ink::PROMPT;
  }
  return Ink::TEXT;
}

// One line at x, y: its first word in the ink its code says, the rest as text.
void aboutHelpLine(Adafruit_GFX& gfx, const char* line, int16_t x, int16_t y) {
  const char code = (char)pgm_read_byte(line);
  uint16_t ink = Ink::device(aboutHelpInk(code));
  gfx.setCursor(x, y);
  for (const char* c = line + 1;; c++) {
    const char ch = (char)pgm_read_byte(c);
    if (ch == '\0') {
      break;
    }
    gfx.setTextColor(ink);
    gfx.print(ch);
    if (ch == ':') {
      ink = Ink::device(Ink::TEXT);
    }
  }
}

}  // namespace

AboutConsole::AboutConsole(Mode mode) : ConsoleScreen(), _mode(mode) {
  if (mode == Mode::HELP) {
    setTitleF(ScreenName::help());
    const __FlashStringHelper* buttons[] = {Hint::back()};
    setButtonItemsF(buttons, countOf(buttons));
    return;
  }
  setTitleF(ScreenName::about());

  // RIGHT sends the report; every other button leaves this screen, not only
  // MENU.
  const __FlashStringHelper* buttons[] = {Hint::back(), F("RT:Report")};
  setButtonItemsF(buttons, countOf(buttons));
}

// The Help page: the code at the left, the text beside it. A content area
// too low for the code at two pixels a module - the 128x64 panels' - gives
// way to the whole panel, the title band with it.
void AboutConsole::_showHelp() {
  int16_t left = (int16_t)_getContentLeft();
  int16_t top = (int16_t)_getContentTop();
  uint16_t width = _getContentWidth();
  uint16_t height = _getContentHeight();
  Adafruit_GFX& gfx = M1Shield.getGFX();
  const uint8_t side = QrPicture::HELP_MODULES + 2 * QrPicture::QUIET;
  if (height < (uint16_t)side * 2) {
    left = 0;
    top = 0;
    width = M1Shield.getScreenWidth();
    height = M1Shield.getScreenHeight();
    gfx.fillRect(0, 0, (int16_t)width, (int16_t)height, M1Shield.convertColor(Ink::BACKGROUND));
  }
  const QrPicture::HelpLayout layout =
      QrPicture::helpLayout(left, top, width, height, QrPicture::HELP_MODULES);
  if (layout.module > 0) {
    QrDraw::code(QrPicture::HELP_BITS, true, QrPicture::HELP_MODULES, layout.codeX, layout.codeY,
                 layout.module);
  }
  const char* const* lines = layout.longText ? ABOUT_HELP_LONG : ABOUT_HELP_SHORT;
  const uint8_t count =
      layout.longText ? (uint8_t)countOf(ABOUT_HELP_LONG) : (uint8_t)countOf(ABOUT_HELP_SHORT);
  const bool back = isSmallDisplay();
  const uint8_t shown = (uint8_t)(count + (back ? 1 : 0));
  const uint16_t block = (uint16_t)shown * QrPicture::GLYPH_HEIGHT;
  int16_t y = (int16_t)(top + (height > block ? (height - block) / 2 : 0));
  gfx.setTextSize(1);
  gfx.setTextWrap(false);
  for (uint8_t i = 0; i < count; i++) {
    aboutHelpLine(gfx, (const char*)pgm_read_ptr(&lines[i]), layout.textX, y);
    y = (int16_t)(y + QrPicture::GLYPH_HEIGHT);
  }
  if (back) {
    aboutHelpLine(gfx, ABOUT_HELP_BACK, layout.textX, y);
  }
  M1Shield.display();
}

void AboutConsole::_executeOnce() {
  if (_mode == Mode::HELP) {
    _showHelp();
    return;
  }
  // Read, not watched: a full page waits for a button.
  setPagingMode(PAGING_WAIT_BUTTON);
  // Display information about the test harness
  printWrapped(*this, Text::productName());
  printText(*this, TX("Version: "));
  // VERSION lives in PROGMEM. Passing it to Print::println(const char*)
  // dereferences the flash offset as a RAM address and prints garbage.
  print(reinterpret_cast<const __FlashStringHelper*>(GlobalsClass::VERSION));
  printText(*this, TX(" (build "));
  print(reinterpret_cast<const __FlashStringHelper*>(GlobalsClass::BUILD_ID));
  println(')');
  printText(*this, TX("Library: "));
  print(Model1.getVersionMajor());
  print('.');
  print(Model1.getVersionMinor());
  print('.');
  println(Model1.getVersionRevision());
  println();
  printLine(*this, TX("Developed by:"));
  printLine(*this, TX(" Ven Reddy, Marcel Erz (RetroStack)"));
  println();
  printLine(*this, TX("Repository:"));
  print(' ');
  printLine(*this, Text::repositoryHost());
  print(' ');
  printLine(*this, Text::repositoryName());
  println();

  // What a support request needs to say about this unit. The display's
  // driver tells the images apart; its size joins it where there is room.
  const char* displayName = M1Shield.getDisplayProvider().getName();
  char size[12];
  snprintf_P(size, sizeof(size), PSTR("%ux%u"), M1Shield.getScreenWidth(),
             M1Shield.getScreenHeight());
  printText(*this, TX("Display: "));
  print(displayName);
  if (ConsoleFit::displaySizeFits(consoleColumns(), (uint8_t)strlen(displayName),
                                  (uint8_t)strlen(size))) {
    print(F(" ("));
    print(size);
    print(')');
  }
  println();
  printText(*this, TX("Board: "));
  print(Globals.getBoardRevisionString());
  printText(*this, TX("   DRAM: "));
  if (Globals.getDRAMSizeKB() == 0) {
    printLine(*this, TX("not set"));
  } else {
    print(Globals.getDRAMSizeKB());
    println(F("KB"));
  }
  println();

  // The gap between the top of the heap and the stack, now. Blocks that were
  // freed below the top of the heap count as used, so "used" is an upper
  // bound.
  printLine(*this, TX("Memory:"));
  const uint16_t freeMem = freeRamBytes();
  printText(*this, TX(" Free, heap to stack: "));
  print(freeMem);
  printLine(*this, TX(" bytes"));

  const uint16_t usedMem = ABOUT_SRAM_BYTES - freeMem;
  printText(*this, TX(" Used, at most: "));
  print(usedMem);
  printLine(*this, TX(" bytes"));

  // In tenths of a percent, rounded, in whole numbers: the firmware has no
  // floating point.
  const uint16_t tenths =
      (uint16_t)(((uint32_t)usedMem * 1000 + ABOUT_SRAM_BYTES / 2) / ABOUT_SRAM_BYTES);
  printText(*this, TX(" Usage, at most: "));
  print(tenths / 10);
  print('.');
  print(tenths % 10);
  println(F("%"));

  // In place of an empty line and the one-line prompt: the page is as long
  // as it was.
  printWrapped(*this, TX("RIGHT: report to the serial port. Any other button: main menu."));
}

Screen* AboutConsole::actionTaken(ActionTaken action, int8_t offsetX, int8_t offsetY) {
  if (_mode == Mode::HELP) {
    return (action & BUTTON_MENU) ? makeScreen<MainMenu>() : nullptr;
  }
  if (isJoystickRepeat(action, _joystickRepeat)) {
    return nullptr;  // a joystick held to one side sends the report once per interval
  }
  if (action & RIGHT_ANY) {
    // Everything on this page and what the tests said, as text that can be
    // pasted into a support request. Once a press.
    logSystemReport();
    oneActionPerPress();
    if (isSmallDisplay()) {
      printLine(*this, TX("Report sent."));  // a line, as notifyIfShown() would send none
    } else {
      notifyF(F("Report sent"));
    }
    return nullptr;
  }
  if (action & BUTTON_ANY) {
    return makeScreen<MainMenu>();
  }

  return nullptr;
}
