#ifndef BUILD_ID_H
#define BUILD_ID_H

// HARNESS_BUILD_ID and HARNESS_LIBRARY_ID (config.h), for globals.cpp alone.
// Each comes from the command line, or from the header that
// scripts/build_id.py generates for a PlatformIO build - which defines each
// only where the command line did not - or is "dev" and "unknown". A header
// of its own, so that one file includes the generated one, which changes
// with every commit. scripts/test_build_id.py runs it through a
// preprocessor.
#if defined(__has_include)
#if __has_include(<harness_build_id.h>)
#include <harness_build_id.h>
#endif
#endif

#ifndef HARNESS_BUILD_ID
#define HARNESS_BUILD_ID "dev"
#endif
#ifndef HARNESS_LIBRARY_ID
#define HARNESS_LIBRARY_ID "unknown"
#endif

#endif  // BUILD_ID_H
