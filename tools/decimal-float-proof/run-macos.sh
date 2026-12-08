#!/usr/bin/env bash
set -euo pipefail

candidate=4f51c9deddf6a715ee0f7563e06658b72dad18a1
reviewed=69ea70e6ccde0981520a01e07eae88fc308d8600
proof=tools/decimal-float-proof
old="$RUNNER_TEMP/published-$reviewed"
test "$(git rev-parse HEAD^)" = "$candidate"
test "$(git rev-parse HEAD^^)" = "$reviewed"

sw_vers
uname -m
xcrun --sdk macosx --show-sdk-version
xcrun clang++ --version
version=$(printf '#include <version>\n' | xcrun clang++ -std=c++20 -dM -E -x c++ - | awk '$2 == "_LIBCPP_VERSION" { print $3 }')
test "$version" = 190102
printf '_LIBCPP_VERSION=%s\ncandidate=%s\nprevious=%s\n' "$version" "$candidate" "$reviewed"

git -c fetch.recurseSubmodules=false submodule update --init --depth 1 3rdparty/SDL2
mkdir "$old"
for path in core/libs/DecimalFloat.hpp core/libs/prx/libSceNKWebKit/CharactersToNumber.cpp; do
    git show "$reviewed:$path" > "$old/${path##*/}"
done

flags=(-std=c++20 -I core/libs -I core/libs/prx/libSceAgcDriver/Execution/include -I 3rdparty/SDL2/include)
xcrun clang++ "${flags[@]}" "$proof/setup-error.cpp" -o "$RUNNER_TEMP/setup-error"
"$RUNNER_TEMP/setup-error"

xcrun clang++ "${flags[@]}" -include "$proof/observe-fenv.hpp" "$proof/allocation.cpp" "$proof/sdl-fixture.cpp" \
    core/libs/prx/libSceNKWebKit/CharactersToNumber.cpp core/libs/prx/libSceVideoOut/src/InputMapping.cpp \
    -o "$RUNNER_TEMP/allocation"
for scenario in fsr-off fsr-on startup reload webkit embedded-nul; do
    "$RUNNER_TEMP/allocation" "$scenario" "$RUNNER_TEMP/$scenario.ini"
done

xcrun clang++ -I "$old" "${flags[@]}" "$proof/webkit-differential.cpp" "$old/CharactersToNumber.cpp" -o "$RUNNER_TEMP/old-diff"
xcrun clang++ "${flags[@]}" "$proof/webkit-differential.cpp" core/libs/prx/libSceNKWebKit/CharactersToNumber.cpp -o "$RUNNER_TEMP/new-diff"
"$RUNNER_TEMP/old-diff" > "$RUNNER_TEMP/old-diff.out"
"$RUNNER_TEMP/new-diff" > "$RUNNER_TEMP/new-diff.out"
cmp "$RUNNER_TEMP/old-diff.out" "$RUNNER_TEMP/new-diff.out"
echo "Identical WebKit decimal cases: $(wc -l < "$RUNNER_TEMP/new-diff.out")"

xcrun clang++ "${flags[@]}" -Wl,-dead_strip "$proof/headers.cpp" core/libs/prx/libSceNKWebKit/src/CacheControl.cpp core/libs/prx/libSceNKWebKit/src/ResourceResponse.cpp -o "$RUNNER_TEMP/headers"
"$RUNNER_TEMP/headers"

{
    printf '%s\n' 'namespace Pad { constexpr double MaxMouseSensitivity = 10.0; }'
    sed -n '/^double parseMouseSensitivity(/,/^int parseStickId(/p' core/libs/prx/libSceVideoOut/src/InputMapping.cpp | sed '$d'
} > "$RUNNER_TEMP/video-parsers.inc"
flags+=(-I "$RUNNER_TEMP" -I core/libs/prx/libSceNKWebKit)
xcrun clang++ "${flags[@]}" "$proof/callers.cpp" -o "$RUNNER_TEMP/callers"
"$RUNNER_TEMP/callers"
xcrun clang++ "${flags[@]}" -DEXPECT_FALLBACK "$proof/helper.cpp" -o "$RUNNER_TEMP/helper"
"$RUNNER_TEMP/helper"
