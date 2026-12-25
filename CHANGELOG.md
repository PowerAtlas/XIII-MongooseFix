# Changelog

## 2.3.17 · VierH

- Complete installs the approved generated and upscaled overlays, including the final Bateau phone, alarm map, kitchen, armor and control panels.
- Each of the three SSH1 consoles uses its own live view. Recovery keeps the last usable frame. Non-interactive monitors have animated barriers or dedicated stills. Diagnostic captures are disabled.
- Both installers verify and reverse eight changes to the Steam data, including two maps and four mesh packages. The release defaults to Ultra and a 60% HUD.


- Steam Deck: menus work with Steam's default "Keyboard (WASD) and Mouse" layout. A confirms, B goes back, the left stick moves. The first profile can be created without a keyboard.
- Gyro, trackpad and mouse aim together with the sticks. A held stick or trigger no longer drops out until it is released.
- New stand-alone Steam Deck fix for the unmodified game, see standalone/steamdeck.
- Redrew Jones for the default profile background and the difficulty menu. The floor shadow now joins both boots across the original texture tiles.
- Kept the mouse pointer above profile arrows, delete controls and restart notices.
- Video Options: the Resolution list offers render resolutions from 360p to 2160p in the screen's aspect. A pick applies at once and is kept for the next start.
- Video Options shows the Difficulty Jones with her floor shadow; the shared tiles ship once.
- Redrew XIII on the Audio Options page as one figure with a floor shadow, and a new listening-room panel.
- Slider and list arrows in the settings pages use the boxed comic arrows of the profile selection.
- Skills: the description's second line stays in its box at any resolution.
- Redrew Dr. Johansson with the XX tattoo; the same panel shows in the bank vignette and on Story page 4.
- Replaced the Plain Rock desk blotter, which had been generated as a deep tray with screws, with a flat leather pad.
- 62 generated sprites and icons no longer show a pale square behind them: the dust puff after an impact (redrawn), comic sound words, birds, butterflies, plants, barbed wire, rugs, the moon, HUD and button icons.
- Repainted the Harrier jet and the SPADS patrol boat in a clean comic style without streaks.
- SPADS: the sky haze is a plain tint again (no second cloud dome), new seamless cliff and rock textures without mirror patterns, and new sea and ripple textures.
- SPADS: the pipes are painted evenly in comic style instead of brushed metal with coloured pixel noise (bolt rings kept in place), and the two cliff walls are repainted without mirror patterns.
- SPADS evacuation stencil is crisp black again without pale outlines; the Winslow Bank graffiti no longer shows a grey plaster square, and the grime and dust decals in the prison, Amos and the base are repainted with neutral backgrounds so they blend into the walls.
- SPADS: exact evacuation arrows; the swing-section sky band meets the sky dome again and keeps the original olive palette, the abyss is neutral dark grey instead of navy; plank walls, double door, cable duct, crate, control consoles, riveted base and hanging lamp repainted crisper; finer grass on the ground and grass patches.
- SPADS: new pause banner for the sewer canyon (spads01); board-formed concrete instead of wooden planks on the gorge structure; raised rivet heads on the steel beams and pipes; exact hazard stripes on the ledges and an evenly spaced bridge grating.
- SPADS: the chain beam is a clean riveted plate with redrawn chain links, and the alarm box keeps its original layout (face, stripes, lamp and ALARM label).
- SPADS canal water shows calm comic ripple cells instead of a flat surface.
- SPADS camp: drums, explosive drums, ammunition and army crates, office furniture, lockers, the shower-room notice, chairs and benches, tarpaulins, sandbags, the watchtower thatch and beams, doors, gate, corrugated walls and ceilings, lamps, wall boxes and the camp signs are repainted in comic style without pixel steps or brushed streaks, each in the original texture layout; puddles have clean shapes; the bamboo grows from top to bottom again with a dense leaf bush instead of palm tops.
- Menu boxes have solid black outlines instead of grey shading lines.
- Complete package: 61 updated graphics; three textures that are now drawn from a shared file are no longer shipped twice (3,099 generated textures).
- Video Options resolution now also applies with MSAA on (Direct3D 9 multisamples the render target).

## v2.3.3

