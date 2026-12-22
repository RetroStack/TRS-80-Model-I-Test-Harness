# User guide

What each screen of the Test Harness does, what it does to the Model I, and how to read
what it says. For installing the firmware see the [README](../README.md); when something
does not work, [troubleshooting.md](troubleshooting.md).

This describes firmware 1.8.0.

## Contents

- [Before you start](#before-you-start)
- [Buttons, results and the LED](#buttons-results-and-the-led)
- [Start-up](#start-up)
- [Board Rev](#board-rev)
- [TESTMod](#testmod)
- [Target](#target)
- [Bus Check](#bus-check)
- [HW Detection](#hw-detection)
- [Diagnosis](#diagnosis)
- [DRAM](#dram)
- [ROM](#rom)
- [Cassette](#cassette)
- [Video](#video)
- [Keyboard](#keyboard)
- [Advanced](#advanced)
- [Exp Interface](#exp-interface)
- [About, Shield Test, Help](#about-shield-test-help)
- [The serial log](#the-serial-log)
- [Known limitations](#known-limitations)

## Before you start

- **Tests destroy what is in the Model I's memory** and stop the program that was running.
  Switch the Model I off and on again when you are done.
- Plug and unplug the cable with the Model I switched off.
- **Power the harness first.** USB into the Mega, then the Model I on; the Model I off before
  USB comes out. On a Rev A, D or E board a Model I that is on feeds an unpowered harness
  through Mega pin 17. Flash new firmware with the Model I off or the cable unplugged.
- **On an Expansion Interface**, the cable goes onto its bus connector (`J2`), where the
  Model I's cable goes - never onto its outward connector (`J3`) on the other side, where the
  interface drives the bus itself. See [Exp Interface](#exp-interface).
- Have the Model I switched on when the harness starts: its first steps listen on the bus,
  then check it.
- **Connect the serial terminal before you start, if you want a report.** Opening the Mega's
  USB port normally restarts it (the port's DTR line resets the board), and a restart runs
  the start-up checks again. Some terminals can open the port with DTR off; then it does not
  restart. Nothing is lost (1.8.0): your settings - Board Rev, the DRAM size you chose and
  TESTMod - come back at the start ([Start-up](#start-up)), and Diagnosis offers every
  result, the parts ledger and a swap being judged back ([Diagnosis](#diagnosis)).
- Connect a serial terminal at 115200 baud if you can. Everything a test finds is written
  there, in more detail than the display has room for. To keep it in a file, see
  [Capturing the serial log](#capturing-the-serial-log).
- **If the harness stops answering** - the screen does not change and no button does
  anything - hold MENU for a few seconds: a long run, whose hint says `Hold M:Stop`, looks
  at MENU only now and then. If nothing changes, press the RESET button on the shield, not
  the Model I's: the Mega starts again and lets go of `TEST*`, which the Model I's pull-up
  takes back HIGH. Do not pull the USB cable to stop it while the Model I is on (above).
  Then switch the Model I off and on: its program has stopped.

**Taking the bus.** To read or write the Model I's memory the harness pulls the `TEST*`
line, which stops the CPU and disconnects it from the bus. The Model I does this without
waiting for the CPU to finish its current instruction, so now and then a takeover goes
wrong: the machine crashes, or the harness reads nonsense for that one run. This is a
property of the Model I, not a defect of your machine. A result that is different the
second time is a reason to run the test a third time.

## Buttons, results and the LED

MENU goes back; where it does something else the screen says so (Target at the start, the
start's Bus Check and HW Detection, Shield Test). The shield's joystick, an optional
module, moves like UP, DOWN, LEFT and RIGHT where one was found at power-on; a press that
starts or confirms something is taken only with the stick at rest. A full page waits: any
button shows the rest, and does nothing else; where the page also goes on by itself, LEFT holds
its countdown. In a menu UP and DOWN move and LEFT, RIGHT or SELECT opens the
row. A row that shows a value on its right is a setting: LEFT or RIGHT changes it - where
it has more than two values (DRAM Size, Signal Gen, TESTMod), RIGHT or SELECT takes the
next and LEFT the one before - on TESTMod as far as `Unknown`. `<` marks
the current choice in a list.

A full page that waits says so in the line at the bottom of the screen; on a panel 128
pixels high or lower that line is a band under the page's last line. There a menu longer
than the panel says in its title which of its pages is shown: `Main Menu 2/3`. A larger
panel says instead which row is selected, at the right of the title: `7/15`.

On every other screen the line at the bottom says what the buttons do there, as
`button:what` - `M:Back`, `RT:Start`, `UP/DN:Page`. `M` is MENU, `LT` `RT` `UP` `DN` the
direction buttons, `SEL` SELECT; two with a `/` between them, as `UP/DN`, are either of the
two, `DIR` is the four direction buttons where they move something the way they point, and
`Any` is any button. A hint that begins with "Hold" needs the button held down,
because the harness is busy and only looks at it now and then. Displays 128 pixels high or
lower have no such line; the screen says it in its text, and while a run holds the bus -
a RAM test, Cass. Tests, ROM Dump, a song - its title reads `Hold M:Stop`.

A test ends with one of three results:

| Result | Means |
| --- | --- |
| PASS | The test looked and found nothing wrong |
| FAIL | The test found a fault and says where |
| INCONCLUSIVE | The test could not tell. It is not a pass. The screen says why: a button was not pressed in time, a line reads a level that is normal in one setup and a fault in another, the bus could not be trusted |

The result comes first: once a test has run, its page opens with `=== RESULT: FAIL ===` (or
PASS, or INCONCLUSIVE) and what it found, and the details follow, on a small panel on the
pages after it. Where a label and its value do not fit a line - on the 128x64 panels most of
all - the value stands on the line under its label: "Quick probes:" over "28 passed".

A run that was stopped with MENU, or that could not take the bus, has no result at all:
`ABORTED` or `SKIPPED`. The LED goes off, and the main menu shows nothing beside the test
until it runs again.

The LED: **blue** while a test works or the harness holds the bus, **yellow** when you are
asked to do something or a result is inconclusive, **green** for pass, **red** for fail. It
goes off when you leave the screen. A hold of a few milliseconds - a viewer's page, a load
of the Screen Mirror, a test screen - does not light it. The keyboard tester uses it for the
keys (Keyboard, below).

The main menu shows beside Bus Check, HW Detection, DRAM, ROM, Cassette, Video, Keyboard and
Exp Interface what that test said when it last ran: `PASS`, `FAIL` or `INC.`. Exp Interface
has three tests behind it, EI Check, EI Writes and EI RAM: it shows them together, `FAIL` when
any of them failed. In their own menus the rows DRAM Tests, ROM Detection, Cass. Tests, VRAM
Tests, EI Check, EI Writes and EI RAM show the same for their test. They are kept in the
harness's EEPROM with what the parts ledger recorded (1.8.0): after a reset or a power cycle
Diagnosis offers them back. Clearing the ledger on Diagnosis (LEFT, then RIGHT) or choosing
another Target forgets them.

## Start-up

1. **Logo.** Five seconds, or until a button is pressed.
2. **Welcome.** Says that tests overwrite the Model I's memory and what comes next, and on
   the colour panels the settings kept from before (below). It moves on after five seconds
   or on a button. **MENU goes straight to the main menu** without the steps below - for a
   harness that is not plugged in yet.
3. **Target**, described below: what is on the cable. It moves on after five seconds or on
   a button, and waits for you where its answer changes what the harness does to the bus.
4. **Bus Check**, described below. It needs you: it asks you to press RESET on the Model I.
   A FAIL stays on the screen. Anything else moves on after five seconds.
5. **HW Detection**, described below. It moves on to the main menu after five seconds or on
   a button.

While a screen waits to move on, the progress bar at the bottom fills; it is full when the
screen moves on, and a button that keeps you on the screen empties it.

If the bus check could not take the bus, the next screen is the main menu, and nothing has
been detected. Fix the cause and run Bus Check and HW Detection from the menu.

**Your settings are kept** (1.8.0): Board Rev, the size you chose in DRAM > DRAM Size and
TESTMod are written to the harness's own memory (the Mega's EEPROM) once you change one,
and set again before the Welcome page at every start - after a power cycle too. The
colour panels say so under the version, `Kept: board Rev G, DRAM 16KB, TESTMod Yes`; on
the small panels the main menu's rows show them. The log says `Config: stored settings
applied`, then each setting as it changes. A board revision kept from another machine is
caught by the start's HW Detection where pin 39 or RAS* and CAS* do not fit it, as one you
set: "does not fit" (see [HW Detection](#hw-detection)). Target is asked
again at every start, and the lower-case modification starts afresh. What the tests found
is kept too, and offered on [Diagnosis](#diagnosis). If
what is kept cannot be read - written by a firmware with another layout, or damaged - the
log says `Config: stored settings invalid (crc), not used` (or `magic`, `version`,
`field`), the defaults stay, and what is set is written again. The Welcome page says
"Settings invalid." and **does not move on by itself**: set Board Rev, TESTMod and the DRAM
size again - any button goes on to Target, MENU to the main menu.

## Board Rev

The revision of the Model I's main board: Rev A, D, E, G, or one of the Japanese boards
(TEC 10 to 50). Nothing on the expansion connector tells them apart, so you set it. It is
"Unknown" until you do.

What it changes:

- With a **TEC** board set, the RAM tests name that board's chips, which have nothing in
  common with the US ones, and test all eight bits of video RAM. Bus Check does not count
  the data lines that board's pull-up pack holds high (Bus Check, below).
- With **Rev A** set you are shown a caution first and have to press again: that board keeps
  driving `RAS*`, `CAS*` and `MUX` while the harness drives them too. Signal Gen then asks
  again before it drives one of them against the board (Signal Gen, below).
- With nothing set, the RAM tests say that their chip names are those of a US board.

**A hint, not a setting.** Nothing tells the boards apart for certain, but three things the
harness sees anyway narrow it down. HW Detection shows what fits under the Board Rev line -
"looks like Rev G" - and "does not fit" when what you have set is not among them:

| Seen | Says | Unless |
| --- | --- | --- |
| Pin 39 of the connector at ground | Rev G or a Japanese board | - |
| Pin 39 not at ground, and the board answers | Rev A, D or E | the wire is broken |
| `RAS*` and `CAS*` held high with `TEST*` low (Bus Check) | Rev A, which keeps driving them | the lines are shorted to +5 V |
| The same two let go | Not a Rev A | its gate is dead |
| Video RAM does not keep bit 6 | Not a Japanese board | a chip of bit 6 is missing |

Together they single out a stock Rev G and a Rev A. Rev D and Rev E look the same from the
connector; for Diagnosis it does not matter which of the two you set, they share one table
of parts. A Rev G with the lower-case modification looks like a Japanese board. A board
that is off gives no hint at all.

The Board Rev menu shows the same hint where you choose: once HW Detection has run, the
rows that fit say `fits` - Rev D and Rev E both, or all five TEC boards - and the row that
is set keeps its `<`. No row says it where the hint rules nothing out, or where nothing
fits. Choosing still sets nothing but what you choose.

## TESTMod

Whether your Model I has the TESTMod fix: the trace from `TEST*` to the bus buffers cut, and
the Z80's `BUSAK*` wired in its place, so that the buffers switch off only once the CPU has
let go of the bus (the TRS-80 Model I Arduino Library's `docs/TESTMod.md`). The harness
cannot see it - `BUSAK*` is not on the edge connector - so you say so: the main menu's
TESTMod row, `Unknown` at the first start. RIGHT or SELECT steps it to `No`, then `Yes`, then
round to `Unknown`; LEFT steps back, from `Yes` to `No` to `Unknown`, and stays there. Only
a press forward from `No` says `Yes`. It is kept with your other settings.

What it changes:

- **Yes** - a screen does not take the bus while `WAIT*` reads LOW: a Z80 held in a wait
  state never lets go, and with the fix its buffers would stay on while the harness drives
  the bus. The screen shows "No bus: WAIT* LOW" and the log `Bus: not taken (<screen>),
  WAIT* is LOW: the Z80 cannot let go`. Find what holds `WAIT*` - Bus Check names it stuck
  LOW - and the screens take the bus again.
- **No** or **Unknown** - they take it with a caution, as on a Model I as it left the
  factory (Bus Check, below).
- **Run all** in Diagnosis runs only with **Yes**: an unattended run of many takeovers is
  what the fix is for ([Diagnosis](#diagnosis), "Run all").

The report says what you set, with where a run of all tests is: `Report: runAll=idle
testMod=Yes`.

## Target

What is at the other end of the cable. The forty pins are the same whatever it is, so the
harness cannot read it off them. It collects signs and proposes; you decide.

It listens first, with every pin an input, and then takes the bus once and reads three
places. To a Model I it writes nothing. Where all of that has found nothing, and no data
line is held, it asks one thing more, which writes: whether memory answers at `8000` or
`C000`, and if so at `4000`. Two cells each, and what they held is put back.

| Line | What it means |
| --- | --- |
| RAS\*, RD\* move | A Z80 is running at the other end |
| Pin 39 at ground | A main board is there: a Rev G or a Japanese one, on or off, or an older one that is switched off. "Not at ground" says nothing by itself |
| ROM's place answers | Something drives the data bus at `0000`. Empty ROM sockets answer too: the board's buffers do |
| Keyboard port answers | `3800` reads `00`, driven |
| Interface clock ticks | Bit 7 of `37E0` is clear after a read and set again within 30 ms: the Expansion Interface's 25 ms clock. Reading it costs that clock one tick |
| Memory 8000-FFFF answers | Shown only when it was asked. Two cells there keep two different bytes: an Expansion Interface's memory. A cable with nothing on it cannot do that |
| Memory at 4000 answers | Asked only when the line above answered. A main board's memory: an interface has none there |

| It proposes | When |
| --- | --- |
| Model I | Any one sign of a Model I. One is enough on purpose: a main board with a dead ROM is a Model I with a fault, not an empty cable |
| Model I + EI | The same, and the clock ticks |
| EI alone? | No sign of a Model I, and the clock ticks - or memory answers at `8000` or `C000` and none at `4000`. It waits for a button: with no Model I the harness leaves out what only a Model I has |
| nothing | No sign at all |
| EI outward? | `RD*` moves and `RAS*` never does: the cable is on the outward connector of an Expansion Interface, whose own buffers drive the bus there - or on a Model I whose `RAS*` does not reach the cable. It waits for a button, and **nothing takes the bus while this is the target** - but for Target itself once `RAS*` moves: then the cable has been moved, and it asks again. Opened again while `RAS*` is still, it asks nothing and proposes EI outward again |

UP and DOWN change the proposal; any other button takes it. Each press shows a page of its
own: what it looked like (`LOOKS LIKE:`), what you say (`YOU SAY:`) and the buttons. Opened
from the main menu, it shows what is set as well, and MENU goes back with that left as it is. Nothing is closed to you because
of what is set here, with the one exception above. Setting another target forgets what the
tests recorded for the parts ledger, and the results beside the menu rows: it is another
machine.

On a panel 128 pixels high or lower the page is the proposal and the buttons only -
`LOOKS: Model I` and `UP/DN: change. Other: take it.`, from the main menu `UP/DN: change.
MENU: back. Other: take it.` and, where the choice is another target than the one set and
the ledger holds something, `Forgets the ledger.` - with a line above them where something
stopped the questions; what is set is on the main menu's Target row, and the signs it heard
are in the log (`Target: ras=...`).

What it cannot see:

- **The outward connector while the Model I behind it is not running.** The harness then
  hears nothing, asks, and drives against the interface's buffers. Do not plug the harness
  into the outward connector of an Expansion Interface; this screen is a second line of
  defence, not the first.
- **An Expansion Interface whose clock is dead, next to a Model I.** It looks like no
  interface: memory at `8000` beside a Model I is not a sign of one, there are main boards
  with 48K on them. Say so yourself with UP and DOWN. Alone on the cable such an interface
  is known by its memory - unless it has none fitted, and then it is "nothing". Taken for a
  Model I, its memory is found by HW Detection all the same, and HW Detection and Diagnosis
  then say "Memory above 16K, Target says no interface.": the ledger judges it as the main
  board's.
- **An older main board that gives no sign of itself, with an interface behind it.** A
  Rev A, D or E whose address decoder is dead and whose Z80 does not run answers nowhere,
  and has no ground on pin 39. If the interface behind it has no clock either, all that
  answers is the interface's memory, and the proposal is "EI alone?". You see where the
  cable goes: say Model I + EI.
- **A cable with nothing on it, for certain.** If an open wire reads high on your harness,
  the empty cable looks like a main board without ROMs and is called a Model I.

## Bus Check

Looks for lines of the bus that do not move, and for lines that follow each other. It runs at
start-up and from the main menu.

**What it does to the Model I:** it holds the bus for a few seconds. DRAM is not refreshed
during that time, so the machine's memory is lost.

In order - each step's line ends in "done" or what it read once the step is over. Where a
step's line would not fit, as on the 128x64 panels, the step has a short label, "Model I...
running", "Data bus... done", and what it read in brackets goes on the line under it:

1. **Listening for the Model I.** Before driving anything it watches `RAS*` and `RD*` for
   ten milliseconds. A running machine moves them thousands of times. "no activity" means
   the Model I is off, not connected, held in reset, or its CPU does not run. The check goes
   on either way, and what it says later starts from this.
2. **TEST\*.** It must read HIGH before the harness pulls it, and LOW once it does. If not,
   the bus cannot be taken: the check stops there, and the next screen is the main menu.
   Its page opens with `=== RESULT: FAIL ===` and "Bus tests aborted.", then the likely
   causes. It counts as FAIL - in the main menu, on the LED and in the report: it has
   measured a fault. The log's line says `RESULT ABORTED`.
3. **Data, address and control lines.** Each is checked for being stuck HIGH or stuck LOW.
4. **Crosstalk** (experimental). Where no line is stuck, the harness pulls one line LOW at a
   time against the pull-ups on the others and notes the lines that follow it - a bridge
   between two of them, a solder splash, a crushed ribbon. It takes some 30 milliseconds.
   It never pulls a write strobe, so a bridge between `WR*` and `OUT*` is not seen. A pair it
   finds is inconclusive, not a failure, until the check has been confirmed on machines: the
   page lists the pairs and says "This check is experimental."
   [Diagnosis](#diagnosis) and the report say the pairs the last Bus Check found.
5. **TEST\* release.** The harness lets go of `TEST*` and checks that it returns HIGH.
6. **Reset button.** You have five seconds to press and release RESET on the Model I. The
   harness watches `SYS_RES*` go LOW and HIGH again.

The results open with the verdict and what it found; a section for each check follows, and
names every stuck line (`A12`, `D3`, `RD*`):

- **PASS**: no stuck line, `TEST*` was released, RESET was seen.
- **INCONCLUSIVE**: nothing is stuck, but something could not be judged, and the lines
  under the verdict say what: "RESET not pressed", the usual one; "INT\* is LOW", which is
  normal with an Expansion Interface attached and a fault without one; "INT_ACK\* is LOW";
  "Crosstalk pairs", lines that follow each other; "TEST\* floats".
- **FAIL**: with one stuck line, the verdict names it - "D3 is stuck LOW: check its buffer
  and trace." With several, the question is what they share - first of all whether the
  Model I is on and the connector seated, which is also what the listening step tells you.
  With none, it says what `TEST*` or RESET did: "TEST\* stays LOW after its release.",
  "RESET was not released.", "SYS_RES\* was LOW from the start."

What it does not check is listed under "Not checked": with the crosstalk check run, a bridge
between `WR*` and `OUT*`; where lines are stuck, the crosstalk check itself.

**RESET not pressed in time**, with the check run from the main menu or from Diagnosis: the
prompt says "RIGHT: wait for RESET again. Any other button: the main menu." (or "Diagnosis."),
the footer `RT:Retry` (1.8.0). RIGHT takes the reset step alone, once more - five seconds to
press and release RESET, with the bus let go and nothing driven, as in the run - and the
verdict follows from it and from what the other checks found, with its LED and its mark in
the main menu. While nobody presses RESET, RIGHT is offered again. The log has a `Diag:
START reset again` line before the step's and the new `RESULT`. At start-up every button moves
on, as before.

**With an Expansion Interface alone as the target** the check leaves out what only a main
board has. It does not listen for a Z80 and does not ask for RESET. `TEST*`, `INT*` and
`WAIT*` have their pull-up resistors on the main board; without one the harness reads them
with its own pull-ups on, or they would read whatever they like. `INT_ACK*`, which only a
main board drives, is not judged, by the crosstalk check either: its results list it under
"Not judged". `INT*` LOW is the normal state there: the interface's clock asks every 25 ms
and nobody answers while the bus is held. Afterwards the start goes to the main menu: HW
Detection asks a Model I's questions.

With **nothing** as the target the check runs as for a Model I. If it finds lines held, the
start does not go on to HW Detection, which would drive them.

**A held address line or strobe** - `RAS*`, `MUX`, `CAS*`, `RD*`, `WR*`, `IN*` or `OUT*` -
stops the start at the main menu too, whatever the target: the bus check drives each line for
a moment, HW Detection would hold it for as long as it runs. Every screen that holds the bus
for more than about a second in one run then asks first: HW Detection, Keyboard, the three RAM
suites and each row of their Single menus, Screen Mirror, a viewer's dump (RIGHT), ROM Dump,
Cass. Tests and each song of the Song Player - from its menu, and from Diagnosis's RIGHT. The
first press names the line in the log and shows "Again?" on the row, `RT:Again?` in the footer
of Diagnosis and of a viewer, and "A12 held: again?" - the line's name - as a notification:
from a menu on every panel, from Diagnosis or a viewer on a larger panel and on a page of its
own on a smaller one; a second press within three seconds
opens the screen. After that the row and the footer say what they said before, and the next
press asks again. EI
Writes asks for RIGHT twice anyway; its page names the line. The screens that write - the RAM
suites, the cassette tests, the songs, EI Writes - ask about a held data line as well, since
they drive the data lines at every write. Target, ROM Detection, EI Check, a viewer's page, a
test screen, Char Mode, Char Gen and the motor relay read or write a little and do not ask;
nor do Signal Gen and the oscilloscope, which drive what you set. The first screen after a
Bus Check that drives a held line, asked or not, says so in the log, once:
`Bus: A12 found held, driven by video menu`. What a Rev A holds (below) does not count. The
next Bus Check that finds the lines free ends it.

**`TEST*` held LOW** - before the harness drove it, or still low after it let go - stops the
bus check. The harness then leaves the pin as an input instead of driving it HIGH against
whatever holds it, and no screen takes the bus until a Bus Check finds the line free.

**`WAIT*` held LOW** stops the Z80 where it is, and the bus check names the line stuck LOW.
The screens take the bus all the same: on a Model I as it left the factory that does no
harm, since `TEST*` switches the Z80's buffers off by itself. Each says so at its first
takeover, `Bus: WAIT* is LOW (...)` in the log and "Caution: WAIT* LOW" on a panel with a
footer. On a Model I with the TESTMod fix, whose buffers wait for the Z80 to let go, set
TESTMod to Yes (above): the screens then refuse the bus, "No bus: WAIT* LOW", until `WAIT*`
is fixed. The harness cannot tell that the fix is there.

**A `TEST*` that does not go LOW when driven** stops the bus check too. Every later attempt to
take the bus is refused with "TEST* does not go LOW when driven" in the log, and nothing is
driven: the harness drives `TEST*` LOW, reads it back 5 microseconds later, and lets it go
again when it still reads HIGH.

**On a Rev A board** `RAS*` and `CAS*` read as held HIGH and `MUX` as held LOW: that board
keeps driving them while `TEST*` is low. With Board Rev set to Rev A the three are shown as
held by the board and are not counted. With anything else set they are three stuck lines and
a FAIL, with a line that says this is exactly what a Rev A holds - set Board Rev if it is
one. One of the three held the other way round is a fault on any board.

**On a Japanese (TEC) board** a 4.7k resistor pack holds `D0`-`D7` high, and the bus check
reads all eight as held HIGH. It then drives each of them LOW for a moment, on its own. With
Board Rev set to a TEC board, the lines that give way are shown as held by the board's pack
and are not counted; one that does not give way is held by more than a resistor and stays a
FAIL. With anything else set - and Board Rev is Unknown at every start - they are eight stuck
lines and a FAIL, with a line that says that lines which give way like this are what a
Japanese board holds - set Board Rev if it is one, then run Bus Check again. A line that an
output drives HIGH gives way too, which is why only your setting decides. These readings
come from the board's schematics; no Japanese machine has been measured yet.

## HW Detection

Finds out what it can about the machine and sets the harness up for it. It writes eleven
cells of video RAM and fifteen of each 16K of DRAM it probes, and puts back what was in them;
it writes port FF - the display width, set back as it was, and the cassette output and the
motor, off. Opened from the main menu or from
Diagnosis it stays on the screen until you press a button.

| Line | What it is |
| --- | --- |
| Board Rev | Your setting, never detected. Under it, when the harness can narrow it down: "looks like Rev G", or "does not fit: looks like Rev A, D or E" when your setting is not among the boards that fit. See [Board Rev](#board-rev) |
| Lowercase Mod | Whether the machine stores bit 6 of video RAM. "INCONCLUSIVE" keeps the setting as it was |
| DRAM Detected | How much dynamic RAM answers from `4000` up, or "none". A line "8000 answers, wrong bits 0x08" under it: where the count stopped there is memory, but with those bits wrong - a bad chip, not the end of memory. A line "6000 repeats 4000": from there the memory answers with the cells of the block it names - an address line that does not reach the chips, or the multiplexer that gives it to them, not a chip. "Memory above 16K, Target says no interface." where more than 16K answers and [Target](#target) is Model I or not set: a 48K main board, or an interface Target did not see - the ledger then judges that memory by the table of the main board alone, which can clear a faulty part. Set Target to Model I + EI if an interface is on the cable |
| Quick probes | A short look at everything the bus reaches, while the bus is held anyway: is the ROM's place driven and the gap behind it silent, does each bit of video RAM and of each 16K of DRAM keep what is written, does port FF answer, is the keyboard at rest. "28 passed", or "1 of 28 failed". They decide nothing on this screen; what they found goes to the parts ledger, which says which parts it clears and which it puts under suspicion |
| 3000-37DF, Edges | Between the ROM and the keyboard nothing answers (`3400-37DF` on a Japanese board, whose ROM socket D is at `3000`). Sixteen addresses there are read eight times each: "quiet", or how many of them read differently from one read to the next - something that drives now and then. The edges: the ROM's last byte and the first and last of video RAM drive all eight lines, the gap's first and last byte none - "as on a stock board", or "odd, see log". Shown, not judged: the quick probes ask the gap already. On a TEC board the edges say "not judged": its pull-up pack makes every line read as driven, and the quick probes do not count the ROM's place or the gap there either. `37E0-37FF` is never read here |
| ROM | The ROM set, if its checksums are in the library's table |
| Char Mode | 64 or 32 characters to the line, as the machine reports it |
| DRAM Configured | The size the DRAM tests and viewer will use. Every detection sets it until you set it in the DRAM menu; from then on it is yours. "(assumed)" when it is not what answered: no DRAM answered and the standard 16 KB was taken, or a chip with a wrong bit, or memory that repeats, ended the count and its 16K bank is counted in, so that the tests reach it |

The page opens with the result, `=== RESULT: PASS ===` when every probe of a setting
answered, and the lines of the table above follow it. It is about the settings: quick probes that failed
are the parts ledger's and leave it as it is, and a line under it, in yellow, says "Quick
probes found faults: Diagnosis names the parts." If the result is not complete - something
was inconclusive, or the bus could not be trusted - it says INCONCLUSIVE, the LED is yellow
and the main menu shows `INC.`. Without the bus nothing is probed:
the LED is off and the main menu shows nothing beside HW Detection. You can set the DRAM size and
the lower-case modification by hand in the DRAM and Video menus.

**SELECT soaks the quick probes** (1.8.0), for a fault that comes when the machine is warm, or
now and then: opened from the main menu or Diagnosis, after a run whose quick probes went to
the ledger, the prompt says "SELECT: soak the quick probes. Any other button: the main menu."
(or "Diagnosis."), the footer `SEL:Soak`. The probes then run lap after lap - about thirty a
second - in one hold of the bus with the refresh running, as the RAM suites hold it, until you
hold MENU; the footer says `Hold M:Stop`, on the small panels the title. Nothing is detected
again and no setting changes: the laps ask what the run found. While a line Bus Check found
held would be driven, SELECT asks first ("A12 held: again?"), as the other long runs do. The
log counts the probes that have failed each time one fails for the first time, `Detect: SOAK
lap 12, 1 failing`, and at the end `Detect: SOAK laps=4210 failing=DRAM 4000 bit 3`. The page
then has the laps, `Soak: 4210 laps, 37 failing (minutes 0-2)`, as a RAM soak's summary. What
passed and what failed go to the parts ledger once, at the end - a probe that did both
"comes and goes" in Diagnosis - unless the ROM reads otherwise at the end than at the start:
then the page says the bus is not reliable and nothing of the soak is kept. The soak has no
verdict of its own: the LED goes out, and the run's result stays in the main menu and the
report.

## Diagnosis

The parts ledger. Every test that runs leaves behind what it found, one yes or no at a
time: this line is not held low, that bit of the DRAM keeps what is written to it. This
screen puts those together and says, for every part of the board, where it stands. It reads
nothing from the Model I.

**After a reset** - the Mega's button, a terminal opening the port, a power cycle - the
first visit asks first (1.8.0): "Stored results from before the reset: RIGHT keeps them, LEFT
forgets them." What the tests found before it is kept in the harness's EEPROM, written as
each test's verdict lands.

- **RIGHT** adds it to what this start has found, as if this session had found it too: the
  ledger, the results beside the menu rows, the report and a swap being judged read as they
  did before the reset. Where this start found something itself - a result, a swap - that
  stands.
- **LEFT** forgets it: the ledger is this start's, and this start's results are kept in its
  place.
- MENU leaves the question for the next visit. Until you answer, what this start finds is
  not kept: answer before you run tests you want to keep.

It asks only where the stored results add something to what the start's checks found
again, and only on the boards they were found on - Board Rev, Target, Lowercase Mod as they
were. Otherwise the ledger opens as always and this start's results are kept from then on.
The log says `Ledger: stored results offered`, then `kept` or `forgotten`.

**Set Board Rev first.** The ledger has the parts of a Rev G main board and, since 1.8.0, of
a Rev D or E, which are the same board to it. On any other setting - Rev A, a Japanese board,
Unknown - it lists what failed and names no part of it. What the tests recorded before you
set it is kept - but for what is no fact of the board you set. Set to a Japanese (TEC) board after
the start, the ledger drops what the start recorded with Board Rev Unknown and that board
cannot answer: whether the data lines are held high (its pull-up pack holds them), the ROM's
place, and the gap at `3000`, where its ROM socket D answers. Set back to a US board, they
return when the tests run again. Setting Lowercase Mod drops video bit 6 in the same way. The
log says how many went.

**With an Expansion Interface** the ledger follows [Target](#target). Its parts have `ei.`
in front: `ei.Z13`. They are the parts of its Rev D board: on another revision go by the part
type shown, not the number.

- "EI alone": the parts are the interface's, whatever Board Rev is set to.
- "Model I + EI" on a Rev G: the parts of both boards, in one ledger.
- "Model I + EI" on a Rev D or E: no part is named. There is no table of those boards
  together, and the Rev D/E table alone would judge the interface's memory as the board's.

[EI Check](#ei-check) is the test that asks about most of the interface's parts. The four
ledgers - a Rev G, a Rev G with an interface, an interface alone, a Rev D or E - are four
tables, each worked out for exactly those boards on the cable. So say what is there before
you read it: a table for one set of boards judges another set wrongly.

| State | What it means |
| --- | --- |
| Suspect | A fault of this part explains something that failed, and nothing that passed rules it out |
| Undecided | It failed together with a suspect and cannot be judged until that is mended. A data line held low makes every chip on that line fail: the ledger suspects what can hold the line - a driver, the connector, a chip whose input on the line is shorted inside it - and leaves the chips that only failed with it undecided |
| Not tested, partly tested | Faults of it that a test would see have not been asked about yet. A CMOS chip - 74C00, 74C04, 4049, 4518 - is never more than partly tested where a test reaches its inputs: an open input of it floats and may read right, so no test rules that out |
| Tested good | Every fault of it that a test would see is ruled out |
| Seen working | Out of the tests' reach, and the machine ran its ROM, which it cannot do without them: the Z80, its crystal and clock divider, the gates around it. Not tested - seen |
| By eye | Out of the tests' reach, and you found the picture right on Video > Test Screens: the video counters and sync, the character generator, the shift registers, the mixer. Your judgement, not a test |
| Out of reach | Nothing the harness does passes through it, and nothing else has been seen of it: the power supply, the cassette input, and the two groups above until there is something to go by |

How it decides is not a judgement. A model of the board, made from its schematic, was given
every fault it can hold - each pin of each chip held low, held high or open, each input
shorted inside its chip, each chip missing, each pull-up resistor open - and every test was
run against each. A pull-up whose open no test sees is not in the ledger: most of them hold
an input that reads high anyway. A test that passes clears a part of exactly
the faults that would have made it fail, and of no other;
[reference/parts-coverage.md](reference/parts-coverage.md) lists them part by part.

The first page is what the ledger concludes: how many parts are in each state, the suspects,
what failed, the test worth running next and the buttons. On the 160 x 128 and 128x64 panels
the counts come after the test worth running next, and leave out the states no part is in but
Suspect: the suspects and NEXT are on the first pages there. **PICTURE LOOKS WRONG** follows
where you answered Looks wrong on [Test Screens](#video): the video chain's parts, to look at
once another monitor shows the same picture. **LINES THAT FOLLOW EACH OTHER**
follows where the last Bus Check found lines bridged, the first two pairs by their lines and
`+N` for the others: a bridge on the connector or the board is no part of the ledger, which
suspects the chips on those lines for what fails through it. Look at the bridge first. It is
not judged and stops no test. "Memory above 16K, Target says no interface." follows where
HW Detection found more than 16K with Target Model I or not set: the table is the main
board's alone, and judges an interface's memory as the board's (see [Target](#target)).
**DOWN** shows every part, state by state; any button leads back.

**UP** shows the board map, on the colour panels: the board as it is laid out, green on
black, each part where it sits on the board and coloured by its state. The main board and
the keyboard on a Rev G, the interface's board with an Expansion Interface. A Rev D or E has
no map: its ledger names the parts, and UP does nothing there. LEFT and RIGHT
change board, MENU leads back to the ledger. The parts are drawn from RetroStack's KiCad
projects of the Rev G, the ALPS keyboard and the interface's Rev D board: on another
revision a part may sit elsewhere. The legend under the board names the states as the
ledger's first page does, in as many lines as the panel's width needs - four on a 160x128
panel - and the last line names the suspects that fit, with `+N` for the others.

The states of one colour differ in shape as well, so that they can be told apart without
telling orange, yellow and green apart. A part smaller than 4 pixels either way shows the
colour alone: filled, or the outline.

| On the map | State |
| --- | --- |
| Red, framed white, with its number | Suspect |
| Orange, crossed from its top left by a dark line | Undecided |
| Yellow outline, the lower half filled | Partly tested |
| Yellow outline | Not tested |
| Green | Tested good |
| Green outline with a dot in the middle | Seen working, by eye |
| Grey | Out of reach |

The board's first nine suspects, in the order of their references, are numbered 1 to 9:
the digit stands in the part where it fits (7 by 9 pixels), and the last line names them
with the same numbers, `Suspects: 1 Z19 2 Z33 3 Z34 4 Z68`. Where no digit fits - on a
160x128 panel - the line names them without numbers.

On the map **SELECT** shows the board's link as a QR code: scanned with a phone, it opens
the board on RetroStack's site with every part coloured the same way, beside its schematic.
Any button leads back to the map. Beside the code, or under it, are the board's name and
the site, as far as the panel has room: on a 240x240 panel only "Any button: back" under the
main board's code. The link holds the parts and their states and nothing else. The 128x64 panels have no map: the board would be 13 pixels tall, and the parts'
states, told apart by colour, could not be. The serial log has each board's link, as the
ledger's last `Ledger: map` lines, on every panel - the Diagnosis screen's ledger and the one
in About's report alike - except on a Rev D or E, which has no map.

The suspects come first, the most telling at the top, each with what it explains: `Z19
4116: DRAM 4000 bit 3`. A `~` after a line means that this part explains only some of what
failed: there is more than one fault. `+N` after a failure means N more that the part
explains: `D3 held LOW +7`. Often several parts are named for one failure. They
are the ones no test can tell apart - for one bit of the DRAM wrong after the start, the
chip of that bit, the two ROMs and a data buffer, which all sit on the same line.

**NEXT** names the test that would tell the suspects apart, or that asks about the most
parts nothing has asked about; RIGHT opens it, and leaving that test leads back here. In the
example it is ROM Detection: with the ROMs reading as they should, the chip is the one suspect
left. When the ledger has nothing left to ask - or asks for a test you have run already, as
ROM Detection is on ROMs it does not know - NEXT offers the DRAM and VRAM tests in its
place, which go through every cell where hardware detection tries a few, and EI RAM where
there is an Expansion Interface; once they have run, "NEXT: nothing is left to ask." There
is one NEXT line, and RIGHT opens what it names.

**RUN ALL** (1.8.0). Where no swap is offered, **SELECT** runs the tests one after the
other without a press, in the order NEXT names them: the page says "SELECT: run all
tests.", the footer `SEL:All` where it has the room. Diagnosis opens the test NEXT names,
as RIGHT does; once that test has its verdict, its page counts down five seconds - the bar
fills, the footer says `Hold M:Stop` (on the 128x64 panels the title, and "Next screen in
5 s") - and leads back here, which opens the next. A RAM test starts by itself there, and
only there: from its menu nothing is written before your RIGHT. A page of results that
fills the panel turns after its time as well as at a button, so that the run goes on with
nobody there. Any other button on a test's page comes back here at once, and the run goes
on. A Bus Check it opens - on a ledger with nothing recorded - waits its five seconds for
RESET, as at the start, and nobody pressing it is INCONCLUSIVE, as there.

**Run all needs TESTMod Yes.** Each test takes the bus, and on a Model I without the
[TESTMod](#testmod) fix any takeover can go wrong: a run of many of them with nobody there
is a gamble the fix is for. With No or Unknown, SELECT says "Run all needs TESTMod Yes, in
the main menu." and opens nothing; the log says `RunAll: refused, TESTMod is not Yes`. RIGHT
still opens one test at a time.

It stops with a last line on the page, "Run all stopped at DRAM Tests (fail).", and in the
log `RunAll: stopped at DRAM Tests (fail)`, where:

| Word | It stopped |
| --- | --- |
| fail | at the first test that FAILs: you see it before anything else runs |
| menu | at MENU: pressed on a test's page, its countdown too, or held to stop a RAM test. The test named is the one MENU stopped, or the next |
| operator | before the Keyboard tester or EI Writes, which need you |
| held | before a test that would drive a line the last Bus Check found held: the question RIGHT asks is on the page, and a run never gives the second press. RIGHT twice goes ahead |
| again | before a test it has run already: one that was INCONCLUSIVE, or could not take the bus, and that NEXT names again |

Where NEXT has nothing left to ask, "Run all: done." (`RunAll: done`). From there RIGHT
opens one test at a time, and SELECT runs again.

What each test finds is kept as its verdict lands, and the run with it. **After a reset in
the middle of a run** - a crash, the Mega's button, a terminal opening the port - the first
visit to Diagnosis asks, before the stored results: "A run of all tests was cut short:
RIGHT continues, LEFT forgets it." RIGHT keeps the results stored with it, as RIGHT on
their own question does, and goes on - still only with TESTMod Yes - from the test NEXT
names then: the one the reset cut short, which has no verdict, first. LEFT forgets the run
and nothing else: the stored results are asked about next, as after any reset. MENU leaves
both for the next visit. A run that was done or stopped is not offered. The report says
where a run is: `Report: runAll=running testMod=Yes` - `idle`, `running`, `done`, or
`stopped-` and the word above.

The two tests that need you - the [keyboard](#keyboard), every key pressed, and
[EI Writes](#ei-writes), which writes to the interface once you agree - are named only where
no other test would decide anything, and after those RAM tests. A swap is offered beside
them, not after them.

**SWAP.** When the suspects are several and no test is left that would tell them apart -
NEXT names a RAM test, nothing, or one of the two that need you - the ledger offers the
repairer's next step, as its last line: `SELECT: swap Z19 with Z18 (4116)`. It is the first suspect that has
a part of its own type on the same board that is tested good, the nearest in number. ROMs
and the character generator are never offered: the same type, other contents. Nor are the
straps.

1. SELECT opens the page for it: which two chips, and what to do. Nothing has happened yet;
   MENU goes back. (Where the first page runs over the panel - on the small ones - read it
   to its end first: while a page waits for a button, SELECT only turns it.)
2. Switch the Model I off - and the Expansion Interface, for a part of it - and swap the two
   chips, if both sit in sockets. Mind the notch. Switch on again. **Leave the harness on**:
   it holds what failed before. Should it restart - a serial terminal opened now, if none
   was open - Diagnosis offers it back: RIGHT, and the swap goes on (1.8.0).
3. RIGHT says "they are swapped". What was recorded is then forgotten - it was found about
   another arrangement of chips - and the ledger leads you through the tests that had run:
   `Run again: Bus Check (RIGHT)`, then the next. Each test leads back to the ledger when you
   leave it. A RAM test that had found something has to be run again as the whole suite:
   one algorithm from its Single menu adds what it finds, and the ledger goes on waiting.
4. When all have run, the top of the ledger says what the swap has shown:

| It says | What it means | What to do |
| --- | --- | --- |
| Now at Z18: it went with the chip | Something else fails than before, and the socket the suspect's chip went into explains it | That chip is the faulty one. Replace it, then clear the ledger (LEFT) |
| Still at Z19, with another chip | Exactly what failed before fails again | The chip that left the socket is good. Left are the socket, its solder and traces - and the other suspects. The next one is offered |
| Nothing fails now | What failed before has passed | A bad contact that pulling the chip has cured, or a fault of the chip that its new place does not use. Clear the ledger (LEFT), swap back, run the tests: if it fails again, it is the chip |
| Something else fails now | Other things fail, and the partner's socket does not explain them | Something else changed with the swap. Are both chips seated, no pin bent? Then clear the ledger (LEFT) |

After "it went with the chip", **CLEARED BY THE SWAP** names the suspects that did not move
and explain only what now fails and passed before the swap - in the example the two ROMs and
the data buffer, on bit 2's line as on bit 3's: a fault of theirs would have failed it then
too. They are no longer listed as suspects; the counts, the parts' page and the map still
show them so, as the tables have them.

What a swap cannot do:

- **It assumes one fault at a time**, and that the partner's chip is good in every part of
  it. "Tested good" was said of the chip in its old place, which may use fewer of its
  gates than the new one.
- **It knows no sockets.** On an original board most chips are soldered. Then the suspects
  are as far as the harness goes.
- **After a reset or a power cycle of the harness it comes back only through Diagnosis's
  question** - RIGHT keeps the stored results, the swap with them (1.8.0) - and clearing the
  ledger, another Target or another Board Rev forget it.

Two headings appear only when there is something under them. *Failed, and no part explains
it*: no single fault of the model fits. *Comes and goes*: the same question has passed once
and failed once, and a pass like that clears nothing. A bit of memory that HW Detection's few
cells passed and a RAM suite then failed is not one of them: the suite found one bad cell,
and the bit counts as failed.

**Seen working** needs the machine to have been running when the harness met it. Two signs
count, and only these, because lines that move prove nothing - a crashed CPU moves them
too:

- the ROM's prompt on the Model I's screen, read by HW Detection before it writes anything:
  `MEMORY SIZE?` or `MEM SIZE?`, or `READY` with `>` on the line below;
- the ROM's keyboard scan, heard by Target and by Bus Check before either takes the bus: reads
  of the keyboard rows, one at a time, and no read anywhere else in the keyboard's range.

So switch the Model I on and let it reach its prompt before you start the harness. No prompt
and no scan is no evidence. It is not held against any part.

What "tested good" does not say:

- **Nothing about speed.** The harness runs the bus far slower than the Z80 does. A chip
  that is too slow, or that fails when warm, passes.
- **Nothing about faults the model does not hold.** Stuck, open and missing are in it. A
  weak output, a noisy line and two lines shorted to each other on the board are not.
- **Nothing measured.** No Model I has been compared with the model yet.

LEFT clears the ledger: everything that was recorded, and the results beside the main menu's
rows with it, for another machine or after a repair, when the old findings are no longer true.
It asks first, on a page of its own - RIGHT clears, MENU keeps - since LEFT also turns the
ledger's pages and one press too many would forget what exists nowhere else. Run Bus Check and
HW Detection again then. The ledger is
also part of the report that About sends to the serial port.

## DRAM

- **DRAM Size** - the size the tests and the viewer use: 4, 8, 16, 32 or 48 KB. RIGHT steps
  up through them and LEFT down. A size marked `*` is one that was detected and is not a
  standard size; `not set` is none yet - the start's checks were skipped, or could not take
  the bus. Above 16 KB the memory is in the Expansion Interface. Until you set it here,
  each run of HW Detection sets it; once you have, detection leaves it, and DRAM Tests warns
  when it is more or less than what was detected.
- **DRAM Viewer** - the memory from `4000` as hex and characters. `UP` and `DN` turn the
  pages; `SEL` jumps to the next 1 KB and `LT` to the one before, round the range - from the
  first KB `LT` goes to the last - where a 128x64 panel shows 16 bytes a page (the footer
  says `SEL:+1KB` from 320 pixels wide). **`RT` sends the whole range to the serial port** as
  text, with the LED blue and the progress bar moving on 1 KB at a time - 48 KB take about
  fifteen seconds. On a 128x64 panel a line is four bytes and their characters, its address
  without a colon: `4000 52 45 41 44 READ`.
- **DRAM Tests** - the test suite, below.
- **DRAM Single** - one algorithm of the suite on its own. Pick it from the list; the rest
  is as for the suite. Its result does not replace the one shown beside "DRAM Tests". Some
  algorithms write one value and read it back, which memory that is not there passes; when
  the algorithm found nothing, each bank is then asked whether every bit keeps two values,
  and a bit that does not fails the run ("memory that keeps no two values").

### The RAM test suite

Nineteen passes of twelve algorithms, each looking for a different kind of fault: bits that
are stuck, cells that disturb their neighbours, address lines that select the wrong cell,
data that does not last a second.

**What it does to the Model I:** it overwrites the whole range, many times. DRAM refresh
keeps running, so memory outside the range is not lost by the test itself - but the machine
has been stopped mid-program and will not go on sensibly.

1. The first page says what will be tested and which ICs hold which bit. **Nothing is
   written until you press RIGHT** - except in a run of all tests from Diagnosis, which you
   started with SELECT, and which starts it by itself ([Diagnosis](#diagnosis), "Run all").
   MENU goes back with the memory untouched.
2. While it runs, each pass is one line: its name, a dot for each stage, and PASS or FAIL
   with the number of wrong reads. **Hold MENU to stop**; a stopped run has no verdict, and
   shows and logs what its passes counted until then, chip by chip.

   **`SEL` in place of RIGHT soaks**: the whole suite runs again and again, each run a lap,
   until you hold MENU - for a chip that fails only once it is warm, or now and then. The
   laps that ran to their end give the verdict and go to Diagnosis; the one MENU stops is
   dropped, and the log sums what it found (`SOAK lap 3 dropped`). A failure in any lap
   fails the soak. A soak stopped in its first lap has no lap that ran to its end: it ends
   as a stopped run, with no verdict and its counts kept chip by chip. The log has `soak=Yes`
   on its `START` line, each failing lap with its minute, a line every ten minutes, and at
   the end the laps, the failing laps and the first and last failing minute (`SOAK laps=`).
   The screen says the same without a terminal: each lap begins with a line, `Lap 3` or `Lap
   3, 1 failing`, and the summary has a line under the range, `Soak: 37 laps, 2 failing
   (minutes 14-52)`. Its bit counts and wrong reads add up all the laps that counted.
3. The summary, which RIGHT shows again from the top:

```text
=== RESULT: FAIL ===
4000-7FFF, 19 passes
Bit 0 (Z17): 0
Bit 1 (Z16): 0
Bit 2 (Z18): 0
Bit 3 (Z19): 412
...
Wrong reads: 412
First: 4A31 exp 0xFF wrong bits 0x08
Failed passes: 17 of 19
```

How to read it:

- **Each bit of a byte is its own chip.** The number beside a bit is how often that bit read
  wrong, and the name in parentheses is the IC that holds it. One bit with a count and
  seven with zero points at that chip.
- With more than 16 KB there is a block per bank: "Main board" and two for the Expansion
  Interface, each with its own chips. Bit 3 of the first bank and bit 3 of the second are
  different chips on different boards. With Target set to "Model I", which has no
  interface, the banks above 16K are "Above 16K" and name no chip: some main boards carry
  48K themselves, and their chips are not known here.
- **Every bit with errors** is not eight bad chips. It is what they share: the Model I off
  or the connector loose, an address line, `RAS*`, `CAS*`, `MUX`. The summary says so.
- "Wrong reads" counts every read that came back wrong. A bad cell is read by most of the
  passes, so it is not a number of bad cells.
- "First" is where the first wrong read was, what was expected, and which bits differed.
- "Failed passes": a chip that is dead fails every pass; one that is marginal fails some.
  The passes are named when it is not all of them.
- **INCONCLUSIVE with "The ROM read differently than before"**: the harness checks the
  start of the ROM before and after the passes. Where it does not read the same as at
  earlier takeovers before the passes, the harness gives the bus back and takes it again,
  up to twice, before it writes anything (`Bus: canary retry 1` in the log), and goes on
  when a takeover reads as the one before it. If none does, or the start of the ROM reads
  differently after the passes, the bus was not reliable and the counts say nothing about
  the chips. Run it again; if that repeats, run Bus Check.
- If you have set more memory than was detected, the first page warns that errors above the
  detected size are to be expected. Where detection itself counted in the 16K bank a fault
  ended its scan in, the page names the fault instead ("Detection found a fault at 8000"):
  the errors there are that fault.

## ROM

- **ROM Detection** - the checksum of each of the four ROM areas with its address range,
  and the ROM set if the checksums are known. While it holds the bus it says "Reading
  ROMs..."; then come the result, the set and what it means, and the four checksums:
  - a name: the ROMs read correctly and are that set (PASS);
  - "no ROM answers": every address reads the same value - is the Model I on? (FAIL);
  - "not recognised": the ROMs answer, but their checksums are not in the table. That is a
    version the table lacks as easily as a bad chip (INCONCLUSIVE). Run it again: if the
    checksums are the same both times, they are what your ROMs are.

  Afterwards **`SEL`** asks whether the ROM ignores writes: one byte written at `0000`,
  `1000` and `2000`, each the inverse of what is there, and read back. "ignored" is what a
  ROM does, and an empty socket; "kept, memory answers" means something that keeps bytes
  answers in the ROM's place, and what it held is put back. Shown, not judged. It writes, so
  it waits for you; the board models show no fight on the bus for such a write on any
  revision. It is offered once a run has taken the bus (`SEL:Writes` in the footer); where
  the bus is not available for it, it says so and the run's result stands.
- **ROM Viewer** - `0000-33FF` as hex and characters, with the DRAM Viewer's
  buttons; `RT` sends it to the serial port.
- **ROM Dump** - sends the four areas to the serial port one after the other, each with its
  checksum, for comparison with a known image. It starts when you open it, with the LED
  blue while it sends; hold MENU to stop. The screen shows each area's range and checksum,
  `ROM A 0000-0FFF... 0xAE5D`; on a 128x64 panel the area's letter and its checksum,
  `ROM A... AE5D`.

## Cassette

Needs the Model I's cassette cable connected to the shield.

- **Cass. Tests** - experimental, and its screen says so before the run and after it. Eleven
  steps over the relay, the three voltage levels of the
  output and the input, through the cassette cable with no recorder on it, plugged into the
  Model I's own socket: an Expansion Interface's cassette sockets go through its relay,
  which the harness does not switch. **RIGHT starts it** (`RT:Start`); hold MENU to stop it.
  Each step says PASS, FAIL, NO ANSWER or "DONE (no check)" and what it measured. The
  result comes first, then under a FAIL each step that did not pass, by name - "Output
  levels: FAIL". Its limits come from the circuit diagrams and have not been confirmed on
  machines: do not change a part on its word alone. With no cable connected the result is
  INCONCLUSIVE. The result stays beside
  the row, and in the report as `cassette=`. The two steps without a check log the input
  flip-flop after each pulse rate and each level, a `1` where it was set.
- **Song Player** - eight tunes to choose from, each played on the Model I's cassette
  output. It shows how far it is; hold MENU to stop - on a panel without a footer the title
  says `Hold M:Stop` while it plays. **DRAM is not refreshed while a tune plays**: the
  machine's memory is lost, and after the first tune of a visit a notice says "Power-cycle
  Model I".
- **Motor Relay** - switches the cassette motor relay, which you can hear click. It is
  switched off again when you leave the menu. Where the bus is not available then, it stays
  on: the log says `Cassette: motor relay left On, bus not available`, and the row shows On
  when you come back.

## Video

- **Screen Mirror** - shows the Model I's screen on the harness. It takes the bus twice a
  second to read the video RAM, which a running program does not always survive. **`SEL`
  holds the picture**, and while it is held the bus is left alone. On a display smaller
  than the Model I's screen the direction buttons move the view and two bars show which
  part is in view. The button marked `Font` in the bottom line switches the font the mirror
  draws with. When the bus is refused, the title says `Mirror: Stale` over the last picture
  read, or the area says why where none was; the mirror reads again as soon as `TEST*`
  lets go, and where `TEST*` does not go LOW it tries ever less often, up to every 8
  seconds - `SEL` twice tries at once.
- **VRAM Viewer** - the video RAM, `3C00-3FFF`, as hex and characters, with the
  DRAM Viewer's buttons (one KB: `SEL` and `LT` go to its start); `RT` sends it to the serial
  port.
- **VRAM Tests**, **VRAM Single** - the RAM test suite on the video RAM. The Model I's
  screen flickers while it runs. On a US board without the lower-case modification
  **bit 6 is "n/a (not tested)"**: such a board has no chip for it. If your machine has the
  modification and the line still says n/a, set Lowercase Mod below.
- **Char Mode** - 64 or 32 characters to the line. The value is read back from the machine:
  `?` until it could be, and `No bus` until the next press where the menu could not take
  the bus as it opened.
- **Char Gen** - character generator A or B, on machines that have two. It cannot be read
  back: the value is what the harness wrote last, `Not set` before it has written one.
- **Lowercase Mod** - whether the machine has the lower-case modification. HW Detection
  sets it; this is for when it could not. The parts ledger has no place for the chip it adds:
  its bit (video bit 6) is tested by VRAM Tests and left out of the ledger - and what the
  ledger had of that bit goes when you set it.
- **Test Screens** - fills the Model I's screen with a pattern: all characters, a frame,
  white, black, all `@`, all the first character (code 0). The harness says what the
  monitor should show; you compare. This is the only way to check the character generator
  and the video output, which the harness cannot read. On a US board All 1st Char looks
  like All @ ("Same as All @"): its video RAM keeps seven bits and makes bit 6 from bits 5
  and 7, so code 0 reads back as `@` - the picture checks that bit 6 is made - and with the
  lower-case modification the 0 is kept and drawn as `@` all the same. A Japanese board
  keeps all eight bits and shows its own character generator's glyph 0 ("Cells: glyph
  0x00").
  The last two rows, **Looks right** and **Looks wrong**, take your answer, with a pattern
  on the monitor; `<` marks the one given, also when you come back, and selecting it again
  changes nothing. Looks right is the one piece of evidence there is for the video chain -
  counters, sync, character generator, mixer - and puts its parts into the parts ledger as
  *by eye* ([Diagnosis](#diagnosis)). Looks wrong takes that back, and Diagnosis then lists
  the same parts under "PICTURE LOOKS WRONG" as the ones to look at - after the monitor: try
  another one first, as a monitor can be the fault (`Ledger: picture wrong, look at ...` in
  the log). Clearing the ledger forgets the answer. Looks right is taken only once All
  Characters and Frame have been on the monitor since you opened this menu: a blank screen
  shows nothing of the character generator. With Char Mode at 32 the Model I shows every
  second cell, so All Characters then writes each code to two cells in a row: "256 codes, 2
  times", every one of them on the monitor.

## Keyboard

Shows every key of the Model I's keyboard and marks the ones you press. It holds the bus
while it is open.

- A key is highlighted while it is down and stays marked once it has been pressed. The
  count ("37 of 52 keys") shows how far you are; a 128x64 panel has no room for it, and its
  progress bar shows it.
- **Keys that are down when the screen opens** are marked as stuck: a key that you are not
  holding and that reads as pressed is a fault.
- `UP/DN` switches between the layout of the keyboard and its matrix of rows and columns.
  In the matrix, a whole row or column that does not respond points at its address or data
  line: the rows are named `A0`-`A7` and the columns `D0`-`D7`, as the Done page names them.
- `RT` clears the progress; it asks you to press it twice: the first press shows "RT again:
  reset" on every panel - on one without a footer over the keys - and the second within
  three seconds clears it.
- **`SEL` opens the Done page**: the rows and columns of the matrix none of whose keys went
  down. A row is an address line through a row driver (`kb.Z1`, `kb.Z2`), a column a data
  bit through a column buffer (`kb.Z3`, `kb.Z4`). A line that registered nothing is not a
  fault by that alone - its keys may not have been pressed - so `UP` and `DN` move over the
  lines and `SEL` ticks the ones **whose every key you pressed**. The keys are still read
  there: a key that goes down takes its row and column off the list, ticked or not. `RT`
  records: each row and column a key of which went down passes, each one ticked fails
  (`Keyboard: RESULT`, and the mark beside the row), and the parts ledger takes it in: a dead
  row or column names its driver or buffer, and the main-board parts on its way. Once a
  session; with no key pressed and nothing ticked nothing is recorded. `M` goes back to the
  keys. The page's footer says so (`M:Back SEL:Tick RT:Record`), and where the panel is wide
  enough a ticked line reads `[x] Row 3 (A3) dead`.
- **`Bus not reliable`** on the Done page: as the screen opened, the start of the ROM read
  differently than at earlier takeovers, and again after the bus was taken twice more (the
  ROM canary, as for the [RAM tests](#the-ram-test-suite)). The keys are still read, but
  what they show may be the bus's: `RT` records `INCONCLUSIVE`, and the parts ledger takes
  nothing (`Keyboard: not kept for the ledger (ROM canary)`). Leave and open the keyboard
  again; if it repeats, run Bus Check.
- The LED follows the keys, not the result: **green** for a moment when a key goes down for
  the first time, **white** while a key is down, **blue** while none is. The recorded result
  is the mark beside the row and the log's `Keyboard: RESULT`.
- **`LT` starts a hands-off watch** of 60 seconds, for a key that closes by itself now and
  then: take your hands off the keyboard. The title says `Keys: Watch`, where there is room a
  line under the keys says "Hands off: watching 60 s", and the progress bar shows the time.
  Each key that goes down meanwhile is logged (`Keyboard: WATCH key Q closed at 12 s`) and
  is **not** counted as pressed - not in the count, not on the Done page, not in the parts
  ledger. `LT` again ends it sooner; only `M` and `LT` act during it. At its end the log
  counts the keys (`Keyboard: watch 60 s, 1 keys closed by themselves`, a warning when any
  closed) and names them row by row (`Keyboard: closed by itself, row 2 (3804): Q`), and the
  title says `Watch: closed` or `Watch: none` until the view or the page changes. Not on a bus the ROM canary did not trust (`Bus not reliable` above). The footer
  shows `LT:Watch` on panels 320 pixels wide or more; `LT` works on every panel.
- When you leave, the serial log lists the keys that were not pressed, and the row or
  column they share if they share one.
- **Without the bus** - Target set to EI outward, `TEST*` held - no key is read. The title
  says `Keys: No bus`, and the screen says why under the keys or, where there is no room
  for it (the keys on a 128x64 panel, the matrix on 160 x 128 and 320 x 170), in their
  place.

## Advanced

Opening this menu hands the bus pins to these two tools; leaving it gives them back.

- **Oscilloscope** - the level of 36 bus lines over time, a page of them at a time. `UP/DN`
  turns the page; the title shows the page and whether the plot is held. It samples about
  fifty times a second, so it shows levels and slow changes, not the timing of bus cycles.
  Along the bottom is a **bar of soft keys**, as on an oscilloscope: `LT` and `RT` walk
  along it, `SEL` acts on the highlighted cell. Its cells:
  - **Hold** (Run while the plot is held), **Clear**, and **Log**, which **writes the bus to
    the serial log**: address, data, and the control lines that are LOW - and, on a second
    line, which of them the harness drives: `Scope: snapshot out addr=FFFF data=00
    ctrl=TEST*` while Signal Gen holds `TEST*` and walks the address.
  - Then the **Signal Generator's settings**, each with its value: `TEST*`, Walk (Walk all),
    Addr, AStep, Data, DStep and the nine lines. `TEST*` and Walk all change at a press. The others
    open a **pop-up** of their options, the one the setting is at marked `>`: `UP/DN` walks
    it, `SEL` chooses, `M`, `LT` or `RT` leave it unchanged. The plot stands still while a
    pop-up is open. A cell greyed out cannot be set now (it needs `TEST*`, or Walk all runs).
    So you can set the generator and watch the lines on the same screen.

  The bar holds 6 cells on a 480-pixel panel down to 1 on a 128-pixel one, with `<` or `>`
  where there are more. On the 128x64 panels and the 160x128 one, which have no footer, it is
  shown on demand: the first `LT`, `RT` or `SEL` only shows it over the bottom of the plot,
  and it goes 5 seconds after the last button press. On an interface's outward connector
  the bar offers Hold, Clear and Log only.
- **Signal Gen** - sets bus lines by hand: each control line floating, LOW or HIGH, and a
  pattern on the address and data bus. **This drives the Model I's bus directly.** With the
  test signal on, the CPU is off the bus and DRAM is not refreshed. It stays on when you go
  back to the Advanced menu or the oscilloscope: the LED is blue and the Signal Gen row says
  `LOW` for as long as it is, and leaving Advanced lets it go. Its settings are the ones the
  oscilloscope's bar shows; here RIGHT or SELECT on a row takes the next value, LEFT the one
  before - from Float back to Multi0, never through the patterns in between, each of which
  would be put on the bus. A row that cannot be set now is grey and says why: `TEST*?` where
  it needs `TEST*` first, `Walk` while Walk all sets it.
  - **Patterns:** Float, `0x0000`, `0x5555`, `0xAAAA`, `0xFFFF`, Count, and six walks:
    **Walk1** (one HIGH line from the lowest to the highest, then again), **Sweep1** (one HIGH
    line up to the highest and back down), **Multi1** (one line, then every second line,
    then 2, 3, ... lines together, each group slid along the bus), and **Walk0**, **Sweep0**,
    **Multi0** (the same with one LOW line among HIGH ones, which shows a line held HIGH).
  - **Addr Step** and **Data Step:** how long a moving bus stays on a value, 100 ms to
    60 s. They can be set before the pattern starts. A row shows the moving value -
    `Sweep1 0x0100` - while its bus steps once a second or slower; faster steps are for the
    oscilloscope, and the row names the pattern. On a 240-pixel panel the Addr row is cut
    to make room for that value.
  - **Walk all** asserts every line in turn, one at a time, the others idle, at the Addr Step
    rate: A0-A15, D0-D7, then `RAS*`, `CAS*`, `MUX`, `RD*`, `IN*`, `WAIT*` and `INT*`. At
    100 ms a lap of 31 lines takes about 3 seconds - on the oscilloscope a staircase across
    the traces. `WR*` and `OUT*` are never asserted, and the data bus floats while the
    control lines take their turn, so that nothing drives against the Model I. Starting it
    sets every other setting to Float, and stopping it floats everything. On a Rev A (set
    in Board Rev, or recognised by the Bus Check) it leaves `RAS*`, `CAS*` and `MUX` to the
    board.

  It asks you to press again before a combination that makes two outputs drive against each
  other or that asserts a write strobe. On a Rev A (set in Board Rev, or recognised by the
  Bus Check) that includes `RAS*` or `CAS*` LOW and `MUX` HIGH: the board keeps them HIGH
  and LOW, and the other level drives against its buffer for as long as it is set ("Again:
  Rev A drives"). Its own level, and Float, are set at once. Two address ranges are kept off the bus: the floppy
  controller's registers while `WR*` is asserted, and the keyboard's addresses
  (`3800`-`3BFF`) while `RAS*` is asserted and the data bus is driven, because the keyboard
  answers there to `RAS*` alone. The address counter steps over them, a walk leaves out the
  value that would land there, and the serial log says so. `INT*` and `WAIT*` are the
  exception to HIGH: they are shared lines with pull-ups, pulled low by the Expansion
  Interface's open collectors, so the harness asserts them by driving LOW and never drives
  them HIGH. Their HIGH lets the pin go with its own pull-up on - the level a released line
  has - and an interface that pulls the line still wins. It is a tool for someone who knows
  what each line does.

## Exp Interface

For an Expansion Interface: with a Model I on its cable, or alone. Alone, the harness's
cable goes onto the interface's bus connector (`J2`), where the Model I's cable would go, and
[Target](#target) is set to "EI alone". **Never its outward connector (`J3`)**, where the
interface drives the bus itself.

The interface has a power supply of its own, and it has to be on. Before the cable goes
onto an interface for the first time, check with a meter that the signals arrive where they
should: pin 1 `RAS*`, pin 23 `TEST*`, ground on pins 8, 29 and 37.

### EI Check

About two seconds, most of it the clock's count; the progress bar moves on after the clock,
after the status registers and at the end. It reads the interface's registers at
`37E0`-`37FF` and **writes nothing
there** ([EI Writes](#ei-writes) does, once you agree): no drive is selected, nothing goes to a printer, the floppy controller gets no
command. Reading answers the clock's interrupt, which nobody else counts while the harness
holds the bus. In each bank of RAM that answers, fifteen cells are written and put back; in
each bank one cell is written in two orders and put back, and with a Model I one cell at
`4000` and one at `8000` (below).

**With `WR*` held LOW it does not run**, nor does [EI Writes](#ei-writes), at any press: the
interface makes its write strobes from the address and `WR*`, so every read there would be a
write. The screen says "WR* is held LOW" - found by the last [Bus Check](#bus-check), or read
back LOW once the harness holds the bus. Find what holds the line, then run the bus check
again. [Target](#target) does not ask about the interface's clock then either.

Only what an empty cable cannot do is judged - a register that merely reads the right value
proves nothing on a bus where the harness's own pull-ups decide what an undriven line reads:

| On the screen | What is asked |
| --- | --- |
| Clock bit clears on a read, and is set within 30 ms | The interface's clock sets bit 7 of `37E0` every 25 ms; reading `37E0` clears it |
| The same at 37F0 | The register repeats there |
| Kept by 37E4, 37E8, 37EC | Reading the registers next to it must not clear it |
| Kept by 37C0 to 17E0 | Nor must reading eight addresses that differ from `37E0` in one line its select decodes (A5-A10, A12, A13): where one is not decoded, that read is a read of `37E0` |
| Kept by 3FE0, 77E0, B7E0 | Nor must reading three addresses that differ from `37E0` in one of the lines that are low there and decoded all the same (A11, A14, A15) |
| INT* low when it asks, let go by the read | The clock's request on the interrupt line |
| Asks *n* times a second | Counted for one second on `INT*`. 40 is right; 38 to 42 pass. "never": the clock does not run, or nothing drives the line. "INT* is held": something holds it low. Any other figure is a clock at another rate - a crystal that is not 4 MHz, a counter of another type. No stuck or open pin does that, and Diagnosis will name no part for it |
| RAM 8000, RAM C000 | PASS; FAIL with the chips of the bits that are wrong; or "nothing answers". No memory in a bank is not a fault: an interface has 32K, 16K or none. On an interface known to have the memory, "nothing answers" can also mean writes that do not reach the chips: the line under it says so |
| Writes kept | Under each bank, the interface's write path (the design's step 5, since 1.8.0): one cell written in the harness's usual order - `RAS*`, then `WR*` - and again with `WR*` low before `RAS*`, each read back. The interface makes its own `RAS*` and `CAS*` from the Model I's `RAS*` through a delay line, so on it the usual order may be a late write, which a board can lose. "both orders" is a working path (not shown on the 128x64 panels and the 160x128 one). "WR* first only": the chips keep only the early write - the harness's own writes, EI RAM's and these checks', do not reach them, and "nothing answers" above means that. "RAS* first only": the other way round. "Reads answer, writes do not.": neither order is kept, but a chip drives the cell's 0 bits - memory is there. Nothing is shown for a bank where nothing answers at all. Shown, not judged; the log has `EI: write path 8000 RAS-first=1 WR-first=1 readsAnswer=1` for each bank, a warning where it says more than PASS |
| Printer 37E8, Floppy 37EC, Requests 37E0 | What they read and which bits are driven. Shown, not judged. With no printer the top four bits read 1. At `37E0` bit 7 is the clock's request and bit 6 the floppy controller's; where `INT*` is held and bit 6 is set, the screen says the floppy controller asks |
| 100 reads, differ | `37E8` read a hundred times more (1.8.0), and how many of those reads differ from the first in value or in the bits driven: 0 for a steady buffer; more is one that comes and goes, or a printer that changed its status meanwhile. Shown, not judged; on the 128x64 panels and the 160x128 one only where one differs. The log: `EI: printer 37E8 read 100 times more, differ=0` |
| 37E1-37E3 as 37E0 | The interface decodes neither A0 nor A1 there, so a read of `37E1`, `37E2` or `37E3` answers as one of `37E0` does: the clock's bit set, and cleared by the read. "Yes" where all three do, "No" where one of them does not. Shown, not judged: no fault the tables hold makes them differ |
| RS-232 E8-EB | The RS-232 card in the interface, if one is fitted, read with IN cycles only: "no card" when nothing answers at `E8-EF`, "a card answers" when `E8` drives its five modem lines (`D7-D4`, `D0`), `EA` a status that is not zero and `EB` all eight lines while nothing answers at `EC-EF`, and "answers oddly" otherwise. Shown, not judged: the card is not in the ledger, and how fast a card answers an IN cycle has not been measured. The log has each port's value and driven lines. Where a card answers, the page and the log (`EI: RS-232 E8 CTS=1 DSR=0 CD=1 ...`) say what `E8` and `EA` read, bit by bit: `CTS`, `DSR`, `CD`, `RI` and `RXD` at `E8`; at `EA` data received (`DR`), transmit buffer empty (`TBE`), overrun (`OE`), framing error (`FE`) and parity error (`PE`) - `EA`'s bits by the Model I's published programming model, which the card's drawing does not settle |
| 4000, 8000 apart | With a Model I set as the target (1.8.0), where the interface's memory answers at `8000` and the Model I's keeps a marker at `4000`: `5A` written to `4000` and `A5` to `8000` at once, both read back and put back. "Yes": the interface does not take the Model I's range. "No": it does, or one of the two cells is at fault - the log has what each read, `EI: overlap 4000/8000 independent=1 read=5A/A5`. Shown, not judged; on the 128x64 panels and the 160x128 one only where it is "No". Without a Model I it is not asked |

When nothing answers at all, the interface is not there or has no power, and the screen
says so.

What it finds goes to [Diagnosis](#diagnosis) - unless Target says there is no Expansion
Interface: then it is shown and not kept, and the screen says so. The same holds for every
test: what HW Detection, ROM Detection and the DRAM and VRAM tests find is kept only when
Target has a Model I (or is not set), what EI Check and EI RAM find only when it has an
interface. The bus check is always kept.

### EI Writes

The checks that EI Check cannot make without writing to the interface's latches: the floppy
controller's registers, the drive select and its motor timer, and with a loopback plug the
printer port. About four seconds, most of it the motor timer, and at most about six, with
the progress bar filling with the time it takes and full at the end. **It writes to
`37E0`-`37EF`**,
and only what `M1TestHarness/EiWriteList.h` lists: one drive at a time at `37E0`, `00` at
`37E4`, Force Interrupt and no other command at `37EC`, the track and data registers, sector
numbers up to `1F` (a Radio Shack doubler takes the top bits for density, side and
precompensation), and the printer latch only with the plug. Never a mirror (`37E1`-`37E3`,
`37F0`-`37FF` and so on).

It asks first. The page says what will be written and what to do: **take any disks out of
the drives** - each drive is selected in turn, and its motor runs for about three seconds -
and **unplug a printer**: every write to `37E8` strobes it. SELECT says whether the loopback
plug is fitted (on the printer connector `J4`, pins 3-21, 5-23, 7-25 and 9-28: the four data
lines back onto the four status lines): a line under the page says `Plug fitted: Yes` or
`No`, and a RIGHT pressed before it asks again. RIGHT once asks, **RIGHT again within three
seconds starts** (`RT:Start`); MENU leaves with nothing written.

Then EI Check's clock check runs as the gate - an interface that does not answer is not
written to - and:

| On the screen | What is asked |
| --- | --- |
| Controller idle, not ready | With no drive selected and Force Interrupt sent, the controller's status drives all eight lines, says NOT READY and is not busy. Otherwise **its registers are not written at all**: what keeps a write that goes astray harmless is that no drive is selected, and the screen says so |
| Registers, bits 0-3 (Z50) and bits 4-7 (Z51) | The track, sector and data registers keep walking ones and zeros, each read checked as driven: a bit that fails names its half of the data path |
| Three registers apart | They hold three different values at once: `A0` and `A1` reach the controller |
| Idle after Force Interrupt | After the walk the controller is not busy |
| Writes there select no drive | Writes to the registers (and to `37E8`) with the low four bits set do not reach the drive select |
| Drive *n* selected: READY | Selecting each drive alone makes the controller ready, and clearing it undoes that: `Z47`, `Z46`, the motor timer `Z33` |
| 37E4 leaves the drive | A write to the cassette select does not reach the drive select |
| Printer port, through plug | With the plug, each bit written to `37E8` comes back on its status line (`D0` on `D7` ... `D3` on `D4`). "No loopback plug seen" when every read is `F0` |
| Motor timer holds 1.5 s, lets go within 5 s | The drive select stays for the motor timer's 2.97 s and no longer; the time is shown |

The result goes beside the row and to the log (`EI Writes: RESULT`), and to the parts
ledger where the target has an interface: what failed names its parts there. The printer's
four checks count only where the plug was fitted and seen.

### EI RAM

[The RAM test suite](#the-ram-test-suite) on the interface's own memory, `8000`-`FFFF`, with
a Model I on the cable or without one. DRAM > DRAM Tests starts at `4000`, where the main
board's memory is; with an interface alone nothing is there, and every pass would fail
before the interface's chips are reached.

Which of the two banks it tests is asked, not set. The introduction takes the bus for a
moment and looks where memory answers - two cells of each bank are written and put back -
and says so: `8000: memory answers`, `C000: nothing answers`. A bank that answers is tested.
Where neither answers both are, if you press RIGHT all the same: without memory every pass
fails.

The chips are named as in the DRAM tests: bit 0 to 7 are `Z16` down to `Z9` at `8000` and
`Z8` down to `Z1` at `C000`. The result goes to Diagnosis bit by bit.

### EI Single, EI Viewer

- **EI Single** - one algorithm of the suite on the same banks, as DRAM Single is for the main
  board's memory. Like it, it leaves no result beside the menu row.
- **EI Viewer** - the interface's memory from `8000` as hex and characters, as the DRAM
  Viewer shows the main board's, with its buttons; RIGHT dumps it to the serial port (`EI
  RAM: DUMP BEGIN`). A
  bank where nothing answers reads `FF`.

### Port Scan

Reads every port, `00` to `FF`, as EI Check reads `E8`-`EF` - two IN cycles each, with the
data lines pulled low and then high - in one takeover of about 55 ms, and lists the
ports where something drives a line: the port, what it reads with the pull-ups on, and which
lines are driven, `FF=7F/C0`. On a Model I alone that is `FF` (bit 7 the cassette input,
bit 6 the display's width); with an interface and its RS-232 card, `E8`, `EA` and `EB` as
well. Shown, not judged: how soon after `IN*` a board drives a port has not been measured
on a machine. The page and the log name the first fourteen ports, and count them all
(`Ports driven: 256` where a data line held drives every port); the log's `RESULT` is always
`INCONCLUSIVE`, and the scan leaves no mark beside the row.

**It writes nothing**, and of the ports of the Model I, the interface and the RS-232 card
only one changes anything when it is read: **`EB` takes the byte the card has received**,
which a program waiting for it would then not see. It runs with `WR*` held LOW, where EI
Check does not: an IN cycle's address is `0000`-`00FF`, never the latches at `37E0`-`37FF`,
and no port is written without `OUT*`. Where the ROM canary does not agree, the list is
shown with "the bus is not reliable right now", and the log's `RESULT` ends `, ROM canary`.

## About, Shield Test, Help

- **About** - version, build, library version, the display's driver (and its size where the
  line has room), settings, and memory: free now, and the least free since the start - the
  report's `minFree=`, which a question about memory needs. On 21 and 26 columns its lines
  take a short form, `Least free: 702B`. **`RT` sends a report to the serial port**: the
  same, how the firmware was built (`path=`, and the library's commit, `libraryId=`), what
  each test said when it last ran - `skipped` or `aborted` for a run without a verdict -
  whether the harness started without a reset (`startedWithoutReset=`, below), what you said
  of the TESTMod fix and where a run of all tests is (`runAll= testMod=`), what the
  session found out (the lines Bus Check found held and those it found following
  each other, the ROM set, the board revisions that fit what HW Detection saw, your answer on
  Test Screens) and how often the
  bus was taken since the start (`takeovers=`, with those refused and taken again), between
  `Report: BEGIN` and `Report: END`. Paste it into a bug report. The same report can be asked
  for from the serial terminal, `r` from any menu (below, "Serial commands").
- **Shield Test** - the harness's own buttons and LED. Each button shows while it is down
  and is counted once seen; the LED goes through red, green, blue, yellow, magenta, cyan and
  white. MENU is one of the buttons under test: press it twice to leave. Use it when you
  doubt the harness rather than the Model I. With a joystick it shows where the stick is,
  and counts what it has seen of it - its eight directions and its button, "Stick seen: 3 of
  9" - and the log names those not seen when you leave: `Shield: joystick seen=3 of 9, not
  seen: left down ...`, a warning until all nine are. Without one, "Joystick: none found at
  power-on", and the log says `Shield: joystick none at power-on`. On a panel 128 pixels high
  or lower it says the same in six short lines at most: `Stick: down-right +` is the stick
  held down-right with its button down.
- **Help** - one page: a QR code that opens this guide on a phone
  (`retrostack.github.io/h`, a short link to it), the link written out, and what the LED's
  colours say. On the 128x64 panels the page covers the title band and the colours are in
  short. Only MENU leaves it.

## The serial log

115200 baud, 8 data bits, no parity. Each line starts with a level and the area it comes
from. An excerpt from the simulated bench, firmware 1.8.0 (`dram-z19-output-stuck.scn`): a
Rev G with one DRAM output stuck low, the start's checks, and DRAM Single's Checkerboard
run on it. `...` stands for lines left out. The build, the free RAM and the times differ
from build to build; `unknown` is the library's commit where the build was not given it:

```text
[INFO] Boot: TRS-80 Model I Test Harness 1.8.0
[INFO] Boot: build 33a1345 (PlatformIO), library 2.2.1 unknown
...
[INFO] Boot: free RAM 4706 bytes
...
[INFO] Target: RESULT proposed=Model I
...
[INFO] Config: target not set -> Model I
...
[INFO] Diag: START from=boot target=Model I board=Unknown
...
[INFO] Ledger: bus check, 68 probes, 0 failed
[WARN] Diag: RESULT INCONCLUSIVE inconclusive=1 stuck=0 release=PASS reset=INCONCLUSIVE
...
[INFO] Detect: START from=boot target=Model I board=Unknown
...
[INFO] Bus: ROM canary learnt (hardware detection), C5C5
[INFO] Detect: lower-case mod not fitted (3C00: 00 read 40, 60 read 20)
[INFO] Detect: DRAM scan ended at 4000 (wrote A0/5F, read A0/57)
[INFO] Config: DRAM size 0KB -> 16KB
[WARN] Detect: DRAM at 4000 answers with bits 08 wrong - a chip or a data line, run the DRAM tests
[WARN] Ledger: hardware detection, 28 probes, 1 failed: DRAM 4000 bit 3
...
[WARN] Detect: inconclusive: lowerCaseProbe=PASS dramScan=INCONCLUSIVE canary=PASS
[WARN] Detect: RESULT INCONCLUSIVE board=Unknown lowerCase=No dramDetected=0KB dramSize=16KB assumed
...
[INFO] DRAM: START range=4000-7FFF tested=FF passes=2 board=Unknown soak=No
[DBUG] Model1: activateTestSignal(): taking the bus
[ERR ] DRAM: Checkerboard normal errors=8192 first=4001 exp=AA bits=08
[ERR ] DRAM: Checkerboard inverted errors=8192 first=4000 exp=AA bits=08
[DBUG] Model1: deactivateTestSignal(): bus released
[ERR ] DRAM: Main board bit 3 (Z19) errors=16384
[WARN] Ledger: DRAM test, 1 probes, 1 failed: DRAM 4000 bit 3
[ERR ] DRAM: RESULT FAIL errors=16384 first=4001 exp=AA bits=08 failedPasses=2 ms=6095
```

- The first lines after power-on say what the firmware is. Include them in a report. A
  warning after them, `Boot: started without a reset` (`, the bus was held` where a test held
  it), means the firmware ran away and started again by itself, not by power-on, the Mega's
  RESET or the serial port: a fault of the firmware. Report it with the lines before it,
  which show what it was doing; the report says `startedWithoutReset=Yes` until the next
  reset.
- Every test writes `START` and exactly one `RESULT` line; a run that cannot begin - a
  setting missing, say - writes only `RESULT SKIPPED`. Searching a captured log for
  `RESULT` lists every verdict. The keyboard test writes its `START` when it opens and its
  `RESULT` only when its Done page records (`RT` there); left without recording, it has
  none. Shield Test writes which buttons it saw, `Shield: buttons seen=6 of 6`, and no
  verdict: it tests the harness, not the Model I.
- `[ERR ]` is a fault found or something the harness could not do, `[WARN]` something not
  to miss - an inconclusive result, an assumed value - and `[INFO]` the run of things.
  `[DBUG]` lines are detail: the TRS-80 Model I library's own - each time it takes and
  releases the bus, each menu row chosen - and four of the harness's: the DRAM menu
  opened, a key let go in the keyboard test, a page of the oscilloscope turned, a page of
  a memory viewer shown. Keep them
  in a report; they can be skipped when reading.
- Two warnings of the TRS-80 Model I library are normal, not findings. `Model1: begin():
  timer 2 runs memory refresh; ...` comes each time the library starts: at power-on, and
  after Bus Check and Signal Gen, which drive the pins themselves. `Model1:
  activateTestSignal(): DETECT_5V (pin 17) reads low, so the Model I appears to be off,
  ...; TEST* is activated anyway` comes at the first takeover after each start on a Rev G
  or a Japanese board, whose connector has ground on pin 39 where Rev A, D and E have
  +5 V. On a Rev A, D or E it means what it says: the Model I looks switched off.
- A dump is the lines between `DUMP BEGIN` and `DUMP END`: an address and sixteen bytes
  each, without a level in front, so that a program can read them back.
  `scripts/dump/dump2bin.py` does: it checks each dump's addresses, its byte count and its
  checksum - a line garbled or lost in the capture fails one of them - writes the bytes to a
  `.bin` file, and with `--compare` holds them against a known image, naming a data line
  that never changes or an address line whose flip explains every difference.
- The parts ledger is the lines between `Ledger: BEGIN` and `Ledger: END`: the Diagnosis
  screen in words - its suspects, `next` (the test that would decide most) and, where none
  does, `then` (the suite the screen offers). The `Ledger: evidence` lines after `BEGIN` are
  what it is computed from.
  With them a ledger that blames the wrong chip can be computed again on a PC
  (`scripts/diagnosis/replay.cpp`): keep them in a report.

**Serial commands.** The harness also reads what is typed in the terminal, a character at a
time (1.8.0). `r` writes the report, as About's `RT` does, while a menu is shown and no test
holds the bus; elsewhere - a test, a viewer, the keyboard test, or a menu with Signal Gen's
`TEST*` left LOW - it answers `Serial: busy, r answers in a menu with the bus released`. `?`
lists the commands. Anything else is passed over, as are characters typed while an answer is
being written. Nothing typed takes the bus, drives a line or changes a setting.

The format is described in [conventions.md](conventions.md), section 3.

### Capturing the serial log

A support request rests on the log, so save it to a file rather than copy it out of a
window: a dump, the ledger's evidence lines and its map lines are long, and a line that is
cut or wrapped can no longer be read back. Start the capture before the harness starts and
keep it running until the report is written. Opening the port normally restarts the Mega
([Before you start](#before-you-start)): do not close and open it while a test runs - the
restart stops the test where it is. If that happens anyway, Diagnosis offers back what the
tests had found (1.8.0). The port runs at 115200 baud, 8 data bits, no parity.

- **PlatformIO:** `pio device monitor -b 115200 -f log2file`, in the repository's folder.
  It prints where it writes the file (`logs/` there, with PlatformIO 6).
- **macOS and Linux:** `screen -L <port> 115200` writes `screenlog.0` in the current
  folder; Ctrl-A, then K and y, ends it. The port is `/dev/cu.usbmodem...` or
  `/dev/cu.usbserial-...` on macOS, `/dev/ttyACM0` or `/dev/ttyUSB0` on Linux.
- **Windows:** PuTTY, connection type Serial, the Mega's COM port, speed 115200; under
  Session > Logging, "All session output" and a file name, before you open it.
- **Arduino IDE:** its Serial Monitor (115200 baud) cannot save to a file. Select its text
  and copy it into one - for a short session only: a dump or a long run is easily cut
  short that way.

One program at a time: close the IDE's monitor before a terminal opens the port.

**Reading a capture on a PC**, from a checkout of this repository, in its folder:

```sh
c++ -std=gnu++11 -I M1TestHarness -I test/support scripts/diagnosis/replay.cpp -o replay
./replay serial.log
python3 -B scripts/dump/dump2bin.py serial.log
python3 -B scripts/dump/dump2bin.py serial.log --compare reference.bin
```

`replay` computes the last parts ledger of the log again and says which firmware wrote
the log and whether the ledger reads the same; where the evidence is another firmware's,
it says which tag or commit to build it from ([test/README.md](../test/README.md)).
`dump2bin.py` checks each dump in the log and writes it to a `.bin` file in the current
folder (`-o` names another); `--compare` holds it against a known image whose first byte
is at `0000` (`--base` names another address), and names a data line stuck, or an address
line whose flip explains every byte that differs.

## Known limitations

- **The harness cannot test the CPU, the clock or the power supply.** It works by taking
  the CPU off the bus. It cannot read the character generator ROM or press keys.
- **A bus takeover can fail** (see "Taking the bus"). The RAM tests, ROM detection, HW
  detection, EI Check, EI Writes, Port Scan and the keyboard test notice when the ROM reads
  differently than before, and take the bus again before they write anything; the other
  screens do not. Where it still reads differently, EI Writes writes nothing. The report
  counts the takeovers, the refused ones and the retries since the start.
- **The board revision is yours to set.** The chip names for Japanese boards come from the
  schematics of the TEC 20 and 50; nothing is known here about TEC 10, 30 and 40. The
  Expansion Interface's parts, in the ledger and in the RAM tests, are named as on its Rev D
  board; on another revision go by the part type, not the number.
- **Rev A main boards** keep driving three bus-control lines against the harness. This is
  read from the schematic and has not been measured.
- **Japanese (TEC) main boards** hold their data lines high through a resistor pack. What
  Bus Check and HW Detection make of that is read from the schematics; no such board has
  been measured.
- **The "Retention" pass** waits five seconds with DRAM refresh running. It finds cells that
  lose data although they are refreshed, not cells that would fail without refresh.
- **ROM identification** knows the ROM sets in the library's table. A set it does not know
  is "not recognised", which is not a fault.
- **Not everything is kept over a reset.** Board Rev, the DRAM size you chose and TESTMod
  are kept, and the results come back when you keep them on Diagnosis (1.8.0); Target is asked
  again at every start, the lower-case modification and the lines Bus Check found held
  start afresh, and the start's checks run again.
- **Displays.** Every display option is compiled, but the layouts for the smaller ones are
  computed from the display's size, not checked on the panel. Displays 128 pixels high or
  lower show no footer: the ST7735 (160 x 128) and the two 128 x 64 panels. A notification
  there covers the last line of the screen for a few seconds; the menus, the keyboard test
  and the oscilloscope show theirs that way, while the screens that print text say it in a
  line of their own instead.
- **Cassette tests and the crosstalk check are experimental.** Their limits come from the
  circuit diagrams and have not been confirmed on machines. The cassette tests' screen says
  so, and the crosstalk check says so when it finds a pair, which is inconclusive.
- **The joystick is found at power-on**, and this has not been tried on a shield yet. A
  stick held down and to the right while the harness starts is not found: start it with the
  stick at rest.
- **The parts ledger knows four machines:** a Rev G main board, a Rev G with an Expansion
  Interface, an Expansion Interface alone, and a Rev D or E main board without an interface.
  On any other board - Rev A, the Japanese boards, a Rev D or E with an interface - Diagnosis
  lists what failed and names no part.
- **A swap is judged for one fault at a time.** Two faults that change together, or a
  partner whose chip is bad in a gate its old place did not use, can lead it astray. After
  a reset it comes back only when you keep the stored results on Diagnosis (1.8.0).
- **Nothing since 1.1.0 has met a machine.** Versions up to 1.0.x ran on the author's
  Model I. From the 1.1.0 sweep on - the parts ledger and its swap, Target, the revision
  hints and the Expansion Interface checks among it - the firmware was run against models of
  the boards made from their schematics. Where a model is wrong about a board, it is wrong
  with it.
- **One harness, one connector.** It tests through the main unit's expansion connector, or,
  for an Expansion Interface alone, through the interface's bus connector (`J2`).
