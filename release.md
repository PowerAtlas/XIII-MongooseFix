## v2.4 preview · Chapter selection, replays and trophies

**Untested preview.** This build adds the v2.4 features in code. None of them has been tested in the game yet. Use a copy of your `Save` folder and expect bugs. The stable line stays [v2.3.17 Complete Edition](https://github.com/PowerAtlas/XIII-MongooseFix/releases/tag/v2.3.17).

**Plugin only.** The ZIP holds the loader, settings and the Win32 plugin. Graphics content comes from the v2.3.17 Complete Edition. Verify the download against the SHA256 file.

What is new:

- **Chapter selection** in the main menu and the pause menu. It shows every reached location as a tile with collection percentage, story tick and 100 % stamp. Sections list documents and skill manuals without spoilers.
- **Chapter replays.** Replay any reached section at a difficulty of your choice with all skills of your profile. Replays use their own save (`<profile>.pro.replay`) and never touch the campaign save. A completion page offers the next section, a replay, the chapter selection or a return to the campaign.
- **New Game+** after the first regular campaign end.
- **42 trophies** in a dossier, with notifications that can be switched off. Earlier progress is taken over once.
- **Records per level** for difficulty and for runs with Allow Cheats off. Overall progress and S-Ranks.
- **Pause menu** with nine entries, including the Mongoose Fix settings.
- **SPADS certificate** as PDF: a one-page certificate or the full personnel file.
- **Profile rename.**

Known gaps: trophy illustrations, location artwork and the 100 % cover are placeholders. Engine assumptions and the test checklist are in [docs/v2.4-engine.md](https://github.com/PowerAtlas/XIII-MongooseFix/blob/v2.4/docs/v2.4-engine.md). Records written by this build (`.pro.mongoose2`) are read by later v2.4 builds. v2.3 keeps working with the same profiles.
