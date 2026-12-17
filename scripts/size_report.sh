#!/bin/sh
# Where the flash and the static RAM of a firmware image go, symbol by symbol, and what
# changed against an older image.
#
# Usage: scripts/size_report.sh <path-to-avr-size> <firmware.elf> [<older.elf>]
#   avr-nm is taken from beside avr-size, with its prefix and its suffix, as
#   scripts/size_check.sh takes it.
#
# Prints the largest symbols in flash and in static RAM, what the tables of virtual
# functions take of static RAM (each polymorphic class keeps one there on the AVR), every
# other symbol that the start-up copies from flash into static RAM (.data: a constant
# among them is one that PROGMEM would leave in flash), and where the flash data that
# 16-bit reads reach ends against 64 KB (scripts/size_check.sh holds it NEAR_MARGIN
# below). Given an older image, the symbols whose size changed, the largest change first.
# Reports; never fails on what it finds. CI adds it to the job's summary;
# scripts/size_check.sh is what holds the budgets.
set -eu

if [ "$#" -lt 2 ]; then
  echo "usage: $0 <path-to-avr-size> <firmware.elf> [<older.elf>]" >&2
  exit 2
fi
nm="$(dirname "$1")/$(basename "$1" | sed 's/size\(\.exe\)\{0,1\}$/nm\1/')"
elf="$2"
older="${3:-}"
top="${SIZE_REPORT_TOP:-15}"

# Size, kind and name of every symbol with a size, demangled. The numbers the compiler
# gives its copies of a function (".constprop.331", ".lto_priv.17", "cpp.o.26242") change
# from build to build; they are left out, so that a symbol is the same in two images.
symbols() {
  "$nm" -S -C --size-sort "$1" | awk '{
    size = $2; kind = $3; $1 = $2 = $3 = ""; sub(/^ +/, "")
    gsub(/\.(constprop|isra|part|lto_priv|cold)\.[0-9]+/, "")
    sub(/\.o\.[0-9]+$/, ".o")
    printf "%d %s %s\n", ("0x" size) + 0, kind, $0
  }'
}

echo "Size report: $elf"
echo
echo "Flash, the $top largest:"
symbols "$elf" | awk '$2 ~ /^[TtWw]$/' | sort -k1,1nr | head -n "$top" |
  awk '{ size = $1; $1 = $2 = ""; sub(/^ +/, ""); printf "  %7d  %s\n", size, $0 }'
echo
echo "Static RAM, the $top largest:"
symbols "$elf" | awk '$2 ~ /^[DdBb]$/' | sort -k1,1nr | head -n "$top" |
  awk '{ size = $1; $1 = $2 = ""; sub(/^ +/, ""); printf "  %7d  %s\n", size, $0 }'
echo
symbols "$elf" | awk '$2 ~ /^[DdBb]$/ && /vtable for / { total += $1; count++ }
  END { printf "Tables of virtual functions: %d B of static RAM in %d tables\n", total, count }'
echo
echo "Copied from flash into static RAM at start-up, the tables of virtual functions left out:"
symbols "$elf" | awk '$2 ~ /^[Dd]$/ && !/vtable for /' | sort -k1,1nr |
  awk '{ size = $1; $1 = $2 = ""; sub(/^ +/, ""); printf "  %7d  %s\n", size, $0 }'
# The same rule as scripts/size_check.sh's, which holds the end NEAR_MARGIN below 64 KB; an
# image without the symbol is left unsaid here, and stops the budget check there.
ctors="$("$nm" "$elf" | awk '$3 == "__ctors_start" { print $1 }')"
if [ -n "$ctors" ]; then
  end=$((0x$ctors))
  echo
  echo "Flash data that 16-bit reads reach ends at $(printf '0x%X' "$end"), $((65536 - end)) B below 64 KB"
fi

if [ -n "$older" ]; then
  echo
  echo "Changed against $older, the largest change first:"
  {
    symbols "$older" | awk '{ size = $1; $1 = ""; sub(/^ +/, ""); print "old\t" size "\t" $0 }'
    symbols "$elf" | awk '{ size = $1; $1 = ""; sub(/^ +/, ""); print "new\t" size "\t" $0 }'
  } | awk -F '\t' '{ if ($1 == "old") old[$3] += $2; else new[$3] += $2; seen[$3] = 1 }
    END {
      for (name in seen) {
        delta = new[name] - old[name]
        if (delta != 0) printf "%d\t%+d\t%s\n", (delta < 0 ? -delta : delta), delta, name
      }
    }' | sort -k1,1nr | head -n 30 | awk -F '\t' '{ printf "  %7s  %s\n", $2, $3 }'
fi
