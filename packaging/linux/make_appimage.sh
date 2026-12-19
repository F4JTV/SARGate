#!/usr/bin/env bash
# Builds a portable SARGate AppImage: dist/SARGate-<version>-<arch>.AppImage
#
# By default the build runs in a container (Docker or Podman) based on an old
# distribution, which is what makes the AppImage run on most Linux systems:
#   x86_64   AlmaLinux 8 + Qt 6.8 LTS (official binaries)  ->  glibc 2.28+
#   aarch64  Debian 12 + its Qt 6.4                         ->  glibc 2.36+
# The container image is built on the first run (about 1.5 GB to download)
# and reused afterwards. Qt, its Multimedia plugins and the QML modules are
# bundled; audio goes through the PulseAudio / PipeWire server of the system.
#
# --native skips the container and uses this machine's Qt and compiler. It is
# quicker, but the AppImage then needs a system at least as recent as this one.
#
# Usage: packaging/linux/make_appimage.sh [options]
#   --native               build on this machine instead of in a container
#   --qmake PATH           qmake of the Qt to bundle (--native; default: $QMAKE,
#                          then qmake6 / qmake from PATH)
#   --arch ARCH            x86_64 or aarch64 (default: this machine). Another
#                          architecture needs qemu-user-static (binfmt) and is slow.
#   --base NAME            container base: almalinux8 (x86_64 only) or debian12
#   --qt-version X.Y.Z     Qt version of the almalinux8 image: 6.8.x or 6.9.x
#                          (default 6.8.3; Qt 6.10+ binaries need glibc 2.34)
#   --engine NAME          docker or podman (default: the one installed)
#   --rebuild-image        rebuild the container image
#   --clean                start from an empty build directory
#   --stage-only           stop before linuxdeploy (inspect the AppDir)
#   -h, --help             show this help
#
# linuxdeploy and linuxdeploy-plugin-qt ("continuous" releases) are downloaded
# once into build-appimage-<arch>-tools/. For offline builds, set LINUXDEPLOY_DIR
# to a directory holding linuxdeploy-<arch>.AppImage and
# linuxdeploy-plugin-qt-<arch>.AppImage.
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
SCRIPT_REL="packaging/linux/make_appimage.sh"
DIST="$ROOT/dist"

die() { echo "error: $*" >&2; exit 1; }
log() { printf '\n==> %s\n' "$*"; }
usage() { sed -n '2,/^set -euo/p' "$ROOT/$SCRIPT_REL" | sed -e '$d' -e 's/^# \{0,1\}//'; }

MODE=container
ARCH="$(uname -m)"
BASE=""
QT_VERSION="6.8.3"
ENGINE=""
QMAKE_BIN="${QMAKE:-}"
CLEAN=0
STAGE_ONLY=0
REBUILD_IMAGE=0

while [[ $# -gt 0 ]]; do
    case "$1" in
        --native)        MODE=native ;;
        --qmake)         QMAKE_BIN="${2:?--qmake needs a path}"; shift ;;
        --arch)          ARCH="${2:?--arch needs a value}"; shift ;;
        --base)          BASE="${2:?--base needs a value}"; shift ;;
        --qt-version)    QT_VERSION="${2:?--qt-version needs a value}"; shift ;;
        --engine)        ENGINE="${2:?--engine needs a value}"; shift ;;
        --rebuild-image) REBUILD_IMAGE=1 ;;
        --clean)         CLEAN=1 ;;
        --stage-only)    STAGE_ONLY=1 ;;
        -h|--help)       usage; exit 0 ;;
        *)               die "unknown option '$1' (see --help)" ;;
    esac
    shift
done

case "$ARCH" in
    x86_64|amd64)  ARCH=x86_64;  PLATFORM=linux/amd64 ;;
    aarch64|arm64) ARCH=aarch64; PLATFORM=linux/arm64 ;;
    *) die "unsupported architecture '$ARCH' (x86_64 or aarch64)" ;;
esac

VERSION="$(sed -n 's/^[[:space:]]*VERSION[[:space:]]\+\([0-9.]\+\).*/\1/p' "$ROOT/CMakeLists.txt" | head -1)"
[[ -n "$VERSION" ]] || die "cannot read the project version from CMakeLists.txt"
APPIMAGE="$DIST/SARGate-$VERSION-$ARCH.AppImage"

