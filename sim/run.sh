#!/bin/sh
# Builds the simulated bench and runs scenarios on the firmware image.
#
#   sh sim/run.sh                       every scenario in sim/scenarios
#   sh sim/run.sh short                 the short set (sim/scenarios/short)
#   sh sim/run.sh path/to/a.scn ...     these scenarios
#   sh sim/run.sh -v ...                with the monitors' report
#   sh sim/run.sh -l ...                with the whole serial log
#
# The firmware image is .pio/build/mega2560/firmware.hex, or the file named by
# FIRMWARE_HEX. Build it first: pio run -e mega2560
set -eu

cd "$(dirname "$0")/.."
hex="${FIRMWARE_HEX:-.pio/build/mega2560/firmware.hex}"
if [ ! -f "$hex" ]; then
  echo "No firmware image at $hex (pio run -e mega2560, or set FIRMWARE_HEX)." >&2
  exit 2
fi
if [ ! -f sim/build/simavr/libsimavr.a ]; then
  sh sim/build_simavr.sh
fi

# The bench is rebuilt when one of its sources or a board model is newer.
bench=sim/build/bench
if [ ! -x "$bench" ] || [ -n "$(find sim/bench.cpp sim/Bench.h sim/Monitors.h sim/Trace.h test/support/boardsim \
  -newer "$bench" -print 2>/dev/null | head -n 1)" ]; then
  c++ -std=gnu++11 -O2 -Wall -Wextra -Werror \
    -I sim -isystem sim/build/simavr/include -I test/support \
    sim/bench.cpp sim/build/simavr/libsimavr.a -o "$bench"
fi

# -v and -l go on to the bench (see sim/bench.cpp).
options=""
while [ "${1:-}" = "-v" ] || [ "${1:-}" = "-l" ]; do
  options="$options $1"
  shift
done
if [ "$#" -eq 0 ]; then
  set -- sim/scenarios/short/*.scn sim/scenarios/long/*.scn
elif [ "$1" = "short" ]; then
  set -- sim/scenarios/short/*.scn
fi
# shellcheck disable=SC2086
exec "$bench" "$hex" "$@" $options
