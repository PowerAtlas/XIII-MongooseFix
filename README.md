# XIII · Mongoose Fix for the original PC game

## Complete Edition v2.3.17

[**Downloads for Windows and Linux**](https://github.com/PowerAtlas/XIII-MongooseFix/releases) · [Installation](#install-complete) · [Plugin only](#install-update-or-remove)

For the original 2003 **XIII – Classic** on Steam. Complete includes a Win32 plugin, both texture libraries, 76 enhanced models, campaign artwork, ammunition icons and native installers for Windows and Linux. It requires your own unmodified Steam installation. Original game archives, saves, replacement movies and SDL3 are excluded.

Choose **Complete** for the full graphics and campaign update. The source download and plugin-only ZIP do not contain the artwork, camera frames or level patches. The three SSH1 consoles now use their own camera views. The other screens show animated barriers. The update also covers the armory, kitchen, control room, lift, Bateau costumes and wall phone. The release plugin does not save camera test images.

![Classic and generated Plain Rock laundry and electrical textures, original at left within each pair](docs/screenshots/texture-comparison.png)

*Plain Rock texture sheets. Each pair shows the Classic asset first, then the replacement shipped in Complete. These are texture previews before in-game lighting.*

![Janet and La Mangouste with original and enhanced mesh density](docs/screenshots/mesh-comparison.png)

*Model previews in matching poses. Janet goes from 990 to 1,890 triangles and La Mangouste from 984 to 1,884. Toggle Enhanced Models in Graphics to compare in game.*

### Install Complete

1. Close XIII and back up your installation and saves. Start from a clean Steam copy. If you have the small plugin ZIP installed, remove its three files first and restore any originals. Use the matching uninstaller for earlier content packs. The installer refuses conflicting mods.
2. Download `SHA256SUMS` and **all three numbered parts** of `XIII-MongooseFix-Complete-v2.3.17.7z`. Verify and extract them once outside the game directory using the instructions below. Allow at least 35 GB free in addition to the downloads for extraction and installation.
3. Open a terminal in the extracted **Complete** directory, beside `rc3.json`, eight numbered `patch-*.bin` files and `data`. Both installers are included. Leave these files together.
4. Replace the example path below with the folder containing Maps and system. Run the commands in order and stop if a check fails.

**Linux and Steam Deck · Extract Complete**

If your file manager reports a **“Seek error”**, use 7-Zip in a terminal. Put `.001`, `.002`, `.003` and `SHA256SUMS` in the same folder outside the game directory. Keep their original names. Open a terminal in that folder and run the following commands.

```sh
sha256sum -c SHA256SUMS &&
7z x XIII-MongooseFix-Complete-v2.3.17.7z.001
```

If a check fails, download the affected part again and repeat the check. If your system provides `7zz` instead of `7z`, use `7zz x` in the second line. 7-Zip reads all three parts automatically. Extract only once, then open the resulting `Complete` folder. You can skip the separate plugin ZIP.

**Windows · Extract Complete**

Keep all three parts and `SHA256SUMS` together. In PowerShell, run `Get-FileHash .\*.7z.* -Algorithm SHA256` and compare every hash and part name with `SHA256SUMS`. Stop on any mismatch. Open **.001** with 7-Zip and extract once.

**Windows PowerShell (x64)**

```powershell
$game = 'D:\SteamLibrary\steamapps\common\XIII - Classic'
.\XIIIMongooseFix-Installer-Windows.exe $game inspect
.\XIIIMongooseFix-Installer-Windows.exe $game install
.\XIIIMongooseFix-Installer-Windows.exe $game check
```

**Linux and Steam Deck (x86-64)**

```sh
game="$HOME/.local/share/Steam/steamapps/common/XIII - Classic"
chmod +x ./XIIIMongooseFix-Installer-Linux
./XIIIMongooseFix-Installer-Linux "$game" inspect &&
./XIIIMongooseFix-Installer-Linux "$game" install &&
./XIIIMongooseFix-Installer-Linux "$game" check
```

Use the native Linux installer with Proton. Add `WINEDLLOVERRIDES="dinput8=n,b" %command%` to Steam launch options. Keep the extracted folder for removal. With XIII closed, repeat the install command with **undo** in place of **install**. The installer restores eight original files and removes the verified overlays. It leaves saves and existing game settings alone. If a file differs, restore the matching backup before retrying. Steam verification can replace patched game files and does not remove extra files. Use the matching installer to uninstall before verifying via Steam. It backs up changed plugin settings. Do not interrupt installation or removal.

After a successful check, start XIII from Steam. Confirm **v2.3.17** in Mongoose Fix Settings. If the menu is missing on Proton, check the launch override. If an install fails, keep the error text and any recovery folder the installer reports. Never mix installers and parts from different versions.

**Steam Deck controls** — Steam's default layout works in menus and play. The Gamepad template adds analog movement. For the unmodified game there is a small [stand-alone fix](standalone/steamdeck/README.md).

**First launch** — Complete starts with DirectX 9, AI Generated, Ultra, Soft Ink, 4096 detail and 4× MSAA. The gameplay HUD is set to 60% and the frame cap to 240. On lower-memory GPUs or Steam Deck choose High or Balanced. Cheats are disabled. The original game movies play unless you have your own compatible VideoAI pack. Switch between Classic, AI Upscaling and AI Generated in **Mongoose Fix Settings**. Press **B** in profile selection for artwork.


![XIII Mongoose Fix](https://github.com/user-attachments/assets/7ac9050d-7654-48ea-9f21-1a66f37d4412)

**Plugin-only alternative.** For a smaller install without artwork, install the Win32 ZIP, open **Options → Mongoose Fix Settings** and try **DirectX 9** with **Balanced**. For sharper comic edges, switch to **High** and compare the same scene. Both presets leave MSAA off and use the same texture limit.

![Actual settings screens showing Balanced and the independent 80 percent gameplay HUD](docs/screenshots/settings-guide.png)

[Full graphics screenshot](docs/screenshots/graphics.png) · [Full HUD screenshot](docs/screenshots/hud.png)

## Install, update or remove

1. Close XIII. Back up your game configuration, the Save directory and any existing files at the paths below. Keep another mod’s loader safe if it already uses dinput8.dll.
2. Download **XIIIMongooseFix-v2.3.x.zip** from the release assets. Pick the numbered binary ZIP. The GitHub source archives require a build. A matching SHA-256 file accompanies the ZIP.
3. Extract the **system** directory into the game root, alongside Maps. Check that the loader sits next to XIII.exe. Keep the existing INI when upgrading if you want to retain your choices.
4. Launch the game and check the version in Mongoose Fix Settings. The plugin writes diagnostics to `system/plugins/XIIIMongooseFix.log`.

```text
XIII - Classic/
  system/
    XIII.exe                         existing game
    dinput8.dll                      Ultimate ASI Loader, x86
    plugins/
      XIIIMongooseFix.asi            patch
      XIIIMongooseFix.ini            settings
```

**Linux and Steam Deck** — Add this DLL override to Steam launch options. Combine it with your existing variables and keep a single `%command%`.

```sh
WINEDLLOVERRIDES="dinput8=n,b" %command%
```

**Remove** — Close the game, remove the three installed files and restore any originals. Keep a shared loader if other plugins use it. Remove the launch override if no longer needed. Back up `*.pro.mongoose` and `Mongoose.last` alongside your saves if you use the gallery.

## Playing and tuning

Use the pause shortcut or **Options → Mongoose Fix Settings**. Select a row with the mouse, arrow keys or controller. **Enter** applies changes, **Esc** discards pending edits. Follow the restart notice for device changes. To edit the INI by hand, close the game first.

| Goal | Setting |
|---|---|
| Fit the display | Windowed, borderless or fullscreen. Desktop resolution uses zero for both output dimensions. Set the internal size independently for supersampling or lower GPU load. Choose point or bilinear scaling. |
| Control pacing | V-Sync works in windowed and borderless modes. Max Frame Rate supports unlocked, monitor refresh or a custom cap above the original 60 FPS limit. |
| Frame the action | Adjust horizontal FOV from 45° to 145°. Weapon zoom keeps its magnification. HUD Scaling fits menus and panels to the screen. HUD Size adjusts gameplay elements from 50 to 100% in 5-point steps, down to native size. |
| Tune the mouse | Change sensitivity and smoothing. Raw input handling addresses high polling rates and sensitivity changes with FOV. |
| Play with a pad | XInput, vibration, look sensitivity, radial dead zones and four Xbox layouts. For optional SDL3 support supply a compatible x86 DLL at `system/plugins/Gamepad/SDL3.dll`. XInput remains available. |
| Start quickly | Skip Intro bypasses the opening logos. Allow Cheats enables console cheats and defaults to off. |
| Read dossiers | On the Conspiracy board, click XIII or press **X**. Once XVII is revealed, click that portrait or press **K**. The cards follow the selected save. Close with Esc. |

### Graphics profiles

| GraphicsProfile | Name | Anisotropic filtering | MSAA | CRT Gamma | Shader | Generated Detail |
| --- | --- | --- | --- | --- | --- | --- |
| 0 | Custom | Individual | Individual | Individual | Individual | Individual |
| 1 | Classic | Off | Off | Off | Off | Auto |
| 2 | Performance | 2× | Off | Off | Off | 2048 |
| 3 | Balanced | 4× | Off | On | Off | 2048 |
| 4 | High | 8× | Off | On | Soft Ink | 2048 |
| 5 | Ultra | 16× | 4× | On | Soft Ink | 4096 |

Editing an individual preset field in the menu switches to Custom. In the INI set `GraphicsProfile = 0` for manual values. Renderer, display, texture source, HUD and frame cap stay independent. Ultra is experimental. If MSAA fails, the plugin retries without it. DX8 cannot combine MSAA with a custom internal resolution.

**DirectX 9 effects** — Choose Off, Sharpen, Vivid, Comic Ink, Bloom, Cinematic, Noir, Remaster or Soft Ink. Adjust temperature, contrast, midtones, bloom strength and threshold separately. CRT Gamma restores a punchier contrast curve. To reduce a washed-out flashback, adjust `FlashbackLayers` under Graphics in the INI and restart. The default is 40, zero removes the extra monochrome layers and 100 restores their original strength.

### Check performance with F10

Turn off V-Sync, the game cap and external frame limiters. In a playable DX9 scene press **F10**, move through the area for about 40 seconds and keep menus closed. F10 again cancels. After at least six seconds of warmup and 30 seconds of measurement, highlight Graphics Profile or read the plugin log. Settings never change automatically.

The recommendation targets 60 FPS with a 25% margin, using a 12.5 ms frame-time threshold and texture-cache pressure. Cache readings measure replacements only. For repeatable comparisons see [frame timing diagnostics](tools/frame_report.md).

## Content included in Complete

The small ZIP provides the runtime alone. Complete adds 2,880 upscaled and 3,102 generated texture entries, 15 Bank-specific overlays, ten ammunition icons, 38 gallery entries and 33 dedicated campaign banners. Some settings only appear with compatible files.

| Replacement texture controls | Profile gallery |
|---|---|
| [![Texture detail controls](docs/screenshots/textures.png)](docs/screenshots/textures.png) | [![Gallery with six artwork choices](docs/screenshots/gallery.png)](docs/screenshots/gallery.png) |

- **Texture Pack** — Select Classic, AI Upscaling or AI Generated. DX9 loads matching DDS overlays from `TexturesAI/HD` and `TexturesGenerated/HD` by content hash on first draw, preserving original coordinates. Compatible packs with both `HD/overlay.txt` in TexturesAI and `HD/live.txt` in TexturesGenerated support all three on Apply. Legacy package changes can require a restart.
- **Generated Detail** — Auto, 2048 or 4096. Auto favors 2048 on Wine/Proton and smaller displays, with a lower fallback under severe AMD memory pressure. The HD and generated caches have separate 128 MiB and 1 GiB budgets. `MONGOOSE_TEXTURE_MAX` can override detail with 2048 or 4096.
- **Artwork** — With the appropriate DX9 Generated pack press **B** on the profile screen. Progress follows the current map. Press **T** to switch modes and pin an unlocked image with Enter. Earlier saves retain previously unlocked art. Dedicated gallery thumbnails and pause banners are supported. The pause banner follows the current map even with a fixed background.
- **Models and icons** — Enhanced Models switches compatible geometry live when both `system/MFModels.u` and `system/MFModelsG.u` are available. The runtime also supports optional high-resolution ammunition icons.
- **Movies** — Put compatible replacements in VideoAI next to Video. Missing movies fall back individually to the originals.

## Fixes and test scope

<div align="center">
  <table>
    <tr>
      <td width="50%"><img style="width:100%" src="https://github.com/user-attachments/assets/4e8984c0-b385-4b58-8639-b6228873c292"></td>
      <td width="50%"><img style="width:100%" src="https://github.com/user-attachments/assets/96e14acc-ce94-448b-a049-a2e92488b3ff"></td>
    </tr>
    <tr>
      <td align="center">Before</td>
      <td align="center">After</td>
    </tr>
  </table>
</div>

The original comparison above illustrates HUD and comic-panel scaling. Additional fixes address sixth-sense markers, blurry effect buffers, silent movies, cutscene camera turns above 162 FPS, narrow passages at high frame rates, DX9 fog shader errors on Proton and unnecessary GPU readbacks.

v2.3.17 is the first stable release of this fork. A full campaign playthrough and native Windows gameplay testing remain open. See the [complete change list](CHANGELOG.md) before upgrading. The update prompt checks stable releases in the background. Check the Releases page manually for previews.

## Build and contribute

Clone recursively, then run `premake5.exe vs2026` and build `build/XIIIMongooseFix.slnx` in Release / Win32 with MSBuild. Regenerate after VERSION changes. Put the x86 Ultimate ASI Loader in `data/system` before running `release.bat`. The output is XIIIMongooseFix.zip. The optional [installer tools](tools/installer/BUILD.md) target separately prepared content.

Run `python3 -m unittest discover -s tests` from the repository root. Set XIII_PLAGE01 to a local Plage01.unr to include the map test. Install the version hooks once per clone with `python3 tools/version.py --install`. Python 3 and Git are required. The installer preserves existing hooks and stops on a name collision.

- VERSION holds three numbers. A regular commit increments the patch. Stage a new minor series at patch zero to start it.
- Use `git merge --no-commit <branch>` followed by `git commit --no-edit` for a merge commit. The hook pauses automatic merge commits so the final tree includes the patch increment. Fast-forwards retain the existing number.
- A matching v2.3.x tag at the tip of v2.3 prepares a draft pre-release for asset checks. Stable publishing is a separate manual action on main.

## Credits

[TGP482](https://github.com/TGP482/XIII-MongooseFix) created Mongoose Fix. [PowerAtlas](https://github.com/PowerAtlas) maintains this fork. Thanks to [ThirteenAG](https://github.com/ThirteenAG/Ultimate-ASI-Loader) for Ultimate ASI Loader, [crosire](https://github.com/crosire/d3d8to9) for d3d8to9 and [CeeJayDK](https://github.com/CeeJayDK/SweetFX) for SweetFX CRT Gamma. See [LICENSE](LICENSE) and [the loader license](LICENSE-Loader.txt).
