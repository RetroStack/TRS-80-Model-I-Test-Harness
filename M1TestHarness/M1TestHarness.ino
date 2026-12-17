#include <Arduino.h>
#include <ContentScreen.h>
#include <M1Shield.h>
#include <Model1.h>

// Define compilation environment for Arduino IDE
#ifndef PLATFORMIO_COMPILATION
#define ARDUINO_IDE_COMPILATION
#endif

#include "./BusScope.h"
#include "./Buttons.h"
#include "./FreeRam.h"
#include "./Logo.h"  // the boot logo; its data and drawing in Logo.cpp
#include "./ScreenFactory.h"
#include "./SerialCommands.h"
#include "./StatusLed.h"
#include "./SystemReport.h"
#include "./Texts.h"
#include "./config.h"
#include "./globals.h"
#include "./screens/WelcomeConsole.h"
#include "./screens/diagnosis/DiagnosisConsole.h"

// Arduino IDE helper - include all source files
#include "./arduino_ide_includes.h"

// The display, chosen with HARNESS_DISPLAY in config.h.
#if HARNESS_DISPLAY == HARNESS_DISPLAY_ST7789_320x240
#include <Display_ST7789_320x240.h>
Display_ST7789_320x240 displayProvider;
#elif HARNESS_DISPLAY == HARNESS_DISPLAY_ST7789_240x240
#include <Display_ST7789_240x240.h>
Display_ST7789_240x240 displayProvider;
#elif HARNESS_DISPLAY == HARNESS_DISPLAY_ST7789_320x170
#include <Display_ST7789_320x170.h>
Display_ST7789_320x170 displayProvider;
#elif HARNESS_DISPLAY == HARNESS_DISPLAY_ST7735
#include <Display_ST7735.h>
// Turned to landscape and reported as 160 x 128: a small display - no footer,
// and a notification in a band over the content's last line (Notices.h).
Display_ST7735 displayProvider;
#elif HARNESS_DISPLAY == HARNESS_DISPLAY_ST7796
#include <Display_ST7796.h>
Display_ST7796 displayProvider;
#elif HARNESS_DISPLAY == HARNESS_DISPLAY_ILI9341
#include <Display_ILI9341.h>
Display_ILI9341 displayProvider;
#elif HARNESS_DISPLAY == HARNESS_DISPLAY_HX8357
#include <Display_HX8357.h>
Display_HX8357 displayProvider;
#elif HARNESS_DISPLAY == HARNESS_DISPLAY_SSD1306
#include <Display_SSD1306.h>
Display_SSD1306 displayProvider;
#elif HARNESS_DISPLAY == HARNESS_DISPLAY_SH1106
#include <Display_SH1106.h>
Display_SH1106 displayProvider;
#elif HARNESS_DISPLAY == HARNESS_DISPLAY_ILI9325
// The library's Display_ILI9325.h needs <Adafruit_ILI9325.h>, which no library
// provides. The ILI9325 drivers that do exist use an 8-bit parallel interface
// on the port pins that carry the Model I's bus, so they cannot be used here.
#error "HARNESS_DISPLAY_ILI9325 cannot be built: no usable driver. See the comment above."
#else
#error "HARNESS_DISPLAY has no known value. See the list in config.h."
#endif

// Every pin of the bus where a reset puts it - an input without its
// pull-up - and the refresh interrupt off: the data and address buses first,
// then the strobes, and the shared lines with TEST* last, so that the Z80
// gets its bus back from pins that no longer drive it. The masks are the
// library's own, which ControlLines.cpp asserts. Inlined into the two naked
// functions below, which have no frame to call it from.
static inline void releaseBusPins() __attribute__((always_inline));
static inline void releaseBusPins() {
  TIMSK2 &= (uint8_t)~(1 << OCIE2A);
  const uint8_t strobesD = PIN_RD_ON | PIN_IN_ON;
  const uint8_t strobesE = PIN_RAS_ON | PIN_CAS_ON;
  const uint8_t strobesJ = PIN_WR_ON | PIN_OUT_ON;
  const uint8_t shared = PIN_INT_ON | PIN_TEST_ON | PIN_WAIT_ON | PIN_SYS_RES_ON | PIN_INT_ACK_ON;
  DDRA = 0;
  PORTA = 0;
  DDRC = 0;
  PORTC = 0;
  DDRF = 0;
  PORTF = 0;
  DDRD &= (uint8_t)~strobesD;
  PORTD &= (uint8_t)~strobesD;
  DDRE &= (uint8_t)~strobesE;
  PORTE &= (uint8_t)~strobesE;
  DDRH &= (uint8_t)~PIN_MUX_ON;
  PORTH &= (uint8_t)~PIN_MUX_ON;
  DDRJ &= (uint8_t)~strobesJ;
  PORTJ &= (uint8_t)~strobesJ;
  DDRL &= (uint8_t)~shared;
  PORTL &= (uint8_t)~shared;
}

