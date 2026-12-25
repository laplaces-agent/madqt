#!/bin/sh
# Regression check for relative image resolution.
#
# Usage: relative-images.sh PARENT_DIR LOGO_SVG -- COMMAND [ARGS...]
#
# Creates a fresh fixture directory under PARENT_DIR holding doc.md with one
# image that exists (figures/logo.svg, a copy of LOGO_SVG) and one that does
# not (figures/missing.svg), runs "COMMAND [ARGS...] --check-images doc.md"
# and checks that the real image decoded and the negative control did not.
# Only the fixture directory this script creates is removed afterwards.
#
# COMMAND can be a build-tree binary, "madqt" from a native package, or
# "flatpak run org.xeyes.madqt". For Flatpak, PARENT_DIR must be somewhere
# the sandbox can read (the manifest grants home:ro, not the host /tmp).
set -eu

if [ "$#" -lt 4 ] || [ "$3" != "--" ]; then
    echo "usage: $0 PARENT_DIR LOGO_SVG -- COMMAND [ARGS...]" >&2
    exit 2
fi

parent=$1
logo=$2
shift 3

mkdir -p "$parent"
fixture=$(mktemp -d "$(cd "$parent" && pwd)/relative-images.XXXXXX")
trap 'rm -rf "$fixture"' EXIT INT TERM

# The viewer prints file:// URLs; keep the path free of characters that would
# be percent-encoded so it can be compared literally.
case $fixture in
    *[!A-Za-z0-9/._+-]*)
        echo "fixture path $fixture contains characters this check cannot compare" >&2
        exit 2
        ;;
esac

mkdir "$fixture/figures"
cp "$logo" "$fixture/figures/logo.svg"
cat > "$fixture/doc.md" <<'EOF'
# Relative images

![logo](figures/logo.svg)

![negative control](figures/missing.svg)
EOF

: "${QT_QPA_PLATFORM:=offscreen}"
export QT_QPA_PLATFORM

status=0
output=$("$@" --check-images "$fixture/doc.md") || status=$?
printf '%s\n' "$output"
if [ "$status" -ne 0 ]; then
    echo "FAIL: viewer exited with status $status" >&2
    exit 1
fi

fail=0
pass() { echo "PASS: $1"; }
failed() { echo "FAIL: $1" >&2; fail=1; }

if printf '%s\n' "$output" | grep -Fqx "base file://$fixture/"; then
    pass "base URL is the document's own directory"
else
    failed "base URL is the document's own directory"
fi

image_state() {
    printf '%s\n' "$output" | awk -v src="$1" '$1 == "image" && $3 == src { print $2 }'
}
if [ "$(image_state figures/logo.svg)" = ok ]; then
    pass "relative SVG renders"
else
    failed "relative SVG renders"
fi
if [ "$(image_state figures/missing.svg)" = missing ]; then
    pass "missing image stays missing"
else
    failed "missing image stays missing"
fi

status=0
"$@" --check-images "$fixture/absent.md" >/dev/null 2>&1 || status=$?
if [ "$status" -eq 3 ]; then
    pass "missing input exits with status 3"
else
    failed "missing input exits with status 3 (got $status)"
fi

exit "$fail"
