# XIII: Mongoose Fix
<img width="1280" alt="XIII Mongoose Fix" src="https://github.com/user-attachments/assets/7ac9050d-7654-48ea-9f21-1a66f37d4412" />

## Steam beach pilot · development build

This branch is testing **Brighton Beach** in **XIII Classic**. The pilot covers
`Plage00` and `Plage01`. Start **New Game** from your Steam profile to play both
sections. The next campaign map, Winslow Bank, is outside this test.

Open **Options → Mongoose Fix Settings** or use the shortcut on the pause
screen. Use the arrow keys to select and adjust a row. **Enter** saves your
changes. **Esc** discards unsaved edits. You can also edit
`system/plugins/XIIIMongooseFix.ini` while the game is closed.

| Graphics profile and benchmark | Texture pack and resolution |
| --- | --- |
| [![Mongoose Fix Settings with Balanced selected and F10 instructions](docs/screenshots/graphics.png)](docs/screenshots/graphics.png) | [![AI Generated textures with a 2048-pixel detail limit](docs/screenshots/textures.png)](docs/screenshots/textures.png) |
| **HUD size and controller settings** | **Profile backgrounds** |
| [![HUD scaling, the HUD size slider at 80 percent and controller settings](docs/screenshots/hud.png)](docs/screenshots/hud.png) | [![Six background tiles with Moonlit Harbor selected](docs/screenshots/gallery.png)](docs/screenshots/gallery.png) |

### Public releases and Proton

