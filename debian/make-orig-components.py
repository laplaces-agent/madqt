#!/usr/bin/python3
"""Create the vendor and corrosion component tarballs for madqt.

Usage: debian/make-orig-components.py VERSION OUTDIR
           [--crate-cache DIR] [--corrosion-src DIR]

Writes OUTDIR/madqt_VERSION.orig-vendor.tar.xz and
OUTDIR/madqt_VERSION.orig-corrosion.tar.xz for the 3.0 (quilt) source
package. dpkg-source unpacks them into vendor/ and corrosion/ at the top of
the source tree, where debian/rules points Cargo and CMake for a build that
needs no network.

vendor/ holds every crate listed in flatpak/cargo-sources.json: the union of
rust/Cargo.lock and cxxbridge-cmd's own lockfile, which Corrosion needs to
build cxxbridge with "cargo install --locked". Each .crate is checked against
the sha256 recorded there, so both channels build from the same crates.
Crates are downloaded from static.crates.io unless --crate-cache names a
directory that already holds NAME-VERSION.crate files (for example
~/.cargo/registry/cache/index.crates.io-*).

corrosion/ is the Corrosion commit pinned in CMakeLists.txt, exported from
--corrosion-src (a git checkout containing that commit) or cloned from
GitHub.
"""

import argparse
import hashlib
import io
import json
import os
import pathlib
import re
import shutil
import subprocess
import sys
import tarfile
import tempfile
import urllib.request

SRCDIR = pathlib.Path(__file__).resolve().parent.parent
CORROSION_URL = "https://github.com/corrosion-rs/corrosion.git"
VENDOR_PREFIX = "cargo/vendor/"


def corrosion_commit():
    text = (SRCDIR / "CMakeLists.txt").read_text()
    match = re.search(r"GIT_TAG\s+([0-9a-f]{40})", text)
    if not match:
        sys.exit("no pinned Corrosion GIT_TAG in CMakeLists.txt")
    return match.group(1)


def fetch_crate(url, sha256, cache):
    name = url.rsplit("/", 1)[1]
    data = None
    if cache is not None and (cache / name).is_file():
        data = (cache / name).read_bytes()
    else:
        with urllib.request.urlopen(url) as response:
            data = response.read()
    digest = hashlib.sha256(data).hexdigest()
    if digest != sha256:
        sys.exit(f"{name}: sha256 {digest} does not match {sha256}")
    return data


def safe_extract(archive, destination):
    """Unpack a .crate, whose single top directory becomes destination."""
    with tarfile.open(fileobj=archive, mode="r:gz") as tar:
        members = tar.getmembers()
        tops = {pathlib.PurePosixPath(m.name).parts[0] for m in members}
        if len(tops) != 1:
            sys.exit(f"unexpected crate layout in {destination.name}")
        staging = destination.parent / (destination.name + ".unpack")
        tar.extractall(staging, filter="data")
        (staging / tops.pop()).rename(destination)
        staging.rmdir()


def build_vendor(root, cache):
    entries = json.loads((SRCDIR / "flatpak/cargo-sources.json").read_text())
    vendor = root / "vendor"
    vendor.mkdir()
    count = 0
    for entry in entries:
        dest = entry["dest"]
        if not dest.startswith(VENDOR_PREFIX):
            continue
        target = vendor / dest[len(VENDOR_PREFIX):]
        if entry["type"] == "archive":
            data = fetch_crate(entry["url"], entry["sha256"], cache)
            safe_extract(io.BytesIO(data), target)
            count += 1
        elif entry["type"] == "inline":
            target.mkdir(parents=True, exist_ok=True)
            (target / entry["dest-filename"]).write_text(entry["contents"])
        else:
            sys.exit(f"unsupported source type {entry['type']} for {dest}")
    return count


def build_corrosion(root, source):
    commit = corrosion_commit()
    with tempfile.TemporaryDirectory(dir=root) as clone:
        if source is None:
            subprocess.run(["git", "clone", "--quiet", "--filter=blob:none",
                            "--no-checkout", CORROSION_URL, clone], check=True)
            source = clone
        archive = subprocess.run(
            ["git", "-C", str(source), "archive", "--format=tar",
             "--prefix=corrosion/", commit],
            check=True, stdout=subprocess.PIPE).stdout
        subprocess.run(["tar", "-x", "-C", str(root)], input=archive, check=True)
    return commit


def source_date_epoch():
    """SOURCE_DATE_EPOCH, else the time of the checked-out commit."""
    if "SOURCE_DATE_EPOCH" in os.environ:
        return os.environ["SOURCE_DATE_EPOCH"]
    return subprocess.run(["git", "-C", str(SRCDIR), "log", "-1", "--format=%ct"],
                          check=True, stdout=subprocess.PIPE, text=True).stdout.strip()


def write_tarball(root, top, output):
    # Deterministic: sorted names, fixed owner, every mtime clamped to one date.
    subprocess.run(
        ["tar", "--sort=name", "--owner=0", "--group=0", "--numeric-owner",
         f"--mtime=@{source_date_epoch()}", "--format=gnu", "-cJf", str(output),
         "-C", str(root), top],
        check=True, env={**os.environ, "XZ_OPT": "-6"})


def main():
    parser = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    parser.add_argument("version")
    parser.add_argument("outdir", type=pathlib.Path)
    parser.add_argument("--crate-cache", type=pathlib.Path)
    parser.add_argument("--corrosion-src", type=pathlib.Path)
    args = parser.parse_args()

    args.outdir.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=args.outdir) as work:
        root = pathlib.Path(work)
        crates = build_vendor(root, args.crate_cache)
        commit = build_corrosion(root, args.corrosion_src)
        for component in ("vendor", "corrosion"):
            output = args.outdir / f"madqt_{args.version}.orig-{component}.tar.xz"
            write_tarball(root, component, output)
            print(output)
    print(f"{crates} crates vendored; Corrosion {commit}")


if __name__ == "__main__":
    main()
