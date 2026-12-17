#ifndef TEXTS_H
#define TEXTS_H

// What the screens print, and how. Texts that several screens show (Text),
// the names of the screens (ScreenName) and the footer's hints (Hint), each
// stored once, in flash, so that its wording cannot drift from screen to
// screen (docs/conventions.md, section 2). Then the console's printing -
// printWrapped() and the others, printPrompt(), printLabel(), printLabelled(),
// printStep(), printVerdict() - and what a
// menu needs of its footer, its notifications and its title's page
// (setMenuFooter(), notifyOnEveryPanel(), showMenuPage()), and a console's
// notifications (notifyIfShown()).
//
// The texts are functions, defined in Texts.cpp, and not F() strings in this
// header: a flash string inside an inline function ends up once in every
// source file that calls it.

#include <Arduino.h>

#include "./Notices.h"
#include "./PackedTexts.h"
#include "./Sentence.h"
#include "./test_types.h"

class ConsoleScreen;
class ContentScreen;

class MenuScreen;
struct ListPosition;

namespace Text {

// "TRS-80 Model I Test Harness"
const __FlashStringHelper* productName();

// Where the project lives, in the two parts a console prints on two lines:
// "github.com/RetroStack/" and "TRS-80-Model-I-Test-Harness".
PackedText repositoryHost();
PackedText repositoryName();

// "Press any button for the main menu."
PackedText pressForMainMenu();
// "Press any button for Diagnosis."
PackedText pressForDiagnosis();
// The one of the two that names where a button leads from a test that goes
// back where it was opened from: Diagnosis, or the main menu
// (GlobalsClass::isOpenedFromDiagnosis()).
PackedText pressForWayBack();

// "Press MENU to go back." For a screen whose footer says M:Back: a panel
// 128 pixels high or lower shows no footer.
PackedText pressMenuForBack();
// What a test shows when GlobalsClass::keepsEvidenceOf() keeps nothing.
PackedText notKeptForDiagnosis();
// "Diagnosis in the main menu names the parts." Under a failure that the
// ledger has kept.
PackedText diagnosisNamesParts();
// "Is the Model I on, and the connector seated?" The cheapest cause, named
// first (conventions 2.5), as a sentence of its own after what was measured.
PackedText isModelIOn();
// The same for an Expansion Interface that gives no sign of itself: "Is the
// Expansion Interface on the cable, and does it have power? It has a supply
// of its own."
PackedText isInterfaceOn();
// "DRAM size is not set. Set DRAM > DRAM Size, or run HW Detection."
PackedText dramSizeNotSet();

// PASS, FAIL or INCONCLUSIVE.
const __FlashStringHelper* outcomeWord(TestOutcome outcome);
// A last result as Globals keeps it (keptOf(), test_types.h), for the
// report: "none", PASS, FAIL, INCONCLUSIVE, "skipped" or "aborted".
const __FlashStringHelper* keptWord(uint8_t kept);
// The same as a menu row's value, four characters: PASS, FAIL, INC.
const __FlashStringHelper* outcomeMark(TestOutcome outcome);
// "Again?": what a row or a cell shows while it waits for a second press
// that confirms the first.
const __FlashStringHelper* again();
// "keyboard scan on the bus": what Bus Check and Target hear of the Model
// I's own program (SeenWorking.h).
const __FlashStringHelper* keyboardScanOnBus();

// "Yes" or "No": whether hardware is fitted or was found, on the display and
// as a word in the log (docs/conventions.md, 2.1 and 3.3).
const __FlashStringHelper* yesNo(bool yes);
// "On" or "Off": a switch the operator sets.
const __FlashStringHelper* onOff(bool on);
// "ABORTED": a run's printNoVerdict() when MENU stopped it.
const __FlashStringHelper* aborted();

// The one sentence every destructive feature shows: the harness does not
// preserve the Model I's memory or its running program (docs/constraints.md,
// section 18). Kept in one place so the wording cannot drift.
const __FlashStringHelper* powerCycleNotice();
// The same as a notification, 19 characters.
const __FlashStringHelper* powerCycleShort();

}  // namespace Text

// Prints a text of any length on a console, broken into lines between its
// words for the width of this display (TextWrap.h). The text ends with a
// line break. It must begin at the start of a line; `indent` spaces are put
// in front of every line of it.
//
// For every sentence that is longer than the narrowest panel is wide: 21
// characters. A sentence split by hand into println() calls fits one width.
void printWrapped(ConsoleScreen& console, const __FlashStringHelper* text, uint8_t indent);
// The same with no indent: most calls, which then pass two arguments, not
// three.
void printWrapped(ConsoleScreen& console, const __FlashStringHelper* text);
// setInk(console, ink), then printWrapped(): the pair is made dozens of times.
void printWrappedIn(ConsoleScreen& console, uint16_t ink, const __FlashStringHelper* text);
// setInk(console, ink), then console.println(text).
void printLineIn(ConsoleScreen& console, uint16_t ink, const __FlashStringHelper* text);
// The same for packed texts (PackedText.h), TX("...") where F("...") was;
// and printText() and printLine() for console.print() and console.println().
void printWrapped(ConsoleScreen& console, PackedText text, uint8_t indent);
void printWrapped(ConsoleScreen& console, PackedText text);
void printWrappedIn(ConsoleScreen& console, uint16_t ink, PackedText text);
void printWrappedIn(ConsoleScreen& console, uint16_t ink, PackedText text, uint8_t indent);
void printLineIn(ConsoleScreen& console, uint16_t ink, PackedText text);
void printText(ConsoleScreen& console, PackedText text);
void printLine(ConsoleScreen& console, PackedText text);

