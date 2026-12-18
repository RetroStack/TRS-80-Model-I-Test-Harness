#!/bin/sh
# Builds the simulated bench and runs scenarios on the firmware image.
#
#   sh sim/run.sh                       every scenario in sim/scenarios
#   sh sim/run.sh short                 the short set (sim/scenarios/short)
#   sh sim/run.sh long                  the long set (sim/scenarios/long)
#   sh sim/run.sh oled                  the scenarios written for the OLED
#                                       images too (below)
#   sh sim/run.sh path/to/a.scn ...     these scenarios
#   sh sim/run.sh -v ...                with the monitors' report
#   sh sim/run.sh -l ...                with the whole serial log
#   sh sim/run.sh -L ...                each scenario's whole log in sim/build/logs
#   sh sim/run.sh -T <folder> ...       each scenario's trace of every line of
#                                       the cable, and its log, in the folder:
#                                       to compare two images (sim/bench.cpp)
#   sh sim/run.sh --build               only build the bench
#   sh sim/run.sh --hex                 only say which image a run takes, and
#                                       print its path (sim/selftest.sh)
#
# -v, -l, -L, -T, --build and --hex may stand anywhere. The firmware image is the
# file named by FIRMWARE_HEX. Without it, it is PlatformIO's: that of
# mega2560_ci (the library at its pinned commit) when it is the only one or
# the newer, else that of mega2560 (your library checkout) - build it first,
# pio run -e mega2560_ci. The first line names the image, the environment it
# was built in and when. The bench's exit status is 0 when every scenario
# passed or was skipped, 1 when one failed and 2 when it could not start -
# simavr or the bench not built, or no image, included.
#
# HARNESS_DISPLAY names the image's display, as config.h and
# scripts/size_check.sh name it: on an OLED image, SSD1306 or SH1106, the
# bench takes the steps marked "oled" and the oled figure of "ram used
# below", and the firmware has to say it drives that panel (sim/bench.cpp).
# Without it the image is taken for a colour panel's. The OLED images run
# the oled set, e.g.
#   HARNESS_DISPLAY=SH1106 FIRMWARE_HEX=build/arduino/M1TestHarness.ino.hex \
#     sh sim/run.sh oled
set -eu

cd "$(dirname "$0")/.."

# The oled set: the scenarios written for both kinds of panel, whose 128x64
# steps are marked "oled" and whose "ram used below" gives an oled figure.
oled_set="sim/scenarios/short/ram-mirror-report.scn sim/scenarios/short/ram-ledger-report.scn sim/scenarios/short/ledger-revd-report.scn sim/scenarios/short/stored-results-kept.scn sim/scenarios/short/memory-viewers.scn sim/scenarios/short/welcome-menu-small.scn sim/scenarios/short/shield-test-small.scn sim/scenarios/short/keyboard.scn sim/scenarios/short/verdicts-before-pages.scn sim/scenarios/short/menu-notices.scn"

# -v, -l, -L and -T go on to the bench (see sim/bench.cpp); short, long and oled name the sets.
options=""
scenarios=""
build_only=false
hex_only=false
trace_folder=""
folder_next=false
for argument in "$@"; do
  if [ "$folder_next" = true ]; then
    trace_folder="$argument"
    folder_next=false
    continue
  fi
  case "$argument" in
    -v | -l | -L) options="$options $argument" ;;
    -T) folder_next=true ;;
    --build) build_only=true ;;
    --hex) hex_only=true ;;
    short) scenarios="$scenarios $(echo sim/scenarios/short/*.scn)" ;;
    long) scenarios="$scenarios $(echo sim/scenarios/long/*.scn)" ;;
    oled) scenarios="$scenarios $oled_set" ;;
    -*)
      echo "run.sh: unknown option $argument (-v, -l, -L, -T <folder>, --build, --hex)" >&2
      exit 2
      ;;
    *) scenarios="$scenarios $argument" ;;
  esac
done
if [ "$folder_next" = true ]; then
  echo "run.sh: -T wants the folder to write the traces to" >&2
  exit 2
fi

