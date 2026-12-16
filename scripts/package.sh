#!/usr/bin/env bash
# Zips an installed build: scripts/package.sh <install dir> <name>  ->  build/dist/expclient-cppwinrt-<version>-<name>.zip
# (expcat.exe in bin/, the headers in include/, the README, the changelog and the licenses).
set -euo pipefail
cd "$(dirname "$0")/.."
dir=${1:?usage: scripts/package.sh <install dir> <name>}
name=${2:?usage: scripts/package.sh <install dir> <name>}
version=$(cat VERSION)
base="expclient-cppwinrt-$version-$name"
stage="build/stage-$name/$base"
rm -rf "build/stage-$name"
mkdir -p "$stage" build/dist
cp -r "$dir"/bin "$dir"/include "$stage/"
cp -r examples "$stage/"
cp README.md CHANGELOG.md LICENSING.md LICENSE-MIT LICENSE-LGPL-2.1-or-later LICENSE-GPL-2.0-or-later "$stage/"
archive="$PWD/build/dist/$base.zip"
rm -f "$archive"
(cd "build/stage-$name" && cmake -E tar cf "$archive" --format=zip "$base")
ls -l "$archive"
echo "PASS $archive"