// A prompt - what the operator is asked to do, and where a button leads -
// wrapped, in Ink::PROMPT: the start of a run and the way back at its end
// alike (docs/conventions.md, 2.5). The console is left in that ink.
void printPrompt(ConsoleScreen& console, PackedText text);
// The same for a screen where one button does something and every other
// leads back: `first`, then where the others lead (Text::pressForWayBack()'s
// two) - "RIGHT: wait for RESET again. Any other button: Diagnosis."
void printPromptOr(ConsoleScreen& console, PackedText first);

// The label in front of a value, in the ink for body text, and then the ink
// the value is printed in (ConsoleStyle.h): "Motor timer: " and the number
// after it in Ink::VALUE. A packed label, or an F() one.
void printLabel(ConsoleScreen& console, PackedText label, uint16_t valueInk);
void printLabel(ConsoleScreen& console, const __FlashStringHelper* label, uint16_t valueInk);

// A label and its value (docs/conventions.md, 2.5), in the inks of
// printLabel(): on one line where the two fit, else the value on the next
// line, indented 2 where that fits (ConsoleFit::valueBreak()) - on 21
// columns "Quick probes:" and under it "  28 passed". printLabelled() prints
// the whole line, its value in flash or packed. printLabelFor() prints the
// label and where the value goes, for a value of `valueLength` characters
// that the caller prints after it, with the line's end; breakForValue() only
// where it goes, after the `used` columns of a label the caller printed.
void printLabelled(ConsoleScreen& console, PackedText label, const __FlashStringHelper* value,
                   uint16_t valueInk);
void printLabelled(ConsoleScreen& console, PackedText label, PackedText value, uint16_t valueInk);
void printLabelFor(ConsoleScreen& console, PackedText label, uint16_t valueInk,
                   uint8_t valueLength);
void breakForValue(ConsoleScreen& console, uint8_t used, uint8_t valueLength);
// The characters of a packed text.
uint8_t textLength(PackedText text);

// A step in progress (docs/conventions.md, 2.5), "Testing data bus...", in
// the ink it is given, completed on the same line by printStepResult(). In
// its place `shortLabel`, "Data bus...", where the label and the step's
// longest result, `longest` (nullptr: none), would not fit the line
// (ConsoleFit::stepLabelFits()). Returns the columns the label took.
uint8_t printStep(ConsoleScreen& console, PackedText label, PackedText shortLabel,
                  PackedText longest);
// A step's result after its label of `used` columns, and the line's end:
// " done", or a word and a detail in brackets, " OK (HIGH)". A result
// begins with its space. Where it does not fit, its detail goes on the next
// line, indented - or the whole of it, where not even its word fits
// (ConsoleFit::stepResultBreak()).
void printStepResult(ConsoleScreen& console, uint8_t used, PackedText result);

// The same for a text in RAM: a sentence with a number in it.
void printWrappedRam(ConsoleScreen& console, const char* text, uint8_t indent = 0);
// A sentence of parts, broken into lines as one, with nothing copied
// (Sentence.h): "looks like " and "Rev A, D or E".
void printWrapped(ConsoleScreen& console, const Sentence& sentence, uint8_t indent = 0);
// The console's columns on this display (ConsoleFit.h).
uint8_t consoleColumns();

// The line a result is announced with, in the ink of the outcome:
//   === RESULT: FAIL ===
// without its frame where that would not fit the line ("RESULT:
// INCONCLUSIVE" on 21 columns). The first line of a run's results
// (docs/conventions.md, 2.1: RESULT first).
// The console is left with the ink for body text.
void printVerdict(ConsoleScreen& console, TestOutcome outcome);

// The same line for a run that has no outcome, with the word that says why:
//   === RESULT: ABORTED ===
void printNoVerdict(ConsoleScreen& console, const __FlashStringHelper* reason);

