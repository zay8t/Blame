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

## Scope: six short acts
The Wanderer, The Capitol, The Electro-Fishers, The Safeguard Revealed, Transformation, The Edge. README.md lists what each adds.
Out of scope for now: cutscenes, voices, multiplayer.

## Current state
The six acts, enemies, partners, menus, settings and saving exist in Source/Blame. Read README.md first. Nothing has been compiled in Unreal yet, so compile before adding anything. Levels and dialogue are text in CityActs.h; run Tools/check_levels.py after editing them. Textures and materials are made by Tools/make_textures.py and Tools/Unreal/make_materials.py. Web/ is a browser version for testing: city.js is the world, game.js the rules. Keep its numbers matched to Source/Blame, and run Tools/export_web.py after editing CityActs.h. An empty GBE regains one charge in 45 seconds, so nobody gets stuck.

## Open decisions (ask the team, do not decide alone)
- Target PC and frame rate. The project targets Unreal 5.8.
- The act order must be checked against the manga volumes.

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