For a standard installation use the [upstream release and its installation
instructions](https://github.com/TGP482/XIII-MongooseFix/releases). The pilot
features and its optional artwork are specific to this development branch.

On Linux or Steam Deck, include this DLL override in your Steam launch
options. Preserve any existing environment variables and use one `%command%`.

```bash
WINEDLLOVERRIDES="dinput8=n,b" %command%
```

### First run

1. Start with **DirectX 9**, **Balanced**, **AI Generated**, 100% render
   resolution and MSAA off. Balanced uses 2048-pixel mip levels where available.
   Selecting a graphics profile leaves your texture pack and display settings alone.
2. Restart after changing renderer, render resolution, MSAA, Generated Detail
   or switching to or from Classic textures. AI Upscaling and AI Generated
   can switch live with the shared base and live marker installed.
3. On the profile screen, press **B** on the keyboard to browse backgrounds.
   Select **Major Jones** to restore the original. The beach pack includes two
   updated Story panels. Additional art is planned per campaign map.
4. Under **Lighting**, adjust Temperature, Contrast and Midtones. Neutral values
   are 0, 100 and 0. Bloom Strength at 0 removes the extra glow samples from the
   shader. These adjustments also affect text and the HUD. Under **Field of
   View**, enable HUD Scaling and adjust HUD Size from 50% to 100%.

### Optional F10 benchmark

Disable VSync, Max Frame Rate and external frame caps before the test.
In a playable scene, press **F10**, then move for about 40 seconds without
opening the menu. F10 again cancels. Allow at least 6 seconds of warmup and
30 seconds of measurement. Highlight **Graphics Profile** for advice or
read `system/plugins/XIIIMongooseFix.log`. The benchmark never applies changes.

The target is 60 FPS with a 25% margin. Each window's 95th-percentile frame
time should stay at or below 12.5 ms. Cache counters track texture data,
not total GPU memory. The intro alone cannot establish performance in later
maps. Save both game and plugin logs before restarting XIII.

## Features

### Display
- **Display Mode** - Allows you to change between Fullscreen, Borderless and Windowed modes.
- **Window Resolution** - Sets the game's window resolution, with 0 using your desktop resolution.
- **Internal Resolution** - Added the option to change the internal resolution to a custom value, to allow for supersampling and downscaling. Apply and restart to change render resolution.
- **Scaling Filter** - Sets the internal resolution scaling filter.
- **V-Sync** - Restores V-Sync in windowed and borderless, which the game only ever applied in fullscreen.
- **Max Frame Rate** - Caps the game's frame rate, either at your monitor's refresh rate automatically or at a value you pick, bypassing the game's 60FPS lock.

### Graphics

**Graphics Profile** is available in Mongoose Fix Settings. Choose a preset with Left/Right and apply with Enter. Escape discards pending changes. Changing any of the five preset fields switches to Custom and retains the other current values. Missing and unknown profiles use Custom. The texture pack, profile background, renderer, display resolution, FPS cap, VSync and HUD remain independent.

| GraphicsProfile | Name | Anisotropic filtering | MSAA | CRT Gamma | Shader | Generated Detail |
| --- | --- | --- | --- | --- | --- | --- |
| 0 | Custom | Individual | Individual | Individual | Individual | Individual |
| 1 | Classic | Off | Off | Off | Off | Auto |
| 2 | Performance | 2× | Off | Off | Off | 2048 |
| 3 | Balanced | 4× | Off | On | Off | 2048 |
| 4 | High | 8× | Off | On | Soft Ink | 4096 |
| 5 | Ultra | 16× | 4× | On | Soft Ink | 4096 |

The INI accepts the number or the exact name in the Graphics section. Presets take priority over individual values. For manual tuning in the file, set `GraphicsProfile = 0`. The menu writes the resolved values as well as the profile number. MSAA and Generated Detail take effect on restart. `TextureMax` is the Generated Detail field for Custom (0, 2048, 4096). The environment override `MONGOOSE_TEXTURE_MAX` takes priority over all profiles. DirectX 9 is required for CRT Gamma, shaders and generated overlays. Ultra is experimental. The beach tests have not established enough headroom for 4× MSAA on the target hardware.

- **DirectX Version** - Runs the game's renderer through DirectX 9 via d3d8to9 or the stock DirectX 8 path which the game ships with.
- **Anisotropic Filtering** - Forces the selected anisotropic filtering level on all textures instead of using the game's defaults.
- **MSAA** - Enables multisample antialiasing at 2, 4 or 8 samples. Apply and restart to avoid resetting multisampled surfaces mid-frame. Check the log for the active sample count. If the driver rejects a multisampled swap chain, the patch retries once without MSAA for that session.
- **CRT Gamma** - Restores the vibrance and contrast a CRT gave the game's colours. (0) off, (1) on. DirectX 9 only.
- **Shader** - Optional post-process look over the finished frame: Sharpen, Vivid, Comic Ink, Bloom, Cinematic, Noir, Remaster or Soft Ink (directional smoothing). Switches live. DirectX 9 only.
- **Profile Background** - With DirectX 9 and the optional `system/plugins/Backgrounds` folder, press B on the profile screen or click Background. Select a thumbnail with the mouse or use arrows and Enter. Esc cancels. In Mongoose Fix Settings → Artwork, click Profile Background or open it with Left or Right, then apply settings with Enter. The selection is shared by all profiles, independent of texture pack. Each line in `Backgrounds/index.txt` names a tile. Line one is the original art. Append new titles in order with numbered folders starting at 1, each containing preview.dds and quadrants 1.dds through 4.dds in reading order.
- **Texture Pack** - Choose Classic (0), AI Upscaling (1, default) or AI Generated (2). DirectX 9 packs with `TexturesGenerated\HD\live.txt` share the TexturesAI base. With either AI pack active at launch, apply changes between them with Enter. Switching to or from Classic, changing renderer or using a legacy UTX pack requires restarting. Install packs next to TexturesPC.
- **HD Textures** - With Texture Pack on, textures found in `TexturesAI\HD` (named by a hash of the original texture's content) are swapped in at draw time. The game keeps the original size and texture coordinates, so HUD icons, fonts, sprites and decals get sharper without changing their size or position. DirectX 9 only.
- **On-demand 4K textures** - With AI Generated and DirectX 9, `TexturesGenerated\HD` contains DDS files keyed by the active package texture hash. Both packs load replacements on first draw. The generated cache holds up to 1 GiB and the shared HD cache up to 128 MiB. With Generated Detail on Auto, on outputs with a longest edge of 1920 pixels or less, the patch starts at the 2048-pixel mip level of larger generated textures when available. Larger outputs retain 4K. To override this, set the environment variable `MONGOOSE_TEXTURE_MAX` to `2048` or `4096` before launch. Single-level textures and gallery art keep their original resolution. The live marker requires DDS keys computed against the AI base. Without it, Generated UTX packages have priority over AI packages.
- **Cutscenes** - Plays the movies in a `VideoAI` folder next to `Video` (e.g. upscaled cutscenes) when they exist, per file, falling back to the originals. Movies of any resolution play; the stock player was limited to 1024x512. Switches live.

### Gameplay
- **Mouse Look Sensitivity** - Adjusts mouse look sensitivity.
- **Mouse Smoothing** - Toggles mouse smoothing on and off.

### Field of View
- **Field of View** - Adjusts the base gameplay field of view.
- **HUD Scaling** - (1) scales the HUD and comic panels to the screen like the original 640x480 game, (0) keeps the stock pixel size. With scaling enabled, HUD Size adjusts the gameplay HUD between 50 and 100 percent in 5-point steps (default 80), with native pixel size as the lower bound.

### Controller
- **Restored Controller Support** - Uses XInput. Xbox Wireless input was verified under Proton with the xone driver.
- **Controller Look Sensitivity** - Adjusts controller look sensitivity.
- **Vibration** - Restores controller vibration support.
- **Layout** - Sets the starting pad layout out of the four the Xbox version shipped with.

### General
- **Skip Intro** - Skips the Ubisoft, alien and nvidia logo movies the exe plays before the menu.
- **Allow Cheats** - Allows cheats to be used through the console.

### Fixes
- Fixed mouse movement breaking with high polling rates and removed the deadzone.
- Fixed an issue where mouse sensitivity changed with the field of view.
- Fixed HUD elements, menus, blur effects and comic panels not scaling properly with resolution.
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

- Fixed the cutscene camera never turning onto its focus target above 162 fps, leaving the shot pointed at whatever angle it started on.
- Fixed getting stuck when squeezing through narrow gaps at high frame rates.
- Fixed an issue with FMVs playing silently.
- Fixed DirectX 9 failing with "Failed to create vertex shader" (error X5430 on `min oFog`) under Proton/DXVK and on some AMD drivers: the d3d8to9 shader translator dropped the `.x` swizzle on fog sources.
- Fixed low frame rates on DirectX 9 (and DX8 under Wine): the engine locked the back buffer for reading every frame without using the result, which forced a full GPU readback.
- Fixed the sixth sense "Tap Tap Tap" markers being drawn off screen with HUD scaling on.

### Credits
- [PowerAtlas](https://github.com/PowerAtlas) - Proton/DX9 fixes, Shader, Texture Pack, HD Textures, Cutscenes, HUD Scaling toggle; developed with Claude Fable 5.2 and Claude Opus 5.5 (Anthropic).
- [ThirteenAG](https://github.com/ThirteenAG) - [Ultimate ASI Loader](https://github.com/ThirteenAG/Ultimate-ASI-Loader).
- [crosire](https://github.com/crosire) - [d3d8to9](https://github.com/crosire/d3d8to9).
- [CeeJayDK](https://github.com/CeeJayDK) - [SweetFX](https://github.com/CeeJayDK/SweetFX), CRT Gamma.