// The name of each screen that is named in more than one place: the label of
// the menu row that opens it and the screen's title (docs/conventions.md,
// 2.3), stored once. The tests whose results the ledger keeps (nine) read
// theirs from its table (LedgerLog.h), so that a ledger line names a test as
// its menu row does. scripts/check_menus.py reads both.
namespace ScreenName {

// "Main Menu": its title, and what its title says on a page of it.
const __FlashStringHelper* mainMenu();
// "Board Rev"
const __FlashStringHelper* boardRev();
// "Target"
const __FlashStringHelper* target();
// "Bus Check"
const __FlashStringHelper* busCheck();
// "HW Detection"
const __FlashStringHelper* hwDetection();
// "Diagnosis"
const __FlashStringHelper* diagnosis();
// "DRAM"
const __FlashStringHelper* dram();
// "DRAM Viewer"
const __FlashStringHelper* dramViewer();
// "DRAM Tests"
const __FlashStringHelper* dramTests();
// "DRAM Single"
const __FlashStringHelper* dramSingle();
// "ROM"
const __FlashStringHelper* rom();
// "ROM Detection"
const __FlashStringHelper* romDetection();
// "ROM Viewer"
const __FlashStringHelper* romViewer();
// "ROM Dump"
const __FlashStringHelper* romDump();
// "Cassette"
const __FlashStringHelper* cassette();
// "Cass. Tests"
const __FlashStringHelper* cassTests();
// "Song Player"
const __FlashStringHelper* songPlayer();
// "Video"
const __FlashStringHelper* video();
// "Screen Mirror"
const __FlashStringHelper* screenMirror();
// "VRAM Viewer"
const __FlashStringHelper* vramViewer();
// "VRAM Tests"
const __FlashStringHelper* vramTests();
// "VRAM Single"
const __FlashStringHelper* vramSingle();
// "Test Screens"
const __FlashStringHelper* testScreens();
// "Keyboard"
const __FlashStringHelper* keyboard();
// "Advanced"
const __FlashStringHelper* advanced();
// "Signal Gen"
const __FlashStringHelper* signalGen();
// "Exp Interface"
const __FlashStringHelper* expInterface();
// "EI Check"
const __FlashStringHelper* eiCheck();
// "EI Writes"
const __FlashStringHelper* eiWrites();
// "EI RAM"
const __FlashStringHelper* eiRam();
// "EI Single"
const __FlashStringHelper* eiSingle();
// "EI Viewer"
const __FlashStringHelper* eiViewer();
// "Port Scan"
const __FlashStringHelper* portScan();
// "About"
const __FlashStringHelper* about();
// "Shield Test"
const __FlashStringHelper* shieldTest();
// "Help"
const __FlashStringHelper* help();

}  // namespace ScreenName

// Footer hints: what a button does on this screen, as "<button>:<verb>".
namespace Hint {

// "M:Back" - MENU leaves the screen for the one above it.
const __FlashStringHelper* back();
// "Hold M:Stop" - MENU, held until a step ends, stops a run.
const __FlashStringHelper* holdToStop();
// "Any:Back" - every button leaves the screen for the one above it.
const __FlashStringHelper* anyBack();
// "RT:Again?" - RIGHT, pressed again within the held-line question's window,
// goes ahead (HeldLineGate.h). Nine characters: a footer of three hints at
// most holds it (Notices::hintsShown()).
const __FlashStringHelper* again();

}  // namespace Hint

// The footer of a menu: MENU leaves it, LEFT and RIGHT select the marked row.
// The library's own footer says it in its own notation ("[M] Back", "[S]
// Select"), and not that LEFT and RIGHT select the row as well.
// withBack: false for the main menu, which has nothing above it.
void setMenuFooter(ContentScreen& menu, bool withBack = true);

// A notice of a menu, the keyboard tester or the oscilloscope, in a
// notification on every panel: on one 128 pixels high or lower the library
// draws it in a band over the content's last line, which these screens draw
// again when it goes (Notices.h).
void notifyOnEveryPanel(ContentScreen& screen, const __FlashStringHelper* text,
                        unsigned long durationMs = 3000);
// A notice of a console or the Screen Mirror, in a notification on a panel
// with a footer. On one 128 pixels high or lower the band would hide a line
// of text: the harness sends none there, and the screen says the same in its
// own content (Notices.h).
void notifyIfShown(ContentScreen& screen, const __FlashStringHelper* text,
                   unsigned long durationMs = 3000);

// A run that MENU, held, stops - a RAM suite, Cass. Tests, ROM Dump, a song -
// says so in its footer, "Hold M:Stop" (Hint::holdToStop()). A panel without
// a footer (Notices::footerShown()) says it in the title, from the moment
// the run has the bus until it gives it back: cueInTitle(screen,
// Hint::holdToStop()), then cueInTitle(screen, <its title>). Drawn at once;
// nothing on the other panels.
void cueInTitle(ContentScreen& screen, const __FlashStringHelper* title);

// A menu that runs over a page on the panels 128 pixels high or lower says in
// its title which page is shown: "Main Menu 2/3" (MenuPages.h). From the
// menu's loop(), with its name and its rows; `shown` is the page the title
// says, 0xFF at first. Not before the first loop(): the log names a screen
// by its title when it opens.
void showMenuPage(MenuScreen& menu, const __FlashStringHelper* name, uint8_t rows, uint8_t& shown);
// The list position the header of such a menu shows: `position`, the
// library's ("7/15"), on the larger panels, and none beside the title's page
// on the small ones (MenuPages.h). From its _getListPosition(), with
// MenuScreen::_getListPosition().
ListPosition pagedListPosition(const MenuScreen& menu, ListPosition position);

#endif  // TEXTS_H
