#!/usr/bin/env bash
# XIII Steam Deck Fix: install.sh [--uninstall] [game folder]
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
remove=0; game=""
for arg in "$@"; do
    case $arg in --uninstall) remove=1 ;; *) game=$arg ;; esac
done
finish() { echo; echo "$1"; [ -t 0 ] && read -rp "Enter ... " _; exit "$2"; }

if [ -z "$game" ]; then
    shopt -s nullglob
    for library in "$HOME/.local/share/Steam" "$HOME/.steam/steam" /run/media/*/ /run/media/*/*/ /run/media/*/*/SteamLibrary /run/media/*/SteamLibrary; do
        if [ -f "$library/steamapps/common/XIII - Classic/system/XIII.exe" ]; then
            game="$library/steamapps/common/XIII - Classic"; break
        fi
    done
fi
[ -f "$game/system/XIII.exe" ] || finish "XIII nicht gefunden / not found. Usage: ./install.sh \"/path/to/XIII - Classic\"" 1
if pgrep -x XIII.exe >/dev/null; then finish "Bitte XIII zuerst schliessen / close XIII first." 1; fi

system=$game/system
loader=$system/dinput8.dll
if [ $remove = 1 ]; then
    rm -f -- "$system/plugins/XIIISteamDeckFix.asi" "$system/plugins/XIIISteamDeckFix.ini" "$system/plugins/XIIISteamDeckFix.log"
    # Our loader goes too, unless another plugin still needs it.
    if [ -z "$(find "$system" -maxdepth 2 -iname '*.asi' -print -quit)" ] && cmp -s "$here/system/dinput8.dll" "$loader"; then
        rm -f -- "$loader"
    fi
    finish "Entfernt. Startoption in Steam loeschen / Removed. Clear the launch options in Steam." 0
fi

if [ -e "$system/plugins/XIIIMongooseFix.asi" ]; then
    finish "Der Mongoose Fix ist schon installiert, dieser Fix ist nur fuer das Original / Mongoose Fix is installed, nothing to do." 1
fi
mkdir -p "$system/plugins"
# A loader that is already there belongs to another mod and loads our plugin just as well.
[ -e "$loader" ] || cp -- "$here/system/dinput8.dll" "$loader"
cp -- "$here/system/plugins/XIIISteamDeckFix.asi" "$system/plugins/"
[ -e "$system/plugins/XIIISteamDeckFix.ini" ] || cp -- "$here/system/plugins/XIIISteamDeckFix.ini" "$system/plugins/"
echo "Installiert / installed: $game"
echo
echo "Steam > XIII > Eigenschaften > Startoptionen / Properties > Launch Options:"
finish '    WINEDLLOVERRIDES="dinput8=n,b" %command%' 0
