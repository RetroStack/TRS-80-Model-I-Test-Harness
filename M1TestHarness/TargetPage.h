#ifndef TARGET_PAGE_H
#define TARGET_PAGE_H

// Target's page (TargetConsole.cpp) once it has asked, and after each UP or
// DOWN: what the buttons do, and from the main menu that another target
// forgets the parts ledger. A panel 128 pixels high or lower, which has no
// footer to say it, takes a short form of each, two lines and one of 21
// characters, so that what it looked like, what the operator says, the
// buttons and the warning stay one page that waits: five lines
// (Paging::pageLines()). A page that runs over waits for a button, and the
// press meant for Target only turns it. The larger panels keep their texts.
//
// Target.h, whose questions these pages answer, is a source of the fault
// tables and stays as it is. No Arduino dependency: test/test_target_page
// wraps these texts on every panel of test/support/Panels.h.

#include "./PackedTexts.h"

namespace TargetPage {

// What the buttons do: UP and DOWN change the choice, any other button
// takes it - from the main menu all but MENU, which leaves the target as it
// was set.
inline PackedText prompt(bool small, bool onRequest) {
  if (small) {
    return onRequest ? TX("UP/DN: change. MENU: back. Other: take it.")
                     : TX("UP/DN: change. Other: take it.");
  }
  return onRequest ? TX("UP, DOWN: something else. MENU: leave it as it is. Any other button: "
                        "this is it.")
                   : TX("UP, DOWN: something else. Any other button: this is it.");
}

// The warning under the prompt.
inline PackedText ledgerWarning(bool small) {
  return small ? TX("Forgets the ledger.")
               : TX("Another target than the one set forgets the parts ledger.");
}

// Whether the warning is shown: from the main menu, with something in the
// parts ledger. The larger panels' sentence is a rule, shown whatever the
// choice; the short one says it of the choice under the prompt, so it is
// shown only where that is another target than the one set - the one that
// taking it forgets the ledger for.
inline bool warns(bool small, bool onRequest, bool ledger, bool otherTarget) {
  return onRequest && ledger && (otherTarget || !small);
}

}  // namespace TargetPage

#endif  // TARGET_PAGE_H
