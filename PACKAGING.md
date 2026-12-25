# MadQt packaging and relative images

Investigation and proposal, 2026-12-14. The launcher workaround is local. The Debian package and Flatpak release changes below are proposed.

## Why images disappear

A Markdown file with eleven relative SVG links opened successfully in the Flatpak, but every image was broken. All eleven files existed next to the original document under `figures/`. The viewer had received a path like `/run/user/1000/doc/<id>/WORKSPACE-BRAINSTORM.md`. Its portal directory contained the file alone. Zero of the eleven paths resolved there.

[MainWindow.cpp](src/MainWindow.cpp) sets the Qt WebEngine base URL to the directory of the path it opens. With a single-file portal grant, an image such as `figures/overview.svg` therefore resolves inside the portal directory. PNGs and other relative resources can fail the same way. [The demo](demo/demo.md) already uses a relative SVG.

The [manifest](flatpak/org.xeyes.madqt.yml.in) grants `home:ro`. The installed application had read access to the original images. Broader permissions alone leave a portal URL pointing at the wrong directory.

The [source desktop entry](packaging/org.xeyes.madqt.desktop) uses `Exec=madqt %f`. On the affected machine Flatpak exported a launcher with `--file-forwarding` and `@@ %f @@`. This is one route to a portal path. A file picker or calling application can also supply one. The recorded path establishes the failure mode but does not identify which caller created the grant.

## Local workaround

For documents the sandbox can already read, launch with the original absolute path.

```sh
flatpak run org.xeyes.madqt "$HOME/path/to/document.md"
```

To do the same from the desktop, use a host-side override at
`~/.local/share/applications/org.xeyes.madqt.desktop`. Keep the application ID, icon and Markdown MIME association. The relevant line is

```ini
Exec=/usr/bin/flatpak run org.xeyes.madqt %f
```

Validate with `desktop-file-validate`, refresh the desktop database and rebuild the KDE service cache.
Reopen the original file. A recent-file entry containing the portal path will still point there.

Keep this override out of the packaged launcher. It shadows future exported launcher changes and can prevent opening files outside the granted directories. It also cannot recover the original path when a caller has already supplied a portal URL. To undo it, move the user override outside the applications directory and refresh the caches. Leave the system export alone.

## Regression test for both packages

1. Make a temporary folder with `demo.md` and `figures/logo.svg` using the bundled demo logo. Put `![logo](figures/logo.svg)` in the document. Include a missing image as a negative control.
2. Open the original path from a terminal, Dolphin, MadQt's Open dialog and Recent Files. Record the path received for each launch. Test the stock Flatpak export separately from the local override.
3. Confirm the real logo renders, the negative control stays missing, and editing the document preserves the image after auto-reload. An automated WebEngine test can check the first image's `naturalWidth > 0` after loading.
4. Repeat with only the Markdown file granted. If the image is inaccessible, explain how to reopen the original folder or explicitly grant access. Keep single-file viewing functional. Avoid guessing host paths or silently widening access.

## Release proposal inspired by Freewave

Freewave ships a standalone Flatpak bundle and separately maintains Debian packaging on a public `debian/latest` branch. The Flatpak release job includes the runtime repository, installs the generated bundle and checks its version. Debian builds use tagged upstream source, git-buildpackage, clean sbuild environments and lintian. OBS builds and publishes distribution-specific packages. The two channels can move independently.

### First, improve the existing Flatpak

- Keep the [CMake install target](flatpak/CMakeLists.txt) for local iteration. Add a bundle-only helper for distribution. Share the manifest with [CI](.github/workflows/flatpak.yml) and include `--runtime-repo=https://flathub.org/repo/flathub.flatpakrepo` when creating the bundle.
- Preserve the Qt WebEngine BaseApp, Rust SDK extension, pinned Corrosion source and offline Cargo sources. Regenerate the dependency list for both the app and cxxbridge tool when their lockfiles change.
- Install the exact release artifact in a clean test environment. Wire the CMake project version into the application before checking `--version`. Follow with the image test above. A version check alone misses this bug.
- Attach a versioned bundle to a tagged release. A dedicated Flatpak repository can wait until testers need automatic updates.

### Then, try one native Debian package

- Use upstream tags on `main` and a `debian/latest` packaging branch with `3.0 (quilt)`, debhelper and `debian/gbp.conf`. Keep upstream and Debian revision tags distinct. MadQt can use its existing repo without a separate snapshot repository.
- Prove an offline clean build on one target suite first. [CMake](CMakeLists.txt) can fetch Corrosion when absent, and the C++/Rust bridge needs a matching generator. Provision these and the required Rust crates before building. Check the suite's Qt Widgets, WebEngine, C++20 and Rust toolchains. Audit bundled fonts, JavaScript and Rust dependencies for source and license requirements.
- Build with git-buildpackage and sbuild, run lintian, then install on a clean target. Check Qt platform plugins, WebEngine resources, MIME registration, the demo and relative images. Test each additional suite before publishing through OBS.
- Check side-by-side behavior. The native package and Flatpak can install the same desktop ID, and a user override can mask either. Test each launcher separately before deciding how to support both.

A native package is attractive for users who routinely open local documentation trees. Keep Flatpak for portable distribution. Prioritize the installed-viewer test and offline build feasibility before expanding the release matrix.
