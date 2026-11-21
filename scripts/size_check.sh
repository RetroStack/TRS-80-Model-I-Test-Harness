#!/bin/sh
# Report the flash and static RAM use of a built firmware image and fail when
# either exceeds its budget.
#
# Usage: scripts/size_check.sh <path-to-avr-size> <firmware.elf>
#
# Why a budget and not the toolchain's own limit: the ATmega2560 has 8192
# bytes of SRAM, and the toolchain only warns when static data fills it. What
# static data (.data + .bss) leaves is shared by the heap and the stack, and
# the firmware allocates every screen on the heap. The static-RAM budget of
# 4096 bytes keeps at least 4096 bytes free for that. The worst case it has to
# cover is opening the video mirror: its screen object is about 2.1 KB, the
# screen being left still exists while the new one is built, and a single
# formatted log call needs roughly 600 bytes of stack.
#
# Override with FLASH_BUDGET / RAM_BUDGET in the environment.
set -eu

FLASH_BUDGET="${FLASH_BUDGET:-200000}"
RAM_BUDGET="${RAM_BUDGET:-4096}"

if [ "$#" -ne 2 ]; then
  echo "usage: $0 <path-to-avr-size> <firmware.elf>" >&2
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

line="flash ${flash} / ${FLASH_BUDGET} B, static RAM ${ram} / ${RAM_BUDGET} B ($((8192 - ram)) B left for heap and stack)"
echo "$line"
if [ -n "${GITHUB_STEP_SUMMARY:-}" ]; then
  echo "- \`$2\`: ${line}" >> "$GITHUB_STEP_SUMMARY"
fi

status=0
if [ "$flash" -gt "$FLASH_BUDGET" ]; then
  echo "ERROR: flash use exceeds the budget by $((flash - FLASH_BUDGET)) bytes." >&2
  status=1
fi
if [ "$ram" -gt "$RAM_BUDGET" ]; then
  echo "ERROR: static RAM exceeds the budget by $((ram - RAM_BUDGET)) bytes. Move tables and strings to flash (PROGMEM) before raising the budget." >&2
  status=1
fi
exit "$status"
