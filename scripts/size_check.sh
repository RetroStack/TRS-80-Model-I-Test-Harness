#!/bin/sh
# Report the flash and static RAM use of a built firmware image and fail when
# either exceeds its budget.
#
# Usage: [HARNESS_DISPLAY=<display>] scripts/size_check.sh <path-to-avr-size> <firmware.elf>
#   <display>: the image's display, as config.h and the CI matrix name it
#   (SSD1306, SH1106, ST7796, ...); without it, a display without a frame
#   buffer.
#
# Why a budget and not the toolchain's own limit: the ATmega2560 has 8192
# bytes of SRAM, and the toolchain only warns when static data fills it. What
# static data (.data + .bss) leaves is shared by the heap and the stack, and
# the firmware allocates every screen on the heap. How much the two hold
# together at most is measured on the simulated bench, by the step
# "ram used below" of four scenarios in sim/scenarios/short:
#   ram-mirror-report.scn  Screen Mirror, Diagnosis and the report. Opening
#                          Screen Mirror is the most (its screen object is
#                          about 2.1 KB, 1.2 KB on the OLED images, and the
#                          screen being left still exists while it is
#                          built);
#   ram-ledger-report.scn  Diagnosis and the report with a table of parts
#                          (Rev G): the support path's deepest stack;
#   help-page.scn          Help, with the guide's QR code;
#   diagnosis-map.scn      the board map and a board's QR code, which only
#                          the colour panels have.
# The first three hold the figure below HEAP_STACK_MOST, the last below
# COLOUR_FLOOR less INTERRUPT_FRAME: all the room a colour panel has. What
# static data leaves has to hold HEAP_STACK_MOST, a display's frame buffer
# (OLED_FRAME_BUFFER: SSD1306 and SH1106 allocate 1024 bytes at begin())
# and an interrupt's frame at the deepest point, and never less than
# COLOUR_FLOOR bytes, for the displays without one.
#
# Both OLED images run on the bench (the SH1106's panel, on I2C, answers
# there), where the frame buffer is measured with the rest: the first two
# scenarios give the figure for them too, "ram used below ... oled ...",
# HEAP_STACK_MOST and OLED_FRAME_BUFFER together. scripts/check.sh (rule
# 25) holds every "ram used below" of the scenarios to these figures, so
# that none changes without the others. The SH1106's I2C interrupt saves as
# many registers as the others.
#
# Third, where the flash data ends. Every table and string the firmware reads
# with pgm_read_*, memcpy_P, strcpy_P or F() is read with a 16-bit address,
# so it has to lie below 64 KB of flash; what lies beyond is read as other
# bytes, silently. The linker puts that data between the vectors and the
# constructors, so __ctors_start is where it ends. It has to stay NEAR_MARGIN
# bytes below 0x10000. Data meant for 32-bit reads goes after the code and
# does not count.
#
# Fourth, what abort() and exit() run. Both jump to _exit, which falls
# through the sections .fini8 to .fini0 into avr-libc's halt loop - and
# FAR_FLASH puts the fault tables in .fini7, between the two (FlashData.h).
# haltAtExit() in M1TestHarness.ino sits in .fini8: it has to be at _exit,
# begin with cli and end in a jump to itself, or an abort() runs table bytes
# as instructions (avr-nm and avr-objdump, which stand next to avr-size).
#
# The flash budget is the project's, not the part's: the part holds 253,952
# bytes, and the budget is there so that growth is seen, not drifted into.
# 200,000 until 1.3.0, whose build-outs brought the SSD1306 image to it;
# 210,000 in 1.3.0, with room for the fault model's larger tables; 220,000
# from 1.4.0, whose library (2.2.1) is about 12 KB larger than 1.4.0's;
# 248,000 since 1.6.0, whose probes, wider fault tables, board map and QR
# codes need about 25 KB more on the colour panels (244,000 was planned,
# and passed by 788 B with all of it in). 1.6.1 made the image some 31 KB
# smaller without taking anything out and left the budget where it was.
#
# Override with FLASH_BUDGET / RAM_BUDGET / NEAR_MARGIN in the environment.
set -eu

FLASH_BUDGET="${FLASH_BUDGET:-248000}"
NEAR_MARGIN="${NEAR_MARGIN:-256}"

# As sim/scenarios/short/ram-mirror-report.scn measures it: 3,267 bytes on
# both ST7796 images in 1.8.0, 5 below (3,256 with Adafruit GFX 2.0.1 when
# 1.8.0 began); 3,244 in 1.7.0 (28 below), 3,240 in 1.4.0 (32 below), 3,500
# in 1.3.0 (52 below). With the frame buffer, on the Arduino IDE's OLED
# images (1.8.0): 3,412 bytes on the SSD1306 and 3,403 on the SH1106, whose
# mirror keeps less, 886 and 895 below HEAP_STACK_MOST and
# OLED_FRAME_BUFFER together (4,278 and 4,281 before it did; 4,261 on the
# SSD1306 in 1.4.0). Every byte it rises takes one from the
# static budget of the SSD1306 and SH1106 images, the tightest: what each
# has to spare is in docs/README.md, Build footprint.
HEAP_STACK_MOST=3272
OLED_FRAME_BUFFER=1026 # SSD1306 and SH1106: 1024 B allocated at begin(), and malloc's 2
INTERRUPT_FRAME=64     # the largest saves 16 registers and its return address, and calls
COLOUR_FLOOR=4096      # what static data leaves at least, on every display
case "${HARNESS_DISPLAY:-}" in
  SSD1306 | SH1106) frame_buffer=$OLED_FRAME_BUFFER ;;
  *) frame_buffer=0 ;;
