# PlatformIO extra script for [env:native_asan]: the sanitizers have to be
# named when the test programs are linked as well as when they are compiled,
# and build_flags reach only the compiler.
Import("env")  # noqa: F821 - provided by PlatformIO

env.Append(LINKFLAGS=["-fsanitize=address,undefined"])  # noqa: F821
