#ifndef DIAGNOSIS_CONSOLE_H
#define DIAGNOSIS_CONSOLE_H

#include <ConsoleScreen.h>

// Diagnosis: the parts ledger. What the tests that have run so far say about
// each part of the board - which are tested good, which are suspected of a
// failure, which cannot be decided while a suspect stands, which nothing
// has asked about, and which the harness cannot reach at all - and the test
// worth running next. "Diagnosis" in the main menu.
//
// It only reads what the tests recorded (Ledger.h) and writes the same to
// the serial log. It does not touch the Model I.
//
// RIGHT opens the test it names. LEFT forgets everything that was recorded,
// for another machine or after a repair. MENU leads back to the main menu.
class DiagnosisConsole : public ConsoleScreen {
 public:
  DiagnosisConsole();
  Screen* actionTaken(ActionTaken action, int8_t offsetX, int8_t offsetY) override;

 protected:
  void _executeOnce() override;

 private:
  // What RIGHT opens: a test the ledger asks for, or one of the two suites
  // when the probes have nothing left to ask.
  enum class Next : uint8_t {
    NONE,
    BUS_CHECK,
    HW_DETECTION,
    ROM_DETECTION,
    EI_CHECK,
    DRAM_TESTS,
    VRAM_TESTS,
    EI_RAM_TESTS
  };

  class Page;  // the reader of the ledger that prints this screen

  Next _next;
};

#endif  // DIAGNOSIS_CONSOLE_H
