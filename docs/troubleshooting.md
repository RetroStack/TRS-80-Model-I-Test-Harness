# Troubleshooting

What you see, what it most likely means, and what to do next. For what each screen does
see the [user guide](user-guide.md).

Two questions come before any of the tables:

1. **Is the Model I switched on, and is the connector seated?** A machine that is off reads
   like a board full of faults. The bus check's first line tells you: "Listening for the
   Model I... running" or "no activity".
2. **Does it happen every time?** Taking the Model I's bus does not always work
   ([constraints.md](constraints.md), section 1). Run a test again before acting on it; a
   fault that is there is there every time.

## The harness itself

| You see | Most likely | Do this |
| --- | --- | --- |
| The display stays blank and the LED is red after power-on | The display did not start: the firmware was built for another display | The serial log says `Boot: display ... did not start`. Build or install the firmware for the display that is fitted (`HARNESS_DISPLAY`, README) |
| The picture is cut off, shifted or mirrored | The firmware was built for a display of another size | As above |
| A button does nothing, or you doubt the LED | A fault on the shield | Main menu, Shield Test: every button and every LED colour is shown |
| The selection in a menu moves by itself | The firmware was built with the joystick enabled and none is fitted; its inputs float | Build with `HARNESS_ENABLE_JOYSTICK=0`, the default |
| A screen does not open; the log has `UI: out of memory, screen not opened` | The harness ran out of RAM | The current screen stays usable. Report it with the About report |
| Nothing arrives on the serial port | Wrong speed, wrong port, or another program has the port open | 115200 baud. The first lines after a reset of the Mega start with `Boot:` |

## Bus Check

| You see | Most likely | Do this |
| --- | --- | --- |
| "Listening for the Model I... no activity" | The Model I is off or not connected. Otherwise: held in reset, or its CPU does not run | Check power and the connector first. If the machine is on and still shows no activity, the checks that follow are what you want: they run all the same |
| "ABORTED: TEST* reads LOW before the harness drives it", with no activity | The Model I is off or not connected; an expansion device holds `TEST*`; `TEST*` is shorted to ground | Power and connector, then remove other expansion devices, then run Bus Check from the main menu |
| The same, but the Model I was seen running | The LOW is on the harness's side: a Model I with `TEST*` LOW would have its CPU off the bus | `TEST*` on the cable and on the shield |
| "ABORTED: the TEST* pin does not read LOW when driven LOW" | `TEST*` is shorted to +5 V, or the Mega's pin or the shield's trace is faulty | Disconnect the cable and run Bus Check again: if it still says so, the fault is on the harness |
| Several lines stuck | With no activity seen: the machine is off or the connector is loose. Otherwise the connector or cable for those lines | Reseat the connector. Compare which lines are stuck with their position on the connector |
| One line stuck | That line: its bus buffer on the main board, or its trace | The results name the line |
| `INT*` LOW, INCONCLUSIVE | Normal with an Expansion Interface attached: it holds the line until its clock interrupt is acknowledged. Without one it is a fault | Nothing, with an Expansion Interface |
| Reset Button Test INCONCLUSIVE | RESET was not pressed within five seconds | Run Bus Check from the main menu and press RESET when asked |
| "SYS_RES* stayed LOW" | RESET is held down, or its switch or line is stuck | Release the button; if it is not pressed, look at the switch |
| TEST* Release FAIL | `TEST*` did not return HIGH after the harness let go of it. The Model I's CPU stays off the bus | The check ends at the main menu. Power-cycle the Model I and look for what holds the line |

## Hardware detection

| You see | Most likely | Do this |
| --- | --- | --- |
| "DRAM Detected: none", "16KB (assumed)" | The machine is off, the takeover went wrong, or no DRAM works | Run HW Detection again from the main menu. If it repeats with the machine on, run Bus Check, then DRAM Tests |
| "DRAM Detected: none" with a line "4000 answers, wrong bits 08" under it | Memory is there and one or two of its bits come back wrong: a DRAM chip, or a data line | The machine is on and the cable is good. Run DRAM > DRAM Tests: it names the chip behind each wrong bit. The same bits wrong in Video > VRAM Tests point to the data line instead |
| "Lowercase Mod: inconclusive" | Video RAM did not read back as either kind of machine does | Run it again. Set Video, Lowercase Mod by hand if you know the machine |
| "ROM: not recognised" | The ROMs are a version the table does not have, or a ROM or an address line is at fault | ROM, ROM Detection, twice. The same checksums both times are what your ROMs are; the form "ROM set not recognised" takes them |
| "The ROM read differently than before" | This takeover of the bus, or the one before it, went wrong | Run it again. If it repeats, run Bus Check |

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
| "Bus not available - skipped" | `TEST*` already reads LOW: the line is stuck, or something else holds it | Bus Check |
| "ERROR: DRAM size is not set" | Detection was skipped or found nothing, and no size was chosen | DRAM, DRAM Size, or run HW Detection |
| RESULT ABORTED | MENU was held during the run | A stopped run has no verdict |

## Video and keyboard

| You see | Most likely | Do this |
| --- | --- | --- |
| The Model I crashes while the Screen Mirror is open | The mirror takes the bus twice a second, and a running program does not always survive that | `SEL` holds the picture and leaves the bus alone |
| The mirror shows other characters than the monitor | The mirror draws with its own fonts; it cannot read the machine's character generator | Switch the font. The monitor is what counts |
| The monitor shows a test screen wrongly, the mirror shows it right | The fault is after the video RAM: character generator or video output | This is what the test screens are for |
| Keys marked as stuck when the keyboard test opens | A key reads as pressed without being held | That key's switch, or a short on its row and column |
| A whole row or column of keys does not respond | The address line of that row or the data line of that column | The log names the line when you leave the screen |

## Cassette

| You see | Most likely | Do this |
| --- | --- | --- |
| "Cass. Tests" shows "WIP" and cannot be opened | The cassette tests are experimental and not in this build | Build with `HARNESS_EXPERIMENTAL=1`, and read what the user guide says about their limits |
| RESULT INCONCLUSIVE, "Nothing came back through the cable" | The cassette cable is not connected to the shield and the Model I, or the Model I is off | Connect it, with no recorder on it |
| Steps say NO ANSWER while others pass | That line of the cable, or that part of the cassette circuit | The step's own line says what it measured |

## After testing

| You see | Most likely | Do this |
| --- | --- | --- |
| The Model I shows garbage, or does not react to its keyboard | Expected. The tests overwrote its memory and stopped its program | Switch the Model I off and on |

## When you ask for help

Open About and press RIGHT with a serial terminal connected at 115200 baud, and include the
lines from `Report: BEGIN` to `Report: END` together with the log of the run that went
wrong. Say which board revision the machine has, whether an Expansion Interface is
attached, and whether it happens every time. What the firmware cannot do at all is listed
under [Known limitations](user-guide.md#known-limitations).
