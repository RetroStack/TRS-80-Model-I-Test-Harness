# Troubleshooting

What you see, what it most likely means, and what to do next. For what each screen does
see the [user guide](user-guide.md).

Two questions come before any of the tables:

1. **Is the Model I switched on, and is the connector seated?** A machine that is off reads
   like a board full of faults. The bus check's first line tells you: "Listening for the
   Model I... running" ("Model I... running" on a narrow panel) or "no activity".
2. **Does it happen every time?** Taking the Model I's bus does not always work
   ([constraints.md](constraints.md), section 1). Run a test again before acting on it; a
   fault that is there is there every time.

## The harness itself

| You see | Most likely | Do this |
| --- | --- | --- |
| An OLED stays blank and the LED is red after power-on | The display did not start: the firmware was built for another display. Only the two OLEDs can tell | The serial log says `Boot: display ... did not start`. Build or install the firmware for the display that is fitted (`HARNESS_DISPLAY`, README) |
| A colour display stays white, blank or garbled, and the LED is not red | The firmware was built for another display. The colour displays cannot tell: the harness goes on, and the start-up checks take the bus all the same | The serial log's `Boot: display` line names the display the firmware was built for. Install the file for the display that is fitted |
| The picture is cut off, shifted or mirrored | The firmware was built for a display of another size | As above |
| A button does nothing, or you doubt the LED | A fault on the shield | Main menu, Shield Test: every button and every LED colour is shown |
| The selection in a menu moves by itself | A joystick was found at power-on (`Boot: joystick found` in the log) and its stick does not rest at the centre; or one was found where none is fitted | Main menu, Shield Test shows where the stick is. Fix or unplug the module; if none is fitted, send the `Boot: joystick` line |
| The joystick does nothing | It was not found at power-on: `Boot: joystick none` in the log. The stick was held down and to the right while the harness started, or the module is not connected | Start the harness with the stick at rest |
| A screen does not open; the log has `UI: out of memory, screen not opened` | The harness ran out of RAM. `size=` is what the screen needed, `free=` the room there was | The current screen stays usable. Send the log lines before it as well, and the About report: its `minFree=` is the room neither the heap nor the stack has used since the start. Without a computer, a photograph of About: "Least free since start" (`Least free:` on the small panels) is the same figure |
| Nothing arrives on the serial port | Wrong speed, wrong port, or another program has the port open | 115200 baud. The first lines after a reset of the Mega start with `Boot:` |
| Help's QR code, `retrostack.github.io/h` or a board map's link opens a page that is not found | RetroStack's site does not have those pages yet ([TODO.md](../TODO.md), "Repository set-up") | Read the guide on GitHub: https://github.com/RetroStack/TRS-80-Model-I-Test-Harness/blob/main/docs/user-guide.md. The board map itself is on the colour panels, UP on Diagnosis |
| The harness starts again from the logo when a terminal is opened; the report has only the start's tests | Opening the USB port normally resets the Mega (DTR). Since 1.8.0 the settings come back at the start, and the results wait in the harness's EEPROM | Open Diagnosis: "Stored results from before the reset" - RIGHT keeps them, and the ledger and the report have them again. To avoid the restart, open the terminal before the harness starts and keep it open, or use a terminal that can leave DTR off |

## Target

