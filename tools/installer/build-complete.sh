#!/usr/bin/env bash
# Build the two manifest-bound installers from an approved private staging tree.
set -euo pipefail
work=$(realpath "${1:?private work directory required}")
plugin=$(realpath "${2:?Win32 release ASI required}")
repo=$(cd "$(dirname "$0")/../.." && pwd)
cd "$repo"
[[ "$work/" != "$repo/"* ]] || exit 1
package="$work/Complete"
test -z "$(find "$package" -mindepth 1 -maxdepth 1 ! -name data -print -quit)"
pin=$(python3 tools/installer/complete.py "$work" "$plugin")
export XIII_RC3_SHA256="$pin"
export CARGO_TARGET_DIR="${CARGO_TARGET_DIR:-$work/target}"
source tools/installer/targets.sh
cp "$CARGO_TARGET_DIR/x86_64-unknown-linux-musl/release/rc3" "$package/XIIIMongooseFix-Installer-Linux"
cp "$CARGO_TARGET_DIR/x86_64-pc-windows-gnullvm/release/rc3.exe" "$package/XIIIMongooseFix-Installer-Windows.exe"
cp LICENSE LICENSE-Loader.txt README.md CHANGELOG.md "$package/"
mkdir -p "$package/docs/screenshots" "$package/standalone/steamdeck" "$package/tools/installer"
cp docs/screenshots/*.png "$package/docs/screenshots/"
cp standalone/steamdeck/README.md "$package/standalone/steamdeck/"
cp tools/installer/BUILD.md "$package/tools/installer/"
echo "Manifest $pin"
