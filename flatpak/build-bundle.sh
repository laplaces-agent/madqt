#!/bin/sh
# Build a distributable single-file Flatpak bundle of madqt.
#
# Usage: flatpak/build-bundle.sh [-o OUTPUT] [-w WORKDIR] [-- FLATPAK_BUILDER_ARGS...]
#
# Generates the manifest from flatpak/org.xeyes.madqt.yml.in, exports the
# build into a private OSTree repository and writes
# madqt-VERSION-ARCH.flatpak (or OUTPUT). The bundle records the Flathub
# runtime repository so "flatpak install" can fetch the KDE runtime itself.
# Nothing is installed. Extra arguments go to flatpak-builder, e.g.
# "-- --install-deps-from=flathub --disable-rofiles-fuse" in CI.
#
# The default WORKDIR is build/flatpak-release, which the manifest's dir
# source skips, so build state never ends up inside the application source.
set -eu

srcdir=$(cd "$(dirname "$0")/.." && pwd)
workdir=$srcdir/build/flatpak-release
output=

while [ "$#" -gt 0 ]; do
    case $1 in
        -o) output=$2; shift 2 ;;
        -w) workdir=$2; shift 2 ;;
        --) shift; break ;;
        *) echo "usage: $0 [-o OUTPUT] [-w WORKDIR] [-- FLATPAK_BUILDER_ARGS...]" >&2; exit 2 ;;
    esac
done

app_id=org.xeyes.madqt
runtime_repo=https://flathub.org/repo/flathub.flatpakrepo
version=$(sed -n 's/^project(madqt VERSION \([0-9][0-9.]*\).*/\1/p' "$srcdir/CMakeLists.txt")
arch=$(flatpak --default-arch)
if [ -z "$version" ]; then
    echo "could not read the project version from CMakeLists.txt" >&2
    exit 1
fi
: "${output:=$srcdir/build/madqt-$version-$arch.flatpak}"

mkdir -p "$workdir"
workdir=$(cd "$workdir" && pwd)
manifest=$workdir/$app_id.yml
sed "s|@CMAKE_SOURCE_DIR@|$srcdir|g" "$srcdir/flatpak/$app_id.yml.in" > "$manifest"
# The manifest references cargo-sources.json relative to itself.
cp "$srcdir/flatpak/cargo-sources.json" "$workdir/cargo-sources.json"

flatpak-builder \
    --force-clean \
    --state-dir="$workdir/state" \
    --repo="$workdir/repo" \
    "$@" \
    "$workdir/build-dir" "$manifest"

flatpak build-bundle \
    --runtime-repo="$runtime_repo" \
    "$workdir/repo" "$output" "$app_id"

echo "bundle: $output (version $version)"
