#!/usr/bin/env bash
# Builds SARGate on Ubuntu 24.04, Debian 12/13 or Raspberry Pi OS with the
# distribution's Qt 6.
#
#   packaging/linux/build_linux.sh            build (Release) into build-linux/
#   packaging/linux/build_linux.sh --deps     install build dependencies first
#   SARGATE_TESTS=1 packaging/linux/build_linux.sh   also build and run the tests
#
# The integrated modem is Dire Wolf 1.8.1 compiled in: its sources are
# fetched and patched by scripts/fetch_direwolf.sh (git and patch needed,
# and network access the first time).
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
BUILD="${BUILD_DIR:-$ROOT/build-linux}"
JOBS="$(nproc 2>/dev/null || echo 2)"

BUILD_DEPS=(
    build-essential cmake ninja-build pkg-config
    qt6-base-dev qt6-declarative-dev qt6-multimedia-dev
    qt6-tools-dev qt6-tools-dev-tools qt6-l10n-tools
    libgl1-mesa-dev libxkbcommon-dev
    libasound2-dev libudev-dev git patch
)
RUNTIME_DEPS=(
    qml6-module-qtquick qml6-module-qtquick-controls qml6-module-qtquick-layouts
    qml6-module-qtquick-window qml6-module-qtquick-templates
    qml6-module-qtqml-workerscript qt6-qpa-plugins
)

if [[ "${1:-}" == "--deps" ]]; then
    sudo apt-get update
    sudo apt-get install -y "${BUILD_DEPS[@]}" "${RUNTIME_DEPS[@]}"
fi

"$ROOT/scripts/fetch_direwolf.sh"

GENERATOR=()
if command -v ninja >/dev/null 2>&1; then
    GENERATOR=(-G Ninja)
fi

TEST_FLAG=OFF
if [[ "${SARGATE_TESTS:-0}" == "1" ]]; then
    TEST_FLAG=ON
fi

cmake -S "$ROOT" -B "$BUILD" "${GENERATOR[@]}" \
    -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_INSTALL_PREFIX=/usr \
    -DSARGATE_BUILD_TESTS="$TEST_FLAG"
cmake --build "$BUILD" -j"$JOBS"

if [[ "$TEST_FLAG" == "ON" ]]; then
    (cd "$BUILD" && ctest --output-on-failure)
fi

echo
echo "Built: $BUILD/sargate"
echo "Run it with: $BUILD/sargate"
