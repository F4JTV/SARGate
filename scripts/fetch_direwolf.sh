#!/usr/bin/env bash
#
# Fetch the Dire Wolf sources the integrated modem is built from, and apply
# the patches in patches/direwolf.  The tree lands in external/direwolf (or
# in $DIREWOLF_DIR).  Safe to run again: a tree of the right version is
# kept and patches already applied are skipped; a tree of another version
# in external/direwolf is replaced.
#
#   DIREWOLF_REF   git tag or branch to check out, default 1.8.1
#   DIREWOLF_REPO  repository, default https://github.com/wb2osz/direwolf.git
#   DIREWOLF_DIR   destination, default external/direwolf
#
# Needs git and patch.  On Windows, run it from Git Bash or MSYS2
# (build_windows.bat does).
#
# The embedding layer comes from AX25Chess; patch 0003 is SARGate's own.
# SPDX-License-Identifier: GPL-2.0-or-later

set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
DEFAULT_DEST="$ROOT/external/direwolf"
DEST="${DIREWOLF_DIR:-$DEFAULT_DEST}"
REF="${DIREWOLF_REF:-1.8.1}"
REPO="${DIREWOLF_REPO:-https://github.com/wb2osz/direwolf.git}"

tree_version() {
    local f="$1/CMakeLists.txt" major minor patch
    major="$(sed -n 's/^set(direwolf_VERSION_MAJOR "\([0-9]*\)").*/\1/p' "$f")"
    minor="$(sed -n 's/^set(direwolf_VERSION_MINOR "\([0-9]*\)").*/\1/p' "$f")"
    patch="$(sed -n 's/^set(direwolf_VERSION_PATCH "\([0-9]*\)").*/\1/p' "$f")"
    echo "${major}.${minor}.${patch:-0}"
}

# What version a tag stands for: 1.8 -> 1.8.0, 1.8.1 -> 1.8.1.  Branches
# (dev, master) have no fixed version and are never compared.
wanted_version=""
if [[ "$REF" =~ ^[0-9]+\.[0-9]+(\.[0-9]+)?$ ]]; then
    wanted_version="$REF"
    [[ "$REF" =~ ^[0-9]+\.[0-9]+$ ]] && wanted_version="$REF.0"
fi

if [ -e "$DEST/src/direwolf.h" ] && [ -n "$wanted_version" ]; then
    have="$(tree_version "$DEST")"
    if [ "$have" != "$wanted_version" ]; then
        if [ "$DEST" = "$DEFAULT_DEST" ]; then
            echo "Dire Wolf $have in $DEST, $wanted_version wanted: fetching it again"
            rm -rf "$DEST"
        else
            echo "ERROR: $DEST holds Dire Wolf $have, not $wanted_version." >&2
            echo "       Point DIREWOLF_DIR at a $wanted_version tree, or set DIREWOLF_REF=$have." >&2
            exit 1
        fi
    fi
fi

if [ -e "$DEST/src/direwolf.h" ]; then
    echo "Dire Wolf sources already present in $DEST"
else
    # The folder exists in the source archive with a README in it, and git
    # refuses to clone into a folder that is not empty: anything there that
    # is not a Dire Wolf tree goes.
    if [ -d "$DEST" ]; then
        echo "Removing $DEST (no Dire Wolf sources in it)"
        rm -rf "$DEST"
    fi
    echo "Cloning $REPO ($REF) into $DEST"
    git -c advice.detachedHead=false clone --depth 1 --branch "$REF" "$REPO" "$DEST"
fi

cd "$DEST"
for p in "$ROOT"/patches/direwolf/*.patch; do
    name="$(basename "$p")"
    if patch -p1 -N -s --dry-run < "$p" >/dev/null 2>&1; then
        echo "Applying $name"
        patch -p1 -N -s --no-backup-if-mismatch < "$p"
    elif patch -p1 -R -s --dry-run < "$p" >/dev/null 2>&1; then
        echo "Already applied: $name"
    else
        echo "ERROR: $name does not apply to the sources in $DEST" >&2
        echo "       (expected Dire Wolf $REF; set DIREWOLF_REF if you meant another version)" >&2
        exit 1
    fi
done

if ! grep -q tq_term src/tq.h || ! grep -q AUDIO_IN_TYPE_NULL src/audio.h; then
    echo "ERROR: patch markers missing after applying patches" >&2
    exit 1
fi

echo "Dire Wolf $(tree_version "$DEST") ready in $DEST"
