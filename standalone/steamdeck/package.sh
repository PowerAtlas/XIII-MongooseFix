#!/usr/bin/env bash
# package.sh <XIIISteamDeckFix.asi> <Ultimate ASI Loader dinput8.dll> <version> <output folder>
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
name=XIII-SteamDeckFix-$3
stage=$(mktemp -d); trap 'rm -rf -- "${stage:?}"' EXIT
mkdir -p "$stage/$name/system/plugins"
cp "$1" "$stage/$name/system/plugins/XIIISteamDeckFix.asi"
cp "$2" "$stage/$name/system/dinput8.dll"
cp "$here/system/plugins/XIIISteamDeckFix.ini" "$stage/$name/system/plugins/"
cp "$here/README.md" "$here/../../LICENSE" "$here/../../LICENSE-Loader.txt" "$stage/$name/"
install -m 755 "$here/install.sh" "$stage/$name/install.sh"
tar -C "$stage" --owner=0 --group=0 -czf "$4/$name.tar.gz" "$name"
(cd "$4" && sha256sum "$name.tar.gz" > "$name.tar.gz.sha256")
echo "$4/$name.tar.gz"
