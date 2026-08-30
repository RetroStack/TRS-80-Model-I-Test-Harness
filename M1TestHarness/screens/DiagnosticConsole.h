#ifndef DIAGNOSTIC_CONSOLE_H
#define DIAGNOSTIC_CONSOLE_H

#include <ConsoleScreen.h>

// Forward declaration of result structures
struct ResetButtonTestResult;

class DiagnosticConsole : public ConsoleScreen {
 private:
 public:
  DiagnosticConsole();
  bool open() override;
  void close() override;
  Screen *actionTaken(ActionTaken action, int8_t offsetX, int8_t offsetY) override;

 private:
  void _executeOnce() override;
  ResetButtonTestResult verifyResetButton();
};

#endif  // DIAGNOSTIC_CONSOLE_H