- Added Delete profile (Del) with confirmation and a recoverable backup under Save/ProfileBackups. Restart XIII to refresh the list.

- Fixed Story playback from Plain Rock through SPADS. The Canyon recap identifies Dr. Johansson as XX and holds back the flight and SPADS reveal until arrival.
- Updated the prison panel and aligned Canyon II profile, gallery and pause artwork.
- Matched the profile switch arrows to the comic menu controls.
- Updated the XIII dossier and added an interactive XVII card on the Conspiracy board. Both use the selected save's story progress.
- Renamed the Doc Johansson gallery entry to Plain Rock II.

## v2.3.2 — Complete Edition

- Added a multipart graphics download alongside the standalone plugin ZIP. Both use the same CI-built plugin and loader.
- Included AI Upscaling, AI Generated, Bank-specific character overrides, ammunition icons, the XIII dossier, gallery previews, dedicated pause banners and 76 enhanced models.
- Included the latest Plain Rock material, sign, laundry, fixture, doorway, guard, grille, electrical and toolbox revisions.
- Added Windows and Linux installers with a pinned manifest, original file checks, a reversible character delta, settings backup and rollback.
- Added visual comparisons and split installation instructions. Preview publication now waits for the content package.

## v2.3.1 — Public preview

- Published the cumulative v2.3 runtime as a standalone plugin ZIP. Added installation, rollback, graphics and controller guidance with a side-by-side settings guide.
- Documented optional content requirements, DX9 lighting controls and the F10 benchmark. High uses the 2048 limit, while Ultra retains 4096.
- Included separate license notices and a SHA-256 checksum for the Windows and Proton package.

## v2.3.0 — Preview baseline

This line combines the work previously tested as separate RC2 and RC3 candidates. Changes below are cumulative relative to the original Mongoose Fix V1 release. The public ZIP ships the Win32 plugin, loader, settings and documentation. Content packs are separate.

### Display and controls

- Added graphics profiles, an independent HUD size slider, mouse interaction in settings, per-setting restart notices and a live F10 performance recommendation.
- Reworked raw input buffering and controller handoff. Adjusted stick response, movement and look dead zones, layout handling and vibration. Added optional local SDL3 polling with XInput fallback.
- Updated field-of-view handling, frame pacing and high-frame-rate movement. Restored off-screen sixth-sense markers when HUD scaling is enabled.
- Improved high-resolution comic panels, flashback buffers and glow. The new FlashbackLayers setting scales extra monochrome passes and defaults to 40 percent. A value of 100 restores the original strength.

### Rendering and performance

- Fixed DX9 fog shader translation under Proton and avoided an unnecessary frame readback. Added a fallback when a device rejects the requested MSAA mode.
- Added eight post-processing looks, including Soft Ink, alongside CRT gamma. Graphics profiles control filtering, MSAA, gamma, shader and generated texture detail.
- Added on-demand DDS replacement with content-based keys, mip selection, bounded caches, eviction and pressure reporting. Reduced Wine upload spikes, added low-memory handling for AMD on Linux and protected replacement paths against invalid DDS data.
- Added material-specific handling for beach surfaces, marble, comic coverage and character overlays. Scoped character matches by map to reduce replacement collisions.
- Added optional frame logging, an offline Rust report tool and an experimental Rust policy build option.

### Menus and optional content

- Added a first XIII dossier on the Conspiracy board. The card works with native text if the high-resolution illustration is absent.
- Added campaign-aware backgrounds with fixed or progress-based selection, persistent profile choices and separate artwork paths for gallery previews and pause banners. Map lookup covers 33 campaign entries including the opening prologue under Beach.
- Added support for Classic, AI Upscaling and AI Generated texture sources, compatible live overlays, ammunition icons, optional enhanced models and per-movie VideoAI fallback.
- Added offline installer source and checks for external content packs. The public plugin ZIP contains no game packages, replacement libraries, models or movies.

### Builds and updates

- The update check refreshes stale data in the background. Previously silenced versions stay quiet until a newer stable release appears.
- VERSION supplies the plugin watermark, Windows file version, build and release tag. The updater compares all three numeric fields.
- Added opt-in Git hooks for patch increments and versioned merges, plus CI checks for release tags, binary versions and ZIP contents.
