#!/bin/sh
# Run on Haiku from anywhere: builds from clean and writes the .hpkg into the
# directory given, or the current one.
set -e
out=$(cd "${1:-.}" && pwd)
cd "$(dirname "$0")/.."
rm -rf objects.*
make

stage=$(mktemp -d)
trap 'rm -rf "$stage"' EXIT
mkdir -p "$stage/apps" "$stage/data/deskbar/menu/Applications" \
	"$stage/documentation/packages/cdmasher"
cp -a objects.*/CDMasher "$stage/apps/"
# strip drops the resources (icon, version), so they go back in afterwards
strip "$stage/apps/CDMasher"
xres -o "$stage/apps/CDMasher" objects.*/CDMasher.rsrc
mimeset -f "$stage/apps/CDMasher"
ln -s ../../../../apps/CDMasher "$stage/data/deskbar/menu/Applications/CD Masher"
cp README.md LICENSE docs/user-guide.md docs/index.html docs/release-notes.md \
	"$stage/documentation/packages/cdmasher/"
cp -r docs/screenshots "$stage/documentation/packages/cdmasher/"
cp "/boot/system/data/licenses/GNU GPL v3" "$stage/documentation/packages/cdmasher/COPYING-GPL"
cp packaging/PackageInfo "$stage/.PackageInfo"

version=$(awk '$1 == "version" { print $2; exit }' packaging/PackageInfo)
package create -C "$stage" "$out/cdmasher-$version-x86_64.hpkg"
