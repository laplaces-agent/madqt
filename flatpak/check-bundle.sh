#!/bin/sh
# Install a madqt Flatpak bundle into a throwaway user installation and check
# the installed application: its --version must match CMakeLists.txt and the
# relative image regression check must pass.
#
# Usage: flatpak/check-bundle.sh BUNDLE [PARENT_DIR]
#
# Creates a temporary home under PARENT_DIR (default: $HOME) for the
# installation, app data and image fixture. Missing runtimes can be fetched
# from the runtime repository recorded in the bundle.
set -eu

if [ "$#" -lt 1 ] || [ "$#" -gt 2 ]; then
    echo "usage: $0 BUNDLE [PARENT_DIR]" >&2
    exit 2
fi

srcdir=$(cd "$(dirname "$0")/.." && pwd)
bundle=$(cd "$(dirname "$1")" && pwd)/$(basename "$1")
app_id=org.xeyes.madqt
expected=$(sed -n 's/^project(madqt VERSION \([0-9][0-9.]*\).*/\1/p' "$srcdir/CMakeLists.txt")

parent=$(cd "${2:-$HOME}" && pwd -P)
workdir=$(mktemp -d "$parent/madqt-bundle-check.XXXXXX")
trap 'rm -rf "$workdir"' EXIT
trap 'exit 1' HUP INT TERM

# A separate per-user installation keeps the check away from whatever is
# already installed on the host and makes the install path the same as a
# user's first install of the released file.
HOME=$workdir
FLATPAK_USER_DIR=$workdir/flatpak-user
export HOME FLATPAK_USER_DIR
unset XDG_CACHE_HOME XDG_CONFIG_HOME XDG_DATA_HOME XDG_STATE_HOME

flatpak --user install --noninteractive --bundle "$bundle"

set -- timeout -k 5s 75s flatpak --user run \
    --env=QT_QPA_PLATFORM=offscreen --env=QTWEBENGINE_CHROMIUM_FLAGS=--disable-gpu
# Chromium requires this for the root user in the CI container. The app still
# runs inside Flatpak, and the change applies only to these test invocations.
if [ "$(id -u)" -eq 0 ]; then
    set -- "$@" --env=QTWEBENGINE_DISABLE_SANDBOX=1
fi
set -- "$@" "$app_id"

"$@" --version > "$workdir/version"
actual=$(cat "$workdir/version")
if [ "$actual" != "madqt $expected" ]; then
    echo "FAIL: --version printed '$actual', expected 'madqt $expected'" >&2
    exit 1
fi
echo "PASS: --version is $actual"

sh "$srcdir/tests/relative-images.sh" "$workdir/fixtures" "$srcdir/demo/logo.svg" -- "$@"