// A start that is not a reset - a call through a null pointer, or a stack
// that ran into the heap, ends at address 0 - leaves every register as it
// was. The bus pins can then still be outputs while TEST* is let go, driving
// the Model I's bus against its own drivers, and Timer 2 can still have the
// refresh interrupt on, which init() lets run before setup(). begin(2) does
// not undo either: the library's buses believe they are inputs already. This
// runs before the constructors and init(), the first moment there is, and
// releases the bus; after a real reset it changes nothing.
// The serial port and the I2C port are switched off here too, as a reset
// does. A jump while a log line is being sent leaves the transmit interrupt
// on; Serial's constructor sets both ends of its buffer to 0, and init()
// lets interrupts in before it switches the port off: one interrupt then
// sends a byte and moves the buffer's tail, and the first write waits for
// room that never comes - the firmware was not heard again
// (sim/scenarios/short/restart-while-sending.scn). The I2C display's TWI
// interrupt would survive a jump the same way.
// First of all it notes whether this is such a start, for the log and the
// report (startedWithoutReset(), SystemReport.h): init() starts Timer 0, a
// reset stops it and the bootloader does not start it (stk500v2, 1.8.8's
// image: no write to TCCR0A/B, TIMSK0 or GPIOR0), so TCCR0B is not 0 only
// where the firmware ran before - and the refresh interrupt on is the bus
// held through the library. Registers only: there is no frame here.
// (avr-libc runs .init3 after the stack and the zero register are set up; a
// function there is naked and must not return.)
void releaseBusAtStart() __attribute__((naked, used, section(".init3")));
void releaseBusAtStart() {
  GPIOR0 = (uint8_t)((TCCR0B != 0 ? STARTED_WITHOUT_RESET : 0) |
                     ((TIMSK2 & (1 << OCIE2A)) != 0 ? BUS_HELD_AT_START : 0));
  UCSR0B = 0;
  TWCR = 0;
  releaseBusPins();
}

// What abort() and exit() run. Both jump to _exit, which falls through the
// sections .fini8 to .fini0 into a halt loop - and FAR_FLASH puts the fault
// tables in .fini7 (FlashData.h): without this, an abort() - a pure virtual
// call makes one - would run table bytes as instructions, which can write
// any port while TEST* is held. This is the first code after _exit:
// interrupts off, the zero register cleared (abort() comes from C, where it
// is zero; a jump from anywhere else may not), the bus released as at a
// reset, and a loop that never ends. The Model I runs on with its bus back.
// .fini8 must stay non-empty, and this the code in it: scripts/size_check.sh
// fails an image whose _exit is not this halt.
void haltAtExit() __attribute__((naked, used, section(".fini8")));
void haltAtExit() {
  cli();
  __asm__ __volatile__("clr __zero_reg__");
  releaseBusPins();
  for (;;) {}
}

// The DRAM refresh period: Timer 2 counts this many cycles plus one between
// two refresh interrupts.
//
// Slower than the library's. Its default (CTC_TRIGGER = 89, prescaler 1)
// gives a 90-cycle period against a ~71-cycle ISR - 79% of the CPU, so
// everything interruptible runs 4.7x slower whenever TEST* is asserted.
//
// DRAM needs 128 rows refreshed every 2ms. At OCR2A = 200 a full sweep
// takes 128 * 201 * 62.5ns = 1.61ms, still inside spec, for 35% CPU.
//
// This is deliberately slower than the library's own target: its sizing
// comment calls OCR2A = 124 (a 1.0ms sweep) the minimum needed. The margin
// here is about 0.39ms (20%) against the 2ms DRAM figure, calculated, not
// measured. Do not raise the value: about 249 is the 2.0ms limit.
static const uint8_t REFRESH_PERIOD = 200;

