#!/usr/bin/env bash
set -euo pipefail
uname -m
sw_vers
xcrun clang++ --version
scratch="$(mktemp -d)"
flags=(-std=c++23 -arch x86_64 -O3 -DNDEBUG -ffunction-sections -fdata-sections -Wl,-dead_strip -Icore/libs)
sources=(core/libs/prx/libc/src/Strings.cpp tools/strtod-native-proof/copy-out.cpp)
xcrun clang++ "${flags[@]}" "${sources[@]}" tools/strtod-native-proof/observe.cpp -o "$scratch/observe"
"$scratch/observe"
xcrun clang++ "${flags[@]}" "${sources[@]}" core/libs/tests/GuestStrtodSubnormal.cpp -o "$scratch/project-test"
"$scratch/project-test"
