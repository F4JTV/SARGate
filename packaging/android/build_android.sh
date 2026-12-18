#!/usr/bin/env bash
# Builds the SARGate APK (arm64-v8a) with Qt for Android, on Linux.
#
# Required (environment or defaults below):
#   QT_ANDROID        Qt for Android kit with Qt Multimedia,
#                     e.g. ~/Qt/6.8.3/android_arm64_v8a
#   QT_HOST           matching desktop Qt, e.g. ~/Qt/6.8.3/gcc_64
#   ANDROID_SDK_ROOT  Android SDK (platform 34 + build-tools)
#   ANDROID_NDK_ROOT  NDK version required by your Qt release
#   JAVA_HOME         JDK 17
#
# Signing (optional): QT_ANDROID_KEYSTORE_PATH, QT_ANDROID_KEYSTORE_ALIAS,
# QT_ANDROID_KEYSTORE_STORE_PASS, QT_ANDROID_KEYSTORE_KEY_PASS.
# Without them the APK is signed with the Android debug key
# (~/.android/debug.keystore, created if missing) so it can be installed.
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
BUILD="${BUILD_DIR:-$ROOT/build-android}"
DIST="$ROOT/dist"

QT_ANDROID="${QT_ANDROID:-$HOME/Qt/6.8.3/android_arm64_v8a}"
QT_HOST="${QT_HOST:-$(dirname "$QT_ANDROID")/gcc_64}"
ANDROID_SDK_ROOT="${ANDROID_SDK_ROOT:-$HOME/Android/Sdk}"
ANDROID_NDK_ROOT="${ANDROID_NDK_ROOT:-}"

die() { echo "[ERROR] $*" >&2; exit 1; }

[[ -x "$QT_ANDROID/bin/qt-cmake" ]] || die "Qt for Android not found in $QT_ANDROID (set QT_ANDROID)"
[[ -d "$QT_ANDROID/lib/cmake/Qt6Multimedia" ]] || die "Qt Multimedia is missing from $QT_ANDROID (add it with the Qt Maintenance Tool)"
[[ -d "$QT_HOST" ]] || die "Desktop Qt not found in $QT_HOST (set QT_HOST)"
[[ -d "$ANDROID_SDK_ROOT" ]] || die "Android SDK not found in $ANDROID_SDK_ROOT (set ANDROID_SDK_ROOT)"
if [[ -z "$ANDROID_NDK_ROOT" ]]; then
    # Newest NDK installed in the SDK
    ANDROID_NDK_ROOT="$(ls -d "$ANDROID_SDK_ROOT"/ndk/* 2>/dev/null | sort -V | tail -1 || true)"
fi
[[ -d "$ANDROID_NDK_ROOT" ]] || die "Android NDK not found (set ANDROID_NDK_ROOT)"
command -v ninja >/dev/null 2>&1 || die "ninja is required (sudo apt install ninja-build)"
command -v keytool >/dev/null 2>&1 || die "keytool not found: install a JDK 17 and set JAVA_HOME"

if [[ -z "${QT_ANDROID_KEYSTORE_PATH:-}" ]]; then
    KS="$HOME/.android/debug.keystore"
    if [[ ! -f "$KS" ]]; then
        mkdir -p "$(dirname "$KS")"
        keytool -genkeypair -keystore "$KS" -storepass android -alias androiddebugkey \
            -keypass android -keyalg RSA -keysize 2048 -validity 10000 \
            -dname "CN=Android Debug,O=Android,C=US"
    fi
    export QT_ANDROID_KEYSTORE_PATH="$KS"
    export QT_ANDROID_KEYSTORE_ALIAS=androiddebugkey
    export QT_ANDROID_KEYSTORE_STORE_PASS=android
    export QT_ANDROID_KEYSTORE_KEY_PASS=android
    echo "Signing with the Android debug key ($KS)"
fi

VERSION="$(sed -n 's/^[[:space:]]*VERSION[[:space:]]\+\([0-9.]\+\).*/\1/p' "$ROOT/CMakeLists.txt" | head -1)"
echo "SARGate $VERSION - Qt: $QT_ANDROID - NDK: $ANDROID_NDK_ROOT"

"$QT_ANDROID/bin/qt-cmake" -S "$ROOT" -B "$BUILD" -G Ninja \
    -DCMAKE_BUILD_TYPE=Release \
    -DQT_HOST_PATH="$QT_HOST" \
    -DANDROID_SDK_ROOT="$ANDROID_SDK_ROOT" \
    -DANDROID_NDK_ROOT="$ANDROID_NDK_ROOT" \
    -DQT_ANDROID_SIGN_APK=ON

cmake --build "$BUILD" --target apk

APK="$(find "$BUILD" -name '*.apk' -path '*release*' -printf '%T@ %p\n' | sort -n | tail -1 | cut -d' ' -f2-)"
[[ -n "$APK" ]] || die "No APK produced"
mkdir -p "$DIST"
OUT="$DIST/SARGate-$VERSION-android-arm64-v8a.apk"
cp "$APK" "$OUT"

# The microphone permission must be in the manifest (Qt Multimedia adds it).
if command -v aapt >/dev/null 2>&1; then
    aapt dump permissions "$OUT" | grep -q RECORD_AUDIO \
        || echo "[WARNING] RECORD_AUDIO is not in the APK manifest: audio capture will fail"
fi
echo
echo "APK: $OUT"
echo "Install: adb install -r \"$OUT\""
