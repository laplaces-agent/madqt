# MadQt on Open Build Service

The `madqt` package lives in the private `home:bsdf:madqt` project on `api.opensuse.org`. The `Debian_Unstable` repository uses `Debian:Next/standard` on `x86_64`, which produces Debian `amd64` packages. Repository publishing is disabled.

[Project metadata](obs-project-meta.xml), [package metadata](obs-package-meta.xml), and [build configuration](obs-prjconf) record the settings applied to OBS. The build configuration inherits Debian's defaults. Keep any future OBS dependency-provider preferences there.

## Stage a source package

Use the Debian source package built from the upstream tag and packaging branch as described in [README.source](../debian/README.source). MadQt's source upload consists of the `.dsc` and the four archives listed in it. The vendor and Corrosion archives supply the inputs needed for the offline build. OBS builds the `.deb` from these sources.

```sh
osc checkout home:bsdf:madqt madqt -o build/obs/madqt
```

Copy the `.dsc` and its four archives into that checkout. For the initial 0.1.0 package, verify what is staged and have OBS resolve the build dependencies:

```sh
cd build/obs/madqt
osc add madqt_0.1.0-1.dsc madqt_0.1.0-1.debian.tar.xz \
    madqt_0.1.0.orig.tar.xz madqt_0.1.0.orig-vendor.tar.xz \
    madqt_0.1.0.orig-corrosion.tar.xz
osc status
osc buildinfo Debian_Unstable x86_64 madqt_0.1.0-1.dsc
```

`buildinfo` sends the `.dsc` to the resolver and leaves the source revision untouched. Committing the checkout to OBS submits the source archives and queues a build. Review its status and log through OBS before changing publication settings.

```sh
osc results home:bsdf:madqt madqt
osc remotebuildlog home:bsdf:madqt madqt Debian_Unstable x86_64
```
