# Project brief (every agent reads this first)

**Game:** BLAME! (an adaptation). Third-person stealth-survival exploration, PC, single-player. Non-commercial fan adaptation of Tsutomu Nihei's manga, made as a student FYP by a team of three.
**Engine:** Unreal Engine 5, C++ plus Blueprints. The concept document says Unity; the team has since chosen Unreal. Update the document to match.

## Pillars
1. The City is vast and indifferent. Scale is the main feeling.
2. One devastating weapon. The GBE is powerful, scarce and costly.
3. Avoid, don't fight. Tension comes from hiding and fleeing the Safeguard.
4. Few words. Architecture and sparse dialogue tell the story.

## Look and sound
Monochrome greys with a faint cold tint. Deep blacks, fog, rare bright light. Tiny figures, half-seen threats, almost no UI. Low drones, long silence, long reverb. Mood: lonely, vast, cold, silent, uncanny.

## Core loop
Observe, move quietly, solve the passage, deal with the consequences of any GBE shot. Per area: enter, find a human pocket to rest, cross the danger zone.

## Scope: twelve acts
The Wanderer, The Capitol, The Electro-Fishers, The Safeguard Revealed, Transformation, The Edge, then an original continuation: Downdraft, The Flooded Works, The Foundry, Blackout, The Listening Floor, The Last Switch. README.md lists what each adds, and Docs/Design/acts-7-12.md explains the last six.
Out of scope for now: multiplayer, facial animation.

## Current state
Read README.md first. The twelve acts, enemies, partners, cutscenes, voices, difficulty levels, key changes, menus and saving exist in Source/Blame and in Web/. Nothing has been compiled in Unreal yet, so compile before adding anything.

- Dialogue, records and cutscene shots are text in CityActs.h. Maps are in CityMaps.h, written by Tools/grow_city.py from Tools/core_maps.txt, 61 tiles wide. Run Tools/check_levels.py after editing either.
- Map marks added for the larger City: `w` sentry, `g` charge cell, `i` record, `v` vent, `e` Listener, `k` switch. An act's `EHazard` is Wind, Tide or Dark. Boxes are drawn in batches, so move them with MovePiece, not by component.
- Models come from Tools/Blender/make_models.py, voices from Tools/make_voices.mjs, textures from Tools/make_textures.py. Tools/Unreal/make_materials.py imports them.
- Web/ is the browser version. Run Tools/export_web.py after changing levels, models, voices or sounds. Keep numbers in Web/game.js matched to Source/Blame.
- Bodies are built by Tools/Blender/people.py, wall pieces by Tools/Blender/city.py, and motion capture by Tools/make_moves.py (CityMoves.h and Web/moves.js). Keep FCityFigure (CityLook.cpp) and Figure (Web/city.js) the same, and AddSkin (CityGenerator.cpp) and clothe (Web/city.js) the same.
- The opening film is an original short story. Tools/Blender/make_film.py renders it and Tools/cut_film.py cuts it. Keep the film and all figures original designs.
- High-end drawing is in Web/effects.js (browser) and Tools/Unreal/make_materials.py (Unreal). README.md lists each effect. Every detailed Unreal material has a plain fallback, so keep that.
- The endless descent joins stretches made by Tools/grow_city.py. Keep MakeFloor (CityGameMode.cpp) and makeFloor (Web/game.js) the same.
- Playtest reports give the act, time and tile of each death. Use them before changing difficulty.

## Open decisions (ask the team, do not decide alone)
- Target PC and frame rate. The project targets Unreal 5.8.
- The act order must be checked against the manga volumes.
- Whether to keep acts 7 to 12, which are not in the concept document.

## Who does what
| Folder | Agent |
|---|---|
| Docs/Design | game-designer |
| Docs/Balance | economy-designer |
| Docs/Levels | level-designer |
| Docs/Story | narrative-designer |
| Docs/Audio, Content/Audio | game-audio-engineer |
| Docs/Art, SourceArt | technical-artist |
| Tools/Blender | blender-addon-engineer |
| Source, Config, Content/Blueprints | unreal-systems-engineer |
| Content/Materials, VFX, PostProcess | unreal-technical-artist |
| Content/Maps | unreal-world-builder |

## Working rules
- One agent changes the project at a time. Unreal assets and maps are binary and cannot be merged.
- Commit a working version before each task. Work on a branch. Never force-push.
- Order for any feature: game-designer spec, then build, then a human plays it.
- Say what was not tested. Never claim something works without running it.
- Original assets and dialogue only. Do not copy manga art or text.
