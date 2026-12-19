#!/usr/bin/env bash
# Builds SARGate and packages it as a .deb named after the distribution it was
# built on, e.g.
#   dist/sargate_1.0.0_ubuntu24.04_amd64.deb
#   dist/sargate_1.0.0_debian12_amd64.deb
#   dist/sargate_1.0.0_raspios12_arm64.deb      (Raspberry Pi OS Bookworm, 64-bit)
#   dist/sargate_1.0.0_raspios12_armhf.deb      (Raspberry Pi OS Bookworm, 32-bit)
# Build on the distribution you target: the package depends on its Qt 6.
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
BUILD="${BUILD_DIR:-$ROOT/build-linux}"
DIST="$ROOT/dist"

VERSION="$(sed -n 's/^[[:space:]]*VERSION[[:space:]]\+\([0-9.]\+\).*/\1/p' "$ROOT/CMakeLists.txt" | head -1)"
ARCH="$(dpkg --print-architecture)"

# Distribution tag: ID + VERSION_ID from os-release, "raspios" on Raspberry Pi OS.
# Read in a subshell: os-release also defines VERSION.
DISTRO="linux"
if [[ -r /etc/os-release ]]; then
    OS_ID="$(. /etc/os-release && echo "${ID:-linux}")"
    OS_VERSION_ID="$(. /etc/os-release && echo "${VERSION_ID:-}")"
    DISTRO="${OS_ID}${OS_VERSION_ID}"
    if [[ -f /etc/rpi-issue || "$OS_ID" == "raspbian" ]]; then
        DISTRO="raspios${OS_VERSION_ID}"
    fi
fi
DISTRO="$(echo "$DISTRO" | tr '[:upper:]' '[:lower:]' | tr -cd 'a-z0-9.+-')"

PKG="sargate_${VERSION}_${DISTRO}_${ARCH}"
STAGE="$BUILD/deb/$PKG"

BUILD_DIR="$BUILD" "$ROOT/packaging/linux/build_linux.sh"

rm -rf "$STAGE"
DESTDIR="$STAGE" cmake --install "$BUILD" --strip

# Shared-library dependencies of the binary, as computed by dpkg.
SHLIBS=""
if command -v dpkg-shlibdeps >/dev/null 2>&1; then
    TMP="$(mktemp -d)"
    mkdir -p "$TMP/debian"
    printf 'Source: sargate\n\nPackage: sargate\nArchitecture: any\n' > "$TMP/debian/control"
    SHLIBS="$(cd "$TMP" && dpkg-shlibdeps -O "$STAGE/usr/bin/sargate" 2>/dev/null | sed -n 's/^shlibs:Depends=//p')"
    rm -rf "$TMP"
fi
if [[ -z "$SHLIBS" ]]; then
    SHLIBS="libqt6core6t64 | libqt6core6, libqt6gui6t64 | libqt6gui6, libqt6network6t64 | libqt6network6, \
libqt6qml6, libqt6quick6, libqt6quickcontrols2-6, libqt6multimedia6, libasound2t64 | libasound2, libudev1"
fi

# Loaded at run time, so dpkg-shlibdeps cannot see them.
EXTRA="qml6-module-qtquick, qml6-module-qtquick-controls, qml6-module-qtquick-layouts, \
qml6-module-qtquick-window, qml6-module-qtquick-templates, qml6-module-qtqml-workerscript, qt6-qpa-plugins"

SIZE_KB="$(du -sk "$STAGE" | cut -f1)"
mkdir -p "$STAGE/DEBIAN" "$STAGE/usr/share/doc/sargate"
cat > "$STAGE/DEBIAN/control" <<EOF
Package: sargate
Version: $VERSION
Section: hamradio
Priority: optional
Architecture: $ARCH
Installed-Size: $SIZE_KB
Depends: $SHLIBS, $EXTRA
Recommends: pulseaudio-utils | pipewire-pulse
Maintainer: SARGate contributors <sargate@localhost>
Description: Cospas-Sarsat 406 MHz beacon decoder and APRS gateway
 Decodes first-generation Cospas-Sarsat 406 MHz distress beacons (EPIRB, ELT,
 PLB) from receiver audio: FM Biphase-L and PM +/-1.1 rad, NFM or USB audio.
 The position of each decoded beacon is sent as an APRS object on the air,
 through the integrated modem (Dire Wolf 1.8.1 built in, PTT by VOX, serial
 RTS/DTR or CM108 GPIO) or an external TNC program (KISS TCP or AGWPE), and/or
 to APRS-IS.
EOF

# Reload the udev rules, so a CM108 sound card plugged in after the
# installation gets the PTT permissions at once.
cat > "$STAGE/DEBIAN/postinst" <<'EOF'
#!/bin/sh
set -e
if [ "$1" = "configure" ] && command -v udevadm >/dev/null 2>&1; then
    udevadm control --reload-rules >/dev/null 2>&1 || true
    udevadm trigger --subsystem-match=hidraw >/dev/null 2>&1 || true
fi
exit 0
EOF
chmod 0755 "$STAGE/DEBIAN/postinst"

cat > "$STAGE/usr/share/doc/sargate/copyright" <<EOF
Format: https://www.debian.org/doc/packaging-manuals/copyright-format/1.0/
Upstream-Name: SARGate

Files: *
Copyright: SARGate contributors
License: GPL-3.0-or-later
 On Debian systems the full text is in /usr/share/common-licenses/GPL-3.

Files: integrated modem (Dire Wolf 1.8.1, https://github.com/wb2osz/direwolf)
Copyright: John Langner, WB2OSZ, and the Dire Wolf contributors
License: GPL-2.0-or-later
 On Debian systems the full text is in /usr/share/common-licenses/GPL-2.
EOF

mkdir -p "$DIST"
dpkg-deb --build --root-owner-group "$STAGE" "$DIST/$PKG.deb"
echo
echo "Package: $DIST/$PKG.deb"
echo "Install: sudo apt install $DIST/$PKG.deb"