| You see | Most likely | Do this |
| --- | --- | --- |
| "LOOKS LIKE: nothing" with a Model I on the cable | The Model I is off, or the connector is not seated: no ROM, no keyboard port answers | Power and connector. Then Target in the main menu asks again |
| "LOOKS LIKE: nothing" with an Expansion Interface alone on the cable | Neither its clock nor its memory answers: the interface has no power - it has a supply of its own - or it has no memory fitted and its clock is at fault | Check its power. If it has power, say what is there with UP and DOWN, and run Exp Interface > EI Check |
| "LOOKS LIKE: Model I" with an Expansion Interface on it as well | Its clock does not answer: no power, or the clock is at fault. Next to a Model I the interface's memory is not taken for a sign of it | Check its power. If it has power, say "Model I + EI" with UP and DOWN, and run Exp Interface > EI Check |
| "LOOKS LIKE: Model I" with nothing on the cable | On this harness a wire with nothing on it reads high, which is also how a main board with empty ROM sockets reads | Say "nothing" with UP and DOWN. Nothing is wrong |
| "LOOKS LIKE: EI alone?" and it waits | Nothing of a Model I answers, and the interface's clock does, or its memory. With no Model I the bus check leaves out what a Model I has, so it asks first | Any button, if that is what is there. If a Model I is there too, it is off, or on and giving no sign of itself: say "Model I + EI" |
| "LOOKS LIKE: EI outward?" | The cable is on the outward connector of an Expansion Interface, whose own buffers drive the bus there. Or it is on a Model I whose `RAS*` does not reach the cable: pin 1 of the edge connector | Switch off and move the cable to the Model I, or to the interface's bus connector; on a Model I, clean its edge connector. Nothing takes the bus while this is the target |
| "No bus: EI outward" on every test (in the log: "Bus: not taken ... outward connector") | Target is set to "EI outward" | Move the cable, then run Target again: once it hears `RAS*` it asks and proposes what is there |
| Target: "Not asked: Target is EI outward and RAS* is still" | The cable has not moved, or the Model I behind it is off | Choose the target with UP and DOWN |
| "No bus: EI outward" on Signal Gen, or "No bus" beside it (in the log: "Bus: not taken (signal generator) ... outward connector") | Target is "EI outward": the generator would drive against the interface's buffers | Move the cable to the Model I or the interface's bus connector, then Main menu > Target |
| The oscilloscope's bar has only Hold, Clear and Log | The same: on an interface's outward connector the generator's cells are left out | As above |

## Bus Check

