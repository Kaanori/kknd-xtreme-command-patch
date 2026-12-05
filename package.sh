#!/bin/sh
# Builds version.dll and the release zip in dist/. Needs i686-w64-mingw32-gcc (mingw-w64).
set -e
cd "$(dirname "$0")"
make -C src -B
v=$(sed -n 's/^#define PATCH_VERSION "\(.*\)"/\1/p' src/einstellungen.h)
rm -rf dist && mkdir -p dist/pkg
cp src/version.dll kknd-patch.ini dist/pkg/
cp README.md dist/pkg/README.md
cp LICENSE dist/pkg/LICENSE.txt
(cd dist/pkg && zip -q -9 "../kknd-xtreme-command-patch-$v.zip" *)
sha256sum "dist/kknd-xtreme-command-patch-$v.zip"