esac
heap_reserved=$((HEAP_STACK_MOST + frame_buffer + INTERRUPT_FRAME))
if [ "$heap_reserved" -lt "$COLOUR_FLOOR" ]; then
  heap_reserved=$COLOUR_FLOOR
fi
RAM_BUDGET="${RAM_BUDGET:-$((8192 - heap_reserved))}"

if [ "$#" -ne 2 ]; then
  echo "usage: [HARNESS_DISPLAY=<display>] $0 <path-to-avr-size> <firmware.elf>" >&2
  exit 2
fi

sizes="$("$1" -A "$2")"

section() {
  echo "$sizes" | awk -v name="$1" '$1 == name { print $2; found = 1 } END { if (!found) print 0 }'
}

text="$(section .text)"
data="$(section .data)"
bss="$(section .bss)"
noinit="$(section .noinit)"

flash=$((text + data))
ram=$((data + bss + noinit))

# avr-nm stands next to avr-size, with its prefix and its suffix (x-avr-size.exe:
# x-avr-nm.exe); scripts/size_report.sh finds it the same way.
nm="$(dirname "$1")/$(basename "$1" | sed 's/size\(\.exe\)\{0,1\}$/nm\1/')"
# Where the flash data ends, which scripts/size_report.sh reports by the same rule.
near_end_hex="$("$nm" "$2" | awk '$3 == "__ctors_start" { print $1 }')"
if [ -z "$near_end_hex" ]; then
  echo "ERROR: no __ctors_start in $2: cannot tell where its flash data ends." >&2
  exit 1
fi
near_end=$((0x$near_end_hex))
near_left=$((65536 - near_end))
if [ "$near_left" -ge 0 ]; then
  near_text="$(printf 'flash data ends at 0x%X, %d B below 64 KB' "$near_end" "$near_left")"
else
  near_text="$(printf 'flash data ends at 0x%X, %d B BEYOND 64 KB' "$near_end" $((-near_left)))"
fi

line="flash ${flash} / ${FLASH_BUDGET} B, static RAM ${ram} / ${RAM_BUDGET} B ($((8192 - ram)) B left for heap and stack), ${near_text}"
echo "$line"
if [ -n "${GITHUB_STEP_SUMMARY:-}" ]; then
  echo "- \`$2\`: ${line}" >> "$GITHUB_STEP_SUMMARY"
fi

status=0
if [ "$flash" -gt "$FLASH_BUDGET" ]; then
  echo "ERROR: flash use exceeds the budget by $((flash - FLASH_BUDGET)) B. See docs/README.md, Build footprint, for what takes it, before raising the budget." >&2
  status=1
fi
if [ "$ram" -gt "$RAM_BUDGET" ]; then
  echo "ERROR: static RAM exceeds the budget by $((ram - RAM_BUDGET)) B: the heap and the stack need the rest${HARNESS_DISPLAY:+ with the $HARNESS_DISPLAY}. Move tables and strings to flash (PROGMEM) before raising the budget." >&2
  status=1
fi
if [ "$near_left" -lt "$NEAR_MARGIN" ]; then
  echo "ERROR: ${near_text}; it has to end at least ${NEAR_MARGIN} B below. Strings and tables beyond 0xFFFF are read as other bytes. Move a large table out of the first 64 KB, or make it smaller." >&2
  status=1
fi

# The halt at _exit: its address and size by avr-nm, its first and last
# instruction by avr-objdump, which stands beside avr-size as avr-nm does.
objdump="$(dirname "$1")/$(basename "$1" | sed 's/size\(\.exe\)\{0,1\}$/objdump\1/')"
exit_hex="$("$nm" "$2" | awk '$3 == "_exit" { print $1 }')"
halt_size_hex="$("$nm" -S "$2" | awk -v at="$exit_hex" '$1 == at && $4 ~ /haltAtExit/ { print $2 }')"
halt_ends=""
if [ -n "$exit_hex" ] && [ -n "$halt_size_hex" ] && [ $((0x$halt_size_hex)) -gt 0 ]; then
  halt_ends="$("$objdump" -d --start-address="0x$exit_hex" \
    --stop-address="$((0x$exit_hex + 0x$halt_size_hex))" "$2" |
    awk -F '\t' '/^ *[0-9a-f]+:\t/ { if (first == "") first = $3; last = $3 " " $4 }
                 END { print first "|" last }')"
fi
case "$halt_ends" in
  "cli|rjmp .-2"*) ;;
  *)
    at_exit="$("$nm" -n "$2" | awk -v at="$exit_hex" '$1 == at && $3 != "_exit" && $3 != "exit" { print $3; exit }')"
    echo "ERROR: _exit${exit_hex:+ (0x$exit_hex)} does not run into haltAtExit(), which begins with cli and ends in a loop${at_exit:+ - $at_exit is there}: abort() and exit() would run what lies in .fini7, the fault tables, as code. See M1TestHarness.ino." >&2
    status=1
    ;;
esac
exit "$status"