# Highest symbol version of a family (GLIBC, GLIBCXX) needed by the ELF files
# of a directory, i.e. the oldest library the target system may have.
required_version() {
    local dir="$1" family="$2"
    command -v objdump >/dev/null 2>&1 || return 0
    find "$dir" -type f \( -name '*.so*' -o -perm -u+x \) -print0 \
        | xargs -0 objdump -T 2>/dev/null \
        | grep -o "${family}_[0-9][0-9.]*" | sed "s/^${family}_//" \
        | sort -uV | tail -n 1 || true
}

fetch() {
    local url="$1" out="$2"
    if command -v curl >/dev/null 2>&1; then
        curl -fL --retry 3 --progress-bar -o "$out.part" "$url"
    elif command -v wget >/dev/null 2>&1; then
        wget -q --show-progress -O "$out.part" "$url"
    else
        die "curl or wget is needed to download $url"
    fi
    mv "$out.part" "$out"
    chmod +x "$out"
}

# --------------------------------------------------------------------------
# Container build: prepares the image, then runs this script with --native
# inside it, on the same source tree.
# --------------------------------------------------------------------------
container_build() {
    if [[ -z "$BASE" ]]; then
        [[ "$ARCH" == x86_64 ]] && BASE=almalinux8 || BASE=debian12
    fi
    local build_args=()
    case "$BASE" in
        almalinux8) [[ "$ARCH" == x86_64 ]] \
                        || die "the official Qt arm64 binaries need glibc 2.39: use --base debian12"
                    # Official Qt binaries: 6.8/6.9 need glibc 2.28, 6.10+ need 2.34.
                    [[ "$QT_VERSION" =~ ^6\.[89]\. ]] \
                        || die "--qt-version $QT_VERSION: AlmaLinux 8 (glibc 2.28) runs Qt 6.8.x or 6.9.x only"
                    IMAGE="sargate-appimage:almalinux8-qt$QT_VERSION-$ARCH"
                    build_args=(--build-arg "QT_VERSION=$QT_VERSION") ;;
        debian12)   IMAGE="sargate-appimage:debian12-$ARCH" ;;
        *) die "unknown base '$BASE' (almalinux8 or debian12)" ;;
    esac
    local dockerfile="$ROOT/packaging/linux/appimage/Dockerfile.$BASE"

    if [[ -z "$ENGINE" ]]; then
        if command -v podman >/dev/null 2>&1; then ENGINE=podman
        elif command -v docker >/dev/null 2>&1; then ENGINE=docker
        else die "Docker or Podman is needed (or use --native, see --help)"
        fi
    fi
    command -v "$ENGINE" >/dev/null 2>&1 || die "'$ENGINE' not found"
    "$ENGINE" info >/dev/null 2>&1 \
        || die "'$ENGINE info' failed: is the daemon running and are you allowed to use it?"

    local platform_args=()
    if [[ "$ARCH" != "$(uname -m | sed 's/arm64/aarch64/')" ]]; then
        echo "note: building $ARCH on $(uname -m) through QEMU emulation, expect it to be slow" >&2
        platform_args=(--platform "$PLATFORM")
    fi

    if [[ $REBUILD_IMAGE == 1 ]] || ! "$ENGINE" image inspect "$IMAGE" >/dev/null 2>&1; then
        log "Building container image $IMAGE"
        "$ENGINE" build "${platform_args[@]}" "${build_args[@]}" \
            -t "$IMAGE" -f "$dockerfile" "$ROOT/packaging/linux/appimage"
    fi

    # Build tree and AppImage must belong to the calling user, not to root.
    # Rootless engines already map container root to that user.
    local user_args=()
    if [[ "$ENGINE" == podman \
          && "$("$ENGINE" info --format '{{.Host.Security.Rootless}}' 2>/dev/null)" == true ]]; then
        user_args=(--userns=keep-id)
    elif [[ "$ENGINE" == docker ]] \
          && "$ENGINE" info --format '{{.SecurityOptions}}' 2>/dev/null | grep -q rootless; then
        user_args=()
    else
        user_args=(--user "$(id -u):$(id -g)")
    fi

    local inner=(--native --arch "$ARCH")
    [[ $CLEAN == 1 ]] && inner+=(--clean)
    [[ $STAGE_ONLY == 1 ]] && inner+=(--stage-only)

    log "Building SARGate $VERSION in $IMAGE"
    "$ENGINE" run --rm "${platform_args[@]}" "${user_args[@]}" \
        -v "$ROOT:/src:z" -w /src \
        -e HOME=/tmp \
        -e SARGATE_APPIMAGE_FLAVOR="$BASE" \
        "$IMAGE" bash "/src/$SCRIPT_REL" "${inner[@]}"
}

