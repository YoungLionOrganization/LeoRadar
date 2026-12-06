#!/usr/bin/env bash
# Configure, build, test and run without relying on an existing CMake cache.
set -euo pipefail
root="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
build="${LEORADAR_BUILD_DIR:-$root/build}"
jobs="${LEORADAR_BUILD_JOBS:-2}"
run=true
tests=true
for arg in "$@"; do
    case "$arg" in
        --no-run) run=false ;;
        --no-tests) tests=false ;;
        --help|-h)
            echo "Usage: bash build.sh [--no-run] [--no-tests]"
            echo "LEORADAR_BUILD_DIR and LEORADAR_BUILD_JOBS override build directory and parallelism."
            exit 0 ;;
        *) echo "Unknown option: $arg" >&2; exit 2 ;;
    esac
done
for tool in cmake ctest; do
    command -v "$tool" >/dev/null || { echo "Missing $tool. See docs/installation.md." >&2; exit 1; }
done
[[ "$jobs" =~ ^[1-9][0-9]*$ ]] || { echo "LEORADAR_BUILD_JOBS must be a positive integer." >&2; exit 2; }
# An existing cache owns its generator. Never silently delete a user's build.
generator=()
if [[ ! -f "$build/CMakeCache.txt" ]] && command -v ninja >/dev/null; then
    generator=(-G Ninja)
fi
testing=ON
if ! $tests; then testing=OFF; fi
cmake -S "$root" -B "$build" "${generator[@]}" -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING="$testing"
cmake --build "$build" --config Release --parallel "$jobs"
if $tests; then
    ctest --test-dir "$build" -C Release --output-on-failure --no-tests=error
fi
if $run; then
    if [[ -x "$build/leoradar" ]]; then exec "$build/leoradar"; fi
    if [[ -x "$build/Release/leoradar" ]]; then exec "$build/Release/leoradar"; fi
    if [[ -x "$build/leoradar.app/Contents/MacOS/leoradar" ]]; then exec "$build/leoradar.app/Contents/MacOS/leoradar"; fi
    if [[ -x "$build/Release/leoradar.app/Contents/MacOS/leoradar" ]]; then exec "$build/Release/leoradar.app/Contents/MacOS/leoradar"; fi
    echo "Application executable not found in $build. Use --no-run and consult the build output." >&2
    exit 1
fi
