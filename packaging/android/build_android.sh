#!/usr/bin/env bash
# Builds the SARGate APK (arm64-v8a) with Qt for Android, on Linux.
#
# The integrated modem is Dire Wolf 1.8.1 compiled in, with Oboe for the
# audio (fetched by CMake from GitHub) and the USB host API for the PTT:
# network access is needed for the first build (git and patch too).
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
command -v git >/dev/null 2>&1 || die "git is required to fetch Dire Wolf (sudo apt install git)"
command -v patch >/dev/null 2>&1 || die "patch is required (sudo apt install patch)"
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

"$ROOT/scripts/fetch_direwolf.sh" || die "Could not fetch or patch the Dire Wolf sources"

# The manifest: Qt's own template for this Qt version, generated on every run
# so it never lags behind the Qt installed, completed with what CMake has no
# property for:
#  - the foreground service (android/src/org/sargate/app/KeepAliveService.java)
#    that keeps the 406 MHz receiver, the integrated modem and APRS-IS going
#    with the screen off, declared with every type it may pick at run time;
#  - android.app.background_running = true: otherwise Qt suspends its event
#    loop when the activity leaves the screen, timers and sockets included;
#  - the USB host feature (optional) for the PTT through a CM108 sound card
#    or a USB serial adapter.
# The permissions themselves come from CMakeLists.txt (qt_add_android_permission).
TEMPLATE="$QT_ANDROID/src/android/templates/AndroidManifest.xml"
GENERATED="$ROOT/android/AndroidManifest.xml"
rm -f "$GENERATED"
[[ -f "$TEMPLATE" ]] || die "Qt's manifest template not found at $TEMPLATE"
python3 - "$TEMPLATE" "$GENERATED" <<'PYEOF2'
import re, sys
import xml.etree.ElementTree as ET
template, target = sys.argv[1], sys.argv[2]
text = open(template, encoding="utf-8").read()
activity_end = re.search(r'^([ \t]*)</activity>', text, re.M)
if activity_end is None:
    sys.exit("no </activity> in the template")
indent = activity_end.group(1) + "    "
bg = re.compile(r'(<meta-data\s+android:name="android.app.background_running"\s+android:value=")false(")', re.S)
if bg.search(text):
    text = bg.sub(r'\1true\2', text)
else:
    insert = (f"{indent}<!-- Added by build_android.sh: keep the Qt event loop running off screen. -->\n"
              f'{indent}<meta-data android:name="android.app.background_running" android:value="true"/>\n')
    text = text[:activity_end.start()] + insert + text[activity_end.start():]
app_end = re.search(r'^([ \t]*)</application>', text, re.M)
if app_end is None:
    sys.exit("no </application> in the template")
indent = app_end.group(1) + "    "
service = (f"{indent}<!-- Added by build_android.sh: the foreground service of KeepAliveService.java. -->\n"
           f'{indent}<service android:name="org.sargate.app.KeepAliveService" android:exported="false"\n'
           f'{indent}         android:foregroundServiceType="microphone|specialUse|dataSync">\n'
           f'{indent}    <property android:name="android.app.PROPERTY_SPECIAL_USE_FGS_SUBTYPE"\n'
           f'{indent}              android:value="Cospas-Sarsat 406 MHz distress beacon receiver and amateur radio APRS gateway kept running with the screen off"/>\n'
           f'{indent}</service>\n')
text = text[:app_end.start()] + service + text[app_end.start():]
app_start = re.search(r'^([ \t]*)<application\b', text, re.M)
if app_start is None:
    sys.exit("no <application> in the template")
indent = app_start.group(1)
feature = (f"{indent}<!-- Added by build_android.sh: USB host, for the PTT (not required). -->\n"
           f'{indent}<uses-feature android:name="android.hardware.usb.host" android:required="false"/>\n')
text = text[:app_start.start()] + feature + text[app_start.start():]
ET.fromstring(text.encode("utf-8"))
open(target, "w", encoding="utf-8").write(text)
PYEOF2
echo "Manifest: Qt's template + service, background running, USB host -> android/AndroidManifest.xml"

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
