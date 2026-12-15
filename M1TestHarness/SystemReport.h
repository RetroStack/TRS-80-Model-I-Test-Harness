#ifndef SYSTEM_REPORT_H
#define SYSTEM_REPORT_H

// Writes what a support request needs to the serial log, between a
// "Report: BEGIN" and a "Report: END" line: the firmware, how it was built,
// the display, what is set, and what the tests said when they last ran.
// Nothing is read from the Model I for it. About sends it on RIGHT.
// Defined in SystemReport.cpp.
void logSystemReport();

#endif  // SYSTEM_REPORT_H