// Timer 2 as the refresh runs on it: CTC mode, no prescaler, the period
// above. The library sets the timer up with its own period in begin(2) and
// again at every activateTestSignal(), and gives it back to the Arduino
// core's PWM in end(): this follows each of them (BusScope.h). The interrupt
// is left as it is - on while the bus is held, off otherwise. The period
// first: once the refresh runs, its next interrupt is then the slower one.
void refreshTimerAsSet() {
  OCR2A = REFRESH_PERIOD;
  TCCR2A = (uint8_t)(1 << WGM21);
  TCCR2B = (uint8_t)(1 << CS20);
}

// The library started with Timer 2 for the refresh, as the harness keeps it
// between two holds of the bus: INT* and WAIT* inputs, the period above. The
// refresh interrupt is ISR(TIMER2_COMPA_vect) below; without begin(2) it never
// runs, and every operation under TEST* is on DRAM that is not refreshed.
// begin() first lets go of everything, as end() does.
void startLibrary() {
  Model1.begin(2);
  releaseSharedLines();  // INT* and WAIT* idle as inputs, see BusScope.h
  refreshTimerAsSet();
}

void setup() {
  paintFreeRam();  // first: the report's low-water mark counts from here
  Serial.begin(115200);
  Globals.begin();  // loggers first, so that everything below can report

  // Who is speaking, before anything else writes to the log: a captured log
  // starts with what a support request has to say about the firmware.
  logInfo(TX("Boot: %S %S"), Text::productName(), GlobalsClass::VERSION);
  // The library's commit too: a log of a harness that never reaches About
  // has no report to name it.
  logInfo(TX("Boot: build %S (%S), library %u.%u.%u %S"), GlobalsClass::BUILD_ID,
          GlobalsClass::buildPath(), Model1.getVersionMajor(), Model1.getVersionMinor(),
          Model1.getVersionRevision(), (const __FlashStringHelper*)GlobalsClass::LIBRARY_ID);
  // A start that was not a reset is a fault of the firmware - it ran away
  // to address 0 - and the lines before it in a captured log are its cause.
  if (startedWithoutReset()) {
    logWarn(TX("Boot: started without a reset%S - a firmware fault, report it with the log above"),
            busHeldAtStart() ? F(", the bus was held") : F(""));
  }

  startLibrary();
  // F(), not TX(): the generated PackedTexts.h quotes every packed text, and
  // "OCR2A=" there would read as a write to Timer 2 (check.sh, rule 14).
  Globals.logger.infoF(F("Boot: DRAM refresh OCR2A=%u"), (unsigned int)OCR2A);

  if (!M1Shield.begin(displayProvider)) {
    // The display could not be started: its driver found no room for its
    // buffer, or it is not the display this firmware was built for. Nothing
    // can be drawn - drawing would go through a display that does not exist.
    // The log says so, the LED shows it, and no screen is opened; loop() runs
    // without one.
    logErr(TX("Boot: display %s did not start. Check HARNESS_DISPLAY in config.h"),
           displayProvider.getName());
    StatusLed::show(TestOutcome::FAIL);
    return;
  }
  logInfo(TX("Boot: display %s, %ux%u"), displayProvider.getName(), M1Shield.getScreenWidth(),
          M1Shield.getScreenHeight());

  // The joystick is an optional module: switched on only where one is
  // found (JoystickPresence.h). Without one its inputs float.
  uint8_t joystickX;
  uint8_t joystickY;
  const bool joystickFound = findJoystick(joystickX, joystickY);
  if (joystickFound) {
    M1Shield.activateJoystick();
  }
  logInfo(TX("Boot: joystick %S x=%u y=%u"), joystickFound ? F("found") : F("none"), joystickX,
          joystickY);

  // The settings kept from before (SettingsStore.h), before the first screen
  // and so before anything takes the bus. Only read here: setup() writes
  // nothing to the EEPROM.
  const SettingsStore::Status stored = loadStoredSettings();

  // The logo, for HARNESS_BOOT_LOGO_MS or until a button is pressed.
  drawLogo(displayProvider.getGFX(), displayProvider.getScreenWidth(),
           displayProvider.getScreenHeight());
  for (const unsigned long shownAt = millis(); millis() - shownAt < HARNESS_BOOT_LOGO_MS;) {
    if (anyButtonWasPressed()) {
      break;
    }
    delay(10);
  }

  logInfo(TX("Boot: free RAM %u bytes"), freeRamBytes());

  // Start with the welcome console
  Screen* first = makeScreen<WelcomeConsole>(stored);
  if (first == nullptr) {
    // Nothing can be shown. The failure is already on the serial port;
    // the LED is the only other way to say so.
    StatusLed::show(TestOutcome::FAIL);
    return;
  }
  M1Shield.setScreen(first);
}