# The firmware image (see above): sets hex, and env to the PlatformIO
# environment that built it, or nothing when the path does not say. Exits 2
# when there is no image.
firmware_image() {
  chosen=""
  if [ -n "${FIRMWARE_HEX:-}" ]; then
    hex="$FIRMWARE_HEX"
  else
    hex=.pio/build/mega2560_ci/firmware.hex
    own=.pio/build/mega2560/firmware.hex
    if [ -f "$own" ] && { [ ! -f "$hex" ] || [ "$own" -nt "$hex" ]; }; then
      hex="$own"
    elif [ -f "$hex" ] && [ -f "$own" ]; then
      chosen=", newer than mega2560's"
    elif [ -f "$hex" ]; then
      chosen=", the only image PlatformIO has built"
    fi
  fi
  case "$hex" in
    .pio/build/*/firmware.hex | */.pio/build/*/firmware.hex)
      env="$(basename "$(dirname "$hex")")"
      ;;
    *) env="" ;;
  esac
  if [ ! -f "$hex" ]; then
    echo "No firmware image at $hex (pio run -e mega2560_ci, or set FIRMWARE_HEX)." >&2
    exit 2
  fi
}

# What a run says first about its image, and a warning when a source is newer.
report_image() {
  if [ -n "$env" ]; then
    echo "Firmware image $hex ($env$chosen), built $(date -r "$hex" '+%Y-%m-%d %H:%M:%S')"
  else
    echo "Firmware image $hex, built $(date -r "$hex" '+%Y-%m-%d %H:%M:%S')"
  fi
  newer="$(find M1TestHarness src -type f -newer "$hex" -print 2>/dev/null | head -n 1)"
  if [ -n "$newer" ]; then
    rebuild="rebuild it"
    if [ -n "$env" ]; then
      rebuild="rebuild it (pio run -e $env)"
    fi
    echo "warning: $newer is newer than the image; $rebuild" >&2
  fi
}

# --hex: the image a run would take, said on stderr and its path on stdout.
if [ "$hex_only" = true ]; then
  firmware_image
  report_image >&2
  echo "$hex"
  exit 0
fi

# simavr is built again when it is missing or pinned to another commit.
wanted="$(sed -n 's/^SIMAVR_COMMIT="\([0-9a-f]*\)".*/\1/p' sim/build_simavr.sh)"
built="$(cat sim/build/simavr/COMMIT 2>/dev/null || true)"
if [ ! -f sim/build/simavr/libsimavr.a ] || [ "$built" != "$wanted" ]; then
  sh sim/build_simavr.sh || exit 2
fi

# The bench is rebuilt when one of its sources or a board model is newer.
bench=sim/build/bench
if [ ! -x "$bench" ] || [ -n "$(find sim/bench.cpp sim/*.h test/support/boardsim \
  M1TestHarness/EiWriteList.h sim/build/simavr/libsimavr.a -newer "$bench" -print 2>/dev/null |
  head -n 1)" ]; then
  # CXXFLAGS adds to the flags, e.g. for a check with the sanitizers, which
  # stop at their first report as [env:native_asan]'s do:
  #   CXXFLAGS="-fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer" \
  #     sh sim/run.sh --build
  # (without -fno-sanitize-recover=all the undefined-behaviour sanitizer
  # prints its report and the bench runs on, and can still exit 0; a bench
  # built so stays until a source changes: remove sim/build/bench to go back).
  c++ -std=gnu++11 -O2 -Wall -Wextra -Werror ${CXXFLAGS:-} \
    -I sim -isystem sim/build/simavr/include -I test/support -I M1TestHarness \
    sim/bench.cpp sim/build/simavr/libsimavr.a -o "$bench" || exit 2
fi

if [ "$build_only" = true ]; then
  exit 0
fi

firmware_image
report_image

# The display the bench judges the image as (above); a name config.h does
# not have would be taken for a colour panel's without a word.
display="${HARNESS_DISPLAY:-}"
if [ -n "$display" ] && ! grep -qF "#define HARNESS_DISPLAY_$display " M1TestHarness/config.h; then
  echo "run.sh: HARNESS_DISPLAY=$display is not a display of M1TestHarness/config.h" >&2
  exit 2
fi

if [ -z "$scenarios" ]; then
  scenarios="$(echo sim/scenarios/short/*.scn sim/scenarios/long/*.scn)"
fi
# shellcheck disable=SC2086
exec "$bench" "$hex" $scenarios $options ${trace_folder:+-T} ${trace_folder:+"$trace_folder"}