| You see | Most likely | Do this |
| --- | --- | --- |
| "Listening for the Model I... no activity" | The Model I is off or not connected. Otherwise: held in reset, or its CPU does not run | Check power and the connector first. If the machine is on and still shows no activity, the checks that follow are what you want: they run all the same |
| "ABORTED: TEST* reads LOW before the harness drives it", with no activity (the main menu then shows FAIL beside Bus Check) | The Model I is off or not connected; an expansion device holds `TEST*`; `TEST*` is shorted to ground | Power and connector, then remove other expansion devices, then run Bus Check from the main menu |
| The same, but the Model I was seen running | The LOW is on the harness's side: a Model I with `TEST*` LOW would have its CPU off the bus | `TEST*` on the cable and on the shield |
| "ABORTED: the TEST* pin does not read LOW when driven LOW" (the main menu then shows FAIL beside Bus Check) | `TEST*` is shorted to +5 V, or the Mega's pin or the shield's trace is faulty | Disconnect the cable and run Bus Check again: if it still says so, the fault is on the harness |
| "Bus: not taken (...), TEST* does not go LOW when driven" in the log, every screen without a result | As the row above: `TEST*` does not go LOW, and no screen drives the bus then | As the row above |
| "No bus" beside a menu row - Motor Relay, a song, Char Mode, Char Gen, a test screen, Signal Gen - and a notification "Bus not available", "No bus: WAIT* LOW" or "No bus: EI outward", on every panel | That row could not take the bus: `TEST*` reads LOW, or does not go LOW when driven; `WAIT*` reads LOW with TESTMod Yes; or Target is "EI outward". The log's "Bus: not taken (...)" line says which | Run Bus Check from the main menu: it names the line. The row shows its value again at the next press of LEFT, RIGHT or SELECT in that menu |
| "Again?" on a row of the menu, or `RT:Again?` in the footer, "Bus: A12 was found held, press again to drive it" in the log | Bus Check found that line held; the screen behind the row or the button would drive it for as long as it runs | Find the short first. A second press within three seconds opens the screen anyway |
| Several lines stuck | With no activity seen: the machine is off or the connector is loose. Otherwise the connector or cable for those lines | Reseat the connector. Compare which lines are stuck with their position on the connector |
| One line stuck | That line: its bus buffer on the main board, or its trace | The results name the line |
| `INT*` LOW, INCONCLUSIVE | Normal with an Expansion Interface attached: it holds the line until its clock interrupt is acknowledged. Without one it is a fault, and with Target "Model I" Diagnosis counts it | Nothing, with an Expansion Interface. Without one, Diagnosis names what can hold the line |
| Reset Button Test INCONCLUSIVE | RESET was not pressed within five seconds | Run Bus Check from the main menu and press RESET when asked |
| "SYS_RES* stayed LOW" | RESET is held down, or its switch or line is stuck | Release the button; if it is not pressed, look at the switch |
| TEST* Release FAIL | `TEST*` did not return HIGH after the harness let go of it. The Model I's CPU stays off the bus | The check ends at the main menu. Power-cycle the Model I and look for what holds the line |
| TEST* Release "? (floating)", INCONCLUSIVE | `TEST*` read both HIGH and LOW once the harness let go of it: nothing pulls it up | Is the Model I on, and the connector seated? |
| "INCONCLUSIVE (INT_ACK* is LOW)" | `INT_ACK*` should read HIGH while the Z80 is off its bus: the line is shorted to ground, or the gate that drives it is at fault | Check the line for a short to GND, then the gate (`Z73` on US boards) |
| "RAS*, CAS* HIGH and MUX LOW is what a Rev A board holds" | A Rev A drives these three lines while the harness holds the bus: by design, not a fault ([user guide, Board Rev](user-guide.md#board-rev)) | If the board is a Rev A, set Board Rev to Rev A: the three lines are then not counted |
| "D0-D7 held HIGH that give way when driven LOW is what a Japanese board's 4.7k pack does" | A Japanese (TEC) board holds its data lines high through a resistor pack: by design, not a fault ([user guide, Bus Check](user-guide.md#bus-check)). On a US board, lines that read high and give way are open or driven high by an output | If the board is a TEC board, set Board Rev to it and run Bus Check again: the lines are then not counted |
| Crosstalk "INCONCLUSIVE (lines follow)" (experimental) | When the harness pulls one line, another follows it: a bridge between the two, or coupling in a long cable | The pairs are listed under it. Check them for a short; a shorter cable rules out coupling |

## Hardware detection

| You see | Most likely | Do this |
| --- | --- | --- |
| "DRAM Detected: none", "16KB (assumed)" | The machine is off, the takeover went wrong, or no DRAM works | Run HW Detection again from the main menu, with the machine on: it sets the size again, as long as you have not set it in the DRAM menu. If it repeats, run Bus Check, then DRAM Tests |
| "DRAM Detected: none" with a line "4000 answers, wrong bits 0x08" under it | Memory is there and one or two of its bits come back wrong: a DRAM chip, or a data line. The configured size counts that 16K bank in, "(assumed)" | The machine is on and the cable is good. Run DRAM > DRAM Tests: it names the chip behind each wrong bit. The same bits wrong in Video > VRAM Tests point to the data line instead |
| A line "6000 repeats 4000" under "DRAM Detected" | From `6000` up the memory answers with the cells of `4000`: an address line - here `A13` - does not reach the DRAM chips, or the multiplexer that gives it to them does not pass it. No chip of a bit is to blame. The configured size counts the whole 16K bank in, "(assumed)" | Run Bus Check: an address line at fault on the bus fails there too. Then DRAM > DRAM Tests over the whole bank. A Rev A shows "5000 repeats 4000" while its `MUX` is held low, as it is under `TEST*` |
| "Lowercase Mod: INCONCLUSIVE" | Video RAM did not read back as either kind of machine does | Run it again. Set Video, Lowercase Mod by hand if you know the machine |
| "ROM: not recognised" | The ROMs are a version the table does not have, or a ROM or an address line is at fault | ROM, ROM Detection, twice. The same checksums both times are what your ROMs are; the form "ROM set not recognised" takes them |
| "The ROM read differently than before" | This takeover of the bus, or the one before it, went wrong | Run it again. If it repeats, run Bus Check |
| "Pin 39 and RAS*, CAS* fit no board together: see Bus Check." | What the edge connector's pin 39 says and what Bus Check found of `RAS*` and `CAS*` contradict each other | Run Bus Check again; a stuck `RAS*` or `CAS*` there explains it |
| "does not fit: looks like ..." under Board Rev | The Board Rev setting is not among the boards that fit what was seen | Check the board's revision and set Board Rev ([user guide, Board Rev](user-guide.md#board-rev)) |
| "Quick probes: ... failed" | A short look found a fault: a bit of video RAM or DRAM, the ROM's place, port FF or the keyboard | Diagnosis in the main menu names the parts |
| "Not kept for Diagnosis: Target does not have this board. If it is on the cable, set Main menu > Target." | The test ran on a board the target says is not there - or Target is not set, as at every start left with MENU, which keeps no Expansion Interface test - so the parts ledger does not keep it | Main menu > Target: say what is on the cable |

## Diagnosis

| You see | Most likely | Do this |
| --- | --- | --- |
| "No table of parts for ..." | The ledger has the parts of a Rev G main board, with an Expansion Interface or without, of a Rev D or E without one, and of an interface alone | If the machine is one of them, set Board Rev. What was recorded is kept. On another board the failures are listed and no part is named |
| "Nothing answers", then a long list of suspects | The Model I is off or the cable is not seated. Everything fails then, and the list is what could explain everything | Power and connector first. The list means something only if the machine is on |
| "Everything failed once and has answered since" | A test ran while the Model I was off or the connector loose, and later ones found it answering. The failures of then are still in the ledger | LEFT and RIGHT on Diagnosis (clear the ledger), and run the tests again with the machine on |
| "The Expansion Interface gives no sign of itself" | The interface is not on the cable or has no power | Its own supply, then the cable |
| Several suspects for one failure | No test can tell them apart: they sit on the same line. [reference/parts-coverage.md](reference/parts-coverage.md) lists which parts go together | Run the test NEXT names; it is chosen to split them. What is left is a choice by socket: the cheapest, or the one that is socketed, first |
| Undecided parts | They failed together with a suspect - every chip on a data line that something holds low | Mend the suspect first, then run the tests again |
| "Failed, and no part explains it" | No single fault of the model fits: two faults at once, or one the model does not hold - a bridge between two lines, a wrong part, a clock at the wrong rate | Start from the failure itself, with the schematic |
| Several suspects, NEXT names nothing new, and the last line is "SELECT: swap Z19 with Z18" | No test is left that tells the suspects apart. A swap with a part that is tested good does | SELECT, and follow the page: [user-guide.md](user-guide.md#diagnosis). Only for chips in sockets |
| SELECT on Diagnosis only shows more of the page | The first page is longer than the panel - on the small ones - and waits for a button: any button, SELECT too, then only turns the page. The swap's offer, `SELECT: swap Z19 with Z18`, is its last line | Page on with DOWN until the last line is there, then SELECT. One DOWN more shows the parts; any button leads back. Where no swap is offered, SELECT runs all tests ([user guide, Diagnosis](user-guide.md#diagnosis)) |
| "Run again: ..." at the top of Diagnosis | A swap was entered, and not every test that had run has run again | RIGHT opens the test it names. A RAM test that had failed has to run as the whole suite |
| "Something else fails now" after a swap | The failures are other ones, and the socket the suspect's chip went into does not explain them | Check that both chips are seated and no pin is bent under. Clear the ledger (LEFT, then RIGHT), and start again |
| "Comes and goes" | The same question has passed once and failed once: a takeover that went wrong, or a fault that is not always there. One bad cell that HW Detection's few cells missed and a RAM suite found is not listed here: it is a failure | Run the test again. If it keeps changing, think of heat and of contacts |
| Parts stay "seen working" or "by eye" at 0 | The machine was not at its prompt when the harness started; nobody answered "Looks right" on the test screens | Let the Model I reach its prompt, then restart the harness. Video > Test Screens > Looks right |
| The ledger describes another machine | It keeps what the tests recorded until it is told otherwise | LEFT on the Diagnosis screen, then RIGHT, clears it. Changing Target does too |
| UP does nothing on Diagnosis | A 128x64 panel: it has no board map. Or no table of parts for this board, or a Rev D or E, whose table has no map | On a 128x64 panel the log's `Ledger: map` lines are the same boards as links: open one in a browser |
| A part sits elsewhere on the map than on the board | The map is drawn from RetroStack's KiCad projects of the Rev G, the ALPS keyboard and the interface's Rev D; another revision may place it elsewhere | Go by the reference printed on the board |
| The map's QR code does not scan | The code is large: on the small panels each module is two or three pixels | Hold the phone closer and steady; or take the `Ledger: map` line from the log |

## Expansion Interface

| You see | Most likely | Do this |
| --- | --- | --- |
| EI Check: "Nothing answers" | The interface is not on the cable, or it has no power | It has a supply of its own |
| The clock's bit fails, `INT*` passes, the count is 40 | The clock runs and asks; its bit does not reach the data bus. The status buffer `Z49` | Diagnosis names it |
| The bit passes, `INT*` never goes low, "never" | The gate that drives `INT*`, `Z34`, or the line itself | Diagnosis |
| The bit never comes, "never" | The clock does not run: its crystal, the oscillator, a divider or the latch (`Y1`, `Z19`, `Z22`-`Z24`, `Z26`). Nothing the harness can ask says which | A scope or a logic probe along the chain, from the crystal |
| "INT* is held" | Something holds `INT*` low. The floppy controller `Z42` asks on the same line - the screen says so where bit 6 of `37E0` is set - and an interface without one is held | Diagnosis lists what can hold it |
| A count that is neither 40 nor 0 | The clock runs at another rate: a crystal that is not 4 MHz, a counter of another type. No stuck or open pin does that | Diagnosis names no part. Check `Y1` and the types of `Z22`-`Z24` |
| "RAM C000: nothing answers" | No memory in the upper bank: an interface with 16K | Not a fault by itself. If chips are fitted there, this is the finding: the bank is not selected, or something all its chips share is at fault. EI RAM tests the bank that answers |
| EI RAM fails every pass | No memory answered in either bank and the run was started all the same | The interface's power and its RAM chips |
| Printer 37E8 reads F in its top four bits | No printer is attached | Nothing. It is shown, not judged |
| "RS-232 E8-EB: no card" | No RS-232 card in J10, or it does not answer | Nothing, unless one is fitted: then its seating and its power. Shown, not judged |
| "RS-232 E8-EB: answers oddly" | Some of its ports answer as a card does, not all; or a card unlike the rebuild the tables follow | The log's `EI: RS-232` line has what each port read. Port reads have not been timed against a card yet ([constraints](constraints.md#16-readio-waits-125-us-before-it-samples)) |
| EI Writes: "Its registers were not written: it says READY with no drive selected, or it does not answer." | With no drive selected the controller still says READY - `Z46`, the READY gate, or a drive select line held - or its status is not driven | Nothing was written to its registers. Diagnosis names what can hold READY |
| EI Writes: "Drive n selected: READY" fails for one drive | That drive's select: its output of the latch `Z47`, its input of `Z46` | Diagnosis |
| EI Writes: "Drive n selected: READY" fails for all four | The latch `Z47` as a whole, its clock, or the motor timer `Z33` that holds it out of reset | Diagnosis; the motor line says whether the timer ran |
| EI Writes: "Motor timer holds 1.5 s" or "lets go within 5 s" fails | `Z33` (74LS123) or its resistor or capacitor. About 3 s is right | The page and the log give the time; a far-off one is the R or C |
| EI Writes: "Printer port: no loopback plug seen." | The plug was said to be fitted and every read of `37E8` is `F0` | Fit the plug (J4 3-21, 5-23, 7-25, 9-28), or say it is not fitted. Nothing is noted for the printer |

## ROM

| You see | Most likely | Do this |
| --- | --- | --- |
| "ROM Type: no ROM answers", RESULT FAIL | Every address of the ROM area reads the same value: nothing drives the bus there | Is the Model I on, and the connector seated? Then run ROM Detection again; if it stays, the ROM select or the data buffer |
| "ROM Type: not recognised", RESULT INCONCLUSIVE | The ROMs are a version the table does not have, or a ROM chip or an address line is at fault | Run it again: a takeover can go wrong. If the checksums repeat, report them (the `ROM: RESULT` line) |

## RAM tests

| You see | Most likely | Do this |
| --- | --- | --- |
| Errors in every bit | Not eight chips: what they share. The Model I off, the connector, an address line, `RAS*`, `CAS*`, `MUX` | Bus Check. The summary says the same |
| Errors in one bit | The chip that holds that bit, named beside it | Check that the Board Rev setting is right before you pull a chip: a Japanese board has other names |
| Errors only in "Exp. Interface" blocks | Memory in the Expansion Interface, or its connection | The names are those of a Rev D Expansion Interface |
| The first page warns "Only 16KB was detected" | DRAM Size is set larger than what answered | Set DRAM Size to what is fitted, or expect errors above it |
| Video RAM: errors in bit 6 only, on a machine without the lower-case modification | Lowercase Mod is set to Yes; such a machine has no chip for bit 6 | Video, Lowercase Mod: No. Bit 6 then reads "n/a (not tested)" |
| RESULT INCONCLUSIVE, "The ROM read differently than before" | The bus was not reliable in this run. The counts say nothing about the chips | Run it again. If it repeats, Bus Check |
| A different result every run | Bus takeovers that go wrong | Run it several times. A fault that is real shows every time, in the same bit |
| "Bus not available" | `TEST*` already reads LOW - the line is stuck, or something else holds it - or does not go LOW when driven | Bus Check says which |
| "No bus: EI outward" | Target is set to "EI outward": the harness does not drive the bus there | Main menu > Target, once the cable is on the Model I's own connector |
| "DRAM size is not set" | Detection was skipped or found nothing, and no size was chosen | DRAM, DRAM Size, or run HW Detection |
| "ERROR: test range refused" | The range to test is empty, runs past `FFFF`, or touches the keyboard's `3800-3BFF` or the interface's `37E0-37FF`: the line under it says which ("Length is 0", "Range runs past FFFF", "Range touches 3800-3BFF", "Range touches 37E0-37FF") | DRAM > DRAM Size |
| RESULT ABORTED | MENU was held during the run | A stopped run has no verdict |
| A soak fails in a few laps only | A fault that comes with warmth or now and then | The log has each failing lap with its minute: a chip that fails once warm fails from some minute on |

## Video and keyboard

| You see | Most likely | Do this |
| --- | --- | --- |
| The Model I crashes while the Screen Mirror is open | The mirror takes the bus twice a second, and a running program does not always survive that | `SEL` holds the picture and leaves the bus alone |
| The mirror shows other characters than the monitor | The mirror draws with its own fonts; it cannot read the machine's character generator | Switch the font. The monitor is what counts |
| The monitor shows a test screen wrongly, the mirror shows it right | The fault is after the video RAM: character generator or video output | This is what the test screens are for |
| Keys marked as stuck when the keyboard test opens | A key reads as pressed without being held | That key's switch, or a short on its row and column |
| A whole row or column of keys does not respond | The keyboard's row driver (`kb.Z1`, `kb.Z2`) or column buffer (`kb.Z3`, `kb.Z4`), or the address line of that row or the data line of that column | SELECT for the Done page: tick the lines you pressed every key of, then RIGHT. Diagnosis names the chip |

## Cassette

| You see | Most likely | Do this |
| --- | --- | --- |
| RESULT INCONCLUSIVE, "Nothing came back through the cable" | The cassette cable is not connected to the shield and the Model I's own socket - an Expansion Interface's cassette sockets go through its relay - or the Model I is off | Connect it to the Model I's own socket, with no recorder on it |
| Steps say NO ANSWER while others pass | That line of the cable, or that part of the cassette circuit | The step's own line says what it measured |

## After testing

| You see | Most likely | Do this |
| --- | --- | --- |
| The Model I shows garbage, or does not react to its keyboard | Expected. The tests overwrote its memory and stopped its program | Switch the Model I off and on |

## When you ask for help

Connect a serial terminal at 115200 baud before the harness starts - opening it later
normally restarts the Mega, and the results come back only once Diagnosis has offered them
and you pressed RIGHT (1.8.0) - then open About and press RIGHT, and
include the lines from `Report: BEGIN` to `Report: END` together with the log of the run that
went wrong. Without a computer: photographs of the result screen before you leave it, of the
main menu with its marks and Target, of About - its memory lines with the least free since
the start - and of Diagnosis page by page. Say which board revision the machine has, whether an Expansion Interface is
attached, and whether it happens every time. What the firmware cannot do at all is listed
under [Known limitations](user-guide.md#known-limitations).
