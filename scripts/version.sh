#!/bin/sh
# Prints the firmware version, and fails when the places that state it differ.
#
#   sh scripts/version.sh            # 1.1.0
#   sh scripts/version.sh v1.1.0     # also checks a release tag against it
#
# The version is the string in M1TestHarness/globals.cpp, which the firmware
# shows, and the heading of the top entry of CHANGELOG.md. A release is cut
# from a tag "v<version>"; the release workflow passes the tag here.
set -u

cd "$(dirname "$0")/.." || exit 2

firmware="$(sed -n 's/^const char GlobalsClass::VERSION\[\] PROGMEM = "\([0-9][0-9.]*\)";.*/\1/p' \
  M1TestHarness/globals.cpp | head -n 1)"
changelog="$(sed -n 's/^## \([0-9][0-9.]*\) - .*/\1/p' CHANGELOG.md | head -n 1)"

if [ -z "$firmware" ]; then
  echo "version.sh: no VERSION in M1TestHarness/globals.cpp" >&2
  exit 1
fi
if [ "$firmware" != "$changelog" ]; then
  echo "version.sh: globals.cpp says $firmware, the top entry of CHANGELOG.md says ${changelog:-nothing}" >&2
  exit 1
fi
if [ "$#" -ge 1 ] && [ "$1" != "v$firmware" ]; then
  echo "version.sh: the tag is $1, the firmware is v$firmware" >&2
  exit 1
fi
echo "$firmware"