# --------------------------------------------------------------------------
# Native build: compiles SARGate, installs it into an AppDir, then lets
# linuxdeploy and its Qt plugin bundle Qt and package the AppImage.
# --------------------------------------------------------------------------
native_build() {
    local host_arch
    host_arch="$(uname -m | sed 's/arm64/aarch64/')"
    [[ "$ARCH" == "$host_arch" ]] \
        || die "--native builds for this machine only ($host_arch); drop --native to use a container"

    local flavor="${SARGATE_APPIMAGE_FLAVOR:-native}"
    local work="$ROOT/build-appimage-$ARCH-$flavor"
    local build="$work/build"
    local appdir="$work/AppDir"
    local tools="$ROOT/build-appimage-$ARCH-tools"

    # ---- Qt ----
    if [[ -z "$QMAKE_BIN" ]]; then
        QMAKE_BIN="${SARGATE_QMAKE:-}"
    fi
    if [[ -z "$QMAKE_BIN" ]]; then
        QMAKE_BIN="$(command -v qmake6 || command -v qmake || true)"
    fi
    [[ -n "$QMAKE_BIN" && -x "$QMAKE_BIN" ]] \
        || die "qmake not found: pass --qmake /path/to/Qt/bin/qmake (Ubuntu: apt install qt6-base-dev)"

    local qt_version qt_prefix qt_libs qt_qml qt_plugins qt_libexecs qt_bins
    qt_version="$("$QMAKE_BIN" -query QT_VERSION)"
    qt_prefix="$("$QMAKE_BIN" -query QT_INSTALL_PREFIX)"
    qt_libs="$("$QMAKE_BIN" -query QT_INSTALL_LIBS)"
    qt_qml="$("$QMAKE_BIN" -query QT_INSTALL_QML)"
    qt_plugins="$("$QMAKE_BIN" -query QT_INSTALL_PLUGINS)"
    qt_libexecs="$("$QMAKE_BIN" -query QT_INSTALL_LIBEXECS)"
    qt_bins="$("$QMAKE_BIN" -query QT_INSTALL_BINS)"
    [[ "$qt_version" == 6.* ]] || die "$QMAKE_BIN is Qt $qt_version, Qt 6 is required"
    echo "Qt $qt_version from $qt_prefix"

    local missing=()
    [[ -x "$qt_libexecs/qmlimportscanner" || -x "$qt_bins/qmlimportscanner" ]] \
        || missing+=("qmlimportscanner")
    [[ -f "$qt_plugins/platforms/libqxcb.so" ]] || missing+=("platforms/libqxcb.so")
    local m
    for m in QtQuick/Controls/Fusion QtQuick/Layouts; do
        [[ -d "$qt_qml/$m" ]] || missing+=("QML module $m")
    done
    [[ -d "$qt_plugins/multimedia" ]] || missing+=("Qt Multimedia plugins (plugins/multimedia)")
    if [[ ${#missing[@]} -gt 0 ]]; then
        printf 'missing: %s\n' "${missing[@]}" >&2
        die "incomplete Qt installation. On Ubuntu/Debian: sudo apt install qt6-base-dev \
qt6-declarative-dev qt6-declarative-dev-tools qt6-multimedia-dev qt6-tools-dev \
qt6-l10n-tools qml6-module-qtquick-controls qml6-module-qtquick-layouts \
qt6-qpa-plugins libxcb-cursor0"
    fi

    # ---- Build and install into the AppDir ----
    if [[ $CLEAN == 1 ]]; then
        rm -rf "$build"
    fi
    local generator=()
    command -v ninja >/dev/null 2>&1 && generator=(-G Ninja)

    # The integrated modem: Dire Wolf 1.8.1 sources, fetched and patched once
    # (kept in external/direwolf, so a container build reuses a host fetch).
    log "Dire Wolf sources"
    "$ROOT/scripts/fetch_direwolf.sh"

    log "Configuring"
    cmake -S "$ROOT" -B "$build" "${generator[@]}" \
        -DCMAKE_BUILD_TYPE=Release \
        -DCMAKE_INSTALL_PREFIX=/usr \
        -DCMAKE_PREFIX_PATH="$qt_prefix" \
        -DSARGATE_BUILD_TESTS=OFF

    log "Building"
    cmake --build "$build" -j"$(nproc 2>/dev/null || echo 2)"

    log "Installing into $appdir"
    # linuxdeploy is not idempotent (AppRun wrapping): always start afresh.
    rm -rf "$appdir"
    DESTDIR="$appdir" cmake --install "$build" --strip

    # Only the xcb platform plugin is bundled; Wayland desktops run SARGate
    # through XWayland. A QT_QPA_PLATFORM=wayland inherited from the session
    # would otherwise ask for a plugin the AppImage does not have.
    mkdir -p "$appdir/apprun-hooks"
    cat > "$appdir/apprun-hooks/sargate-platform.sh" <<'EOF'
# SARGate ships the xcb platform plugin only (XWayland on Wayland desktops).
case "${QT_QPA_PLATFORM:-}" in
    ""|*wayland*) export QT_QPA_PLATFORM=xcb ;;
esac
EOF

    # QML module qmlimportscanner cannot find in qml/: the Fusion style is
    # selected at run time (main.cpp).
    local qml_extra="$work/qml-extra"
    mkdir -p "$qml_extra"
    cat > "$qml_extra/BundledImports.qml" <<'EOF'
import QtQuick
import QtQuick.Controls.Fusion

Item {}
EOF

    if [[ $STAGE_ONLY == 1 ]]; then
        log "AppDir ready (--stage-only): $appdir"
        return 0
    fi

    # ---- linuxdeploy ----
    tools="${LINUXDEPLOY_DIR:-$tools}"
    local linuxdeploy="$tools/linuxdeploy-$ARCH.AppImage"
    local plugin_qt="$tools/linuxdeploy-plugin-qt-$ARCH.AppImage"
    mkdir -p "$tools"
    if [[ ! -x "$linuxdeploy" ]]; then
        log "Downloading linuxdeploy"
        fetch "https://github.com/linuxdeploy/linuxdeploy/releases/download/continuous/linuxdeploy-$ARCH.AppImage" \
            "$linuxdeploy"
    fi
    if [[ ! -x "$plugin_qt" ]]; then
        log "Downloading linuxdeploy-plugin-qt"
        fetch "https://github.com/linuxdeploy/linuxdeploy-plugin-qt/releases/download/continuous/linuxdeploy-plugin-qt-$ARCH.AppImage" \
            "$plugin_qt"
    fi

    log "Bundling Qt and packaging the AppImage"
    echo "(\"Missing qml module: SARGate.Backend\" is expected: that module is built into sargate)"
    mkdir -p "$DIST"
    rm -f "$APPIMAGE"
    (
        cd "$work"
        # No FUSE in containers: the tools unpack themselves instead.
        export APPIMAGE_EXTRACT_AND_RUN=1
        # The binaries are already stripped (cmake --install --strip); the
        # strip shipped with linuxdeploy chokes on recent toolchains' output.
        export NO_STRIP=1
        # linuxdeploy looks for linuxdeploy-plugin-qt-*.AppImage in PATH.
        export PATH="$tools:$PATH"
        export QMAKE="$QMAKE_BIN"
        # linuxdeploy resolves the libraries of usr/bin/sargate before the Qt
        # plugin runs. The installed binary has no RUNPATH to a Qt outside the
        # system directories (e.g. /opt/qt), so it must be on the search path.
        export LD_LIBRARY_PATH="$qt_libs${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
        export QML_SOURCES_PATHS="$ROOT/qml:$qml_extra"
        export LDAI_OUTPUT="$APPIMAGE"
        export LINUXDEPLOY_OUTPUT_VERSION="$VERSION"
        "$linuxdeploy" --appdir "$appdir" \
            --executable "$appdir/usr/bin/sargate" \
            --desktop-file "$appdir/usr/share/applications/sargate.desktop" \
            --icon-file "$appdir/usr/share/icons/hicolor/256x256/apps/sargate.png" \
            --plugin qt \
            --output appimage
    )
    [[ -f "$APPIMAGE" ]] || die "linuxdeploy did not produce $APPIMAGE"
    chmod +x "$APPIMAGE"

    local glibc glibcxx
    glibc="$(required_version "$appdir" GLIBC)"
    glibcxx="$(required_version "$appdir" GLIBCXX)"

    log "Done"
    echo "AppImage : ${APPIMAGE#"$ROOT"/} ($(du -h "$APPIMAGE" | cut -f1))"
    echo "Qt       : $qt_version"
    [[ -n "$glibc" ]] && echo "Requires : glibc >= $glibc${glibcxx:+, libstdc++ with GLIBCXX_$glibcxx}"
    echo
    echo "Audio input goes through the PulseAudio / PipeWire server of the target system."
}

if [[ "$MODE" == container ]]; then
    container_build
else
    native_build
fi
