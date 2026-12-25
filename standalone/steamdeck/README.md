# XIII Steam Deck Fix

Makes the unmodified Steam version of XIII (2003) usable on the Steam Deck. It contains only the input
part of the Mongoose Fix. If you use the full Mongoose Fix, you do not need this; it switches itself off.

## Deutsch

1. XIII einmal starten und wieder schließen. Dann in den Desktop-Modus wechseln und dieses Archiv entpacken.
2. `install.sh` ausführen (Rechtsklick, „In Konsole ausführen“). Das Skript findet das Spiel auch auf der SD-Karte.
3. In Steam: XIII, Zahnrad, Eigenschaften, Allgemein, Startoptionen. Diese Zeile eintragen:

   `WINEDLLOVERRIDES="dinput8=n,b" %command%`

4. Fertig. Das Standard-Layout funktioniert. Empfohlen ist die Controller-Vorlage „Gamepad“ oder „Gamepad mit
   Maus-Trackpad“, weil der linke Stick dann analog arbeitet.

Im Menü: A bestätigt, B geht zurück, Steuerkreuz oder linker Stick wählt aus. Beim ersten Start zweimal A
drücken, dann ist das Profil „XIII“ angelegt. Für einen eigenen Namen Steam + X drücken und tippen.
Tippen auf den Bildschirm trifft die Menüpunkte nicht, das Trackpad schon.

Entfernen: `./install.sh --uninstall` und die Startoption löschen.

## English

1. Start XIII once and close it. Switch to desktop mode and extract this archive.
2. Run `install.sh`. It also finds the game on an SD card. You can pass the game folder as an argument.
3. Set the launch options of XIII in Steam to `WINEDLLOVERRIDES="dinput8=n,b" %command%`.
4. The default layout works. The "Gamepad" or "Gamepad with Mouse Trackpad" template is recommended, for analog movement.

In menus A confirms, B goes back, the d-pad or left stick moves. On first start press A twice to create a profile.
Remove it with `./install.sh --uninstall` and clear the launch options.

## What it changes

- Menus accept the keys Steam's default Deck layout sends (space, E, WASD). The game wants Enter, which that layout does not have.
- Full XInput support with vibration; the PC version has none that works.
- Sticks together with gyro, trackpad or mouse, without movement dropping out.
- Raw mouse input with a steady speed. Settings are in `system/plugins/XIIISteamDeckFix.ini`.

Tested in a simulated Deck (gamescope at 1280x800, Proton 11, Steam's virtual controller ids), not yet on real hardware.
The log is `system/plugins/XIIISteamDeckFix.log`.