// DRAM refresh. Armed and disarmed by Model1.activateTestSignal() /
// deactivateTestSignal(), so it runs only while the bus is held through
// those calls. Code that asserts TEST* with the raw Model1LowLevel call gets
// no refresh at all: the bus check and the signal generator. The song player
// takes the bus through the library and switches the refresh off itself, on
// purpose. See docs/constraints.md, section 5.
//
// WARNING: Timer 2 output-compare A is also Mega pin 10, the blue channel of
// the shield's RGB LED. While begin(2) holds, M1Shield::setLEDColor(r, g, b)
// only switches that pin on and off. Between Model1.end() and the next
// begin(2) - the bus check and the signal generator - it calls analogWrite()
// on it, and any value other than 0 or 255 writes OCR2A and the timer's mode.
// Every call site uses the LEDColor enum overload, whose cases only ever pass
// 0 or 255, and analogWrite short-circuits those to digitalWrite without
// touching the timer. Do not introduce an intermediate-value call.
//
// The period is written first, at every interrupt (3 cycles): the library
// arms the refresh with its own period at the end of activateTestSignal(),
// and when another interrupt delays BusScope's refreshTimerAsSet() past the
// first compare match, this is the first code that runs at that period. No
// bus pin moves before it is 200 again.
ISR(TIMER2_COMPA_vect) {
  OCR2A = REFRESH_PERIOD;
  Model1.nextUpdate();
}

// Whether the screen shown is a menu. The AVR build has no type information,
// so by what only a MenuScreen answers: an item past any list it can hold is
// not enabled there, while every other screen of the harness - each a
// ContentScreen without items - calls any item enabled. The library keeps
// the question protected; this lends it, as MenuAccess (Texts.cpp) lends its
// own, and is never made.
struct ScreenKind : ContentScreen {
  static bool isMenu(Screen* screen) {
    return screen != nullptr &&
           !(static_cast<ContentScreen*>(screen)->*&ScreenKind::_isItemEnabled)(UINT8_MAX);
  }
};

// The serial port's commands (SerialCommands.h): a byte at a time, read
// between two runs of M1Shield.loop(), so never inside a screen's work.
// READ-ONLY: no command may take the bus, drive a pin or change a setting
// (docs/constraints.md, section 6). The most one does is the report, which
// reads nothing from the Model I, and only from a menu with the bus let go.
void answerSerial() {
  const int received = Serial.read();
  if (received < 0) {
    return;
  }
  switch (SerialCommands::answerTo((uint8_t)received, harnessHoldsBus(),
                                   ScreenKind::isMenu(M1Shield.getScreen()))) {
    case SerialCommands::Answer::REPORT:
      logSystemReport();
      break;
    case SerialCommands::Answer::BUSY:
      logInfo(TX("Serial: busy, r answers in a menu with the bus released"));
      break;
    case SerialCommands::Answer::HELP:
      logInfo(TX("Serial: r writes the report (in a menu, bus released), ? lists the commands"));
      break;
    case SerialCommands::Answer::NOTHING:
      return;
  }
  // What came in while it was answered - a key held down, a text pasted -
  // is passed over: one answer a burst.
  while (Serial.read() >= 0) {}
}

void loop() {
  M1Shield.loop();
  answerSerial();
  // In a run of all tests, a verdict: the test counts down to Diagnosis.
  runAllForward();
  // A setting changed, or a verdict: stored, with the bus let go
  // (globals.h).
  storeChanges();
}
