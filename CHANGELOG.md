# Changelog

## v2.4 — in development

- Profiles: one shared reader for the gallery record (MF1, unchanged and still written for v2.3) and a new per-profile progress record (MF2, `<profile>.pro.mongoose2`). Chapters reached under v2.3 are taken over as visited with unknown collection state. Damaged records are kept as `.bad` instead of being overwritten, records from a later version stay read-only. Native saves are never written.
- Chapters: MF2 records reaching and regular completion separately. Only the step from one chapter straight to the next completes it, the end credits after the last chapter count as a campaign completion. Menus, profile changes and direct starts break the chain. Loading an older save never removes a record. Chapters taken over from v2.3 count as reached, not as completed.
- Chapter selection (main menu and pause): one comic tile per reached location in campaign order, collection percentage with a separate story tick and a 100 % stamp, a narrative box on focus, sections with their own counts, a spoiler-free list of documents and skill manuals, and a reader for found documents. Unknown collection states from v2.3 are marked and never count as complete.
- Chapter replays: any reached section starts directly at its own start state with every skill of the profile and a freely chosen difficulty. The campaign save is never touched: checkpoints go to a separate replay save per profile (`<profile>.pro.replay`), which "Continue replay" resumes after a restart. A finished section pauses on a completion page with next section (only if reached before), replay, chapter selection and return to campaign.
- Finds count immediately and once per location, also after death or quitting. A skill found in a replay stays with the profile; New Game+ (after the first regular campaign end) starts with all of them, New Game keeps the classic acquisition.
- Trophies: 42 in total (23 bronze, 12 silver, 5 gold among 40 regular ones, platinum and a hidden gold), shown as a dossier with sketches, redacted story entries, progress bars, dates and stamps. Records from earlier versions are taken over once with a single summary. Notifications slide in top right; pop-ups and their sound can be switched off separately (`TrophyPopups`, `TrophySound`).
- Records per level: best difficulty and best difficulty with Allow Cheats off for the whole level (a checkpoint load does not restore it, a full level start does). Overall progress weighs story, collection, difficulty, trophies and S-Ranks.
- Pause menu: Save game, Return to game, Chapter selection, Trophies, Controls, Skills, Mongoose Fix Settings, Retry, Main menu. The separate settings button is gone from the pause menu.
- SPADS certificate: a one-page certificate or the full personnel file as PDF in the Documents folder, with a free code name, assessments by Major Jones and General Carrington and seals for verified achievements.
- Profiles can be renamed together with all companion files and the replay save.
- 100 %: gold emblem, MISSION ACCOMPLISHED stamp, gold certificate edition and a sealed message from General Carrington in the main menu.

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
