# BLAME! (an adaptation)

A third-person stealth-survival game in twelve acts, made in Unreal Engine C++. Non-commercial student fan adaptation of Tsutomu Nihei's manga. All code, sounds and dialogue here are original, and no manga art is included.

**Status: the Unreal version has not been compiled in Unreal yet.** Its code was compiled against stand-in Unreal headers, and an automated test played all twelve acts from start to finish, along with menus, saving, key changes, cutscenes, enemies and partners. The first real compile may still show errors, and the import of models, voices and materials has not been run in Unreal. The material shader code was checked with a separate HLSL compiler. The browser version has been played by a bot in a real browser. Difficulty still needs human testers.

**Size:** twelve acts, 12.3 km of City in all. Each act is about 900 to 1,280 m long and 240 m wide. Around that stands a skyline 60 km deep on each side.

## Play it in a browser
`Web/` is a lighter version of the same game for phones and laptops that cannot run Unreal. It has the same levels, rules and dialogue. Open `Web/index.html` in a browser (it needs internet for the 3D library).

After changing `Source/Blame/CityActs.h`, `CityMaps.h`, a model, a voice or a sound, run `python Tools/export_web.py` to copy it in. Enemy and player numbers are separate, in `Web/game.js`.

## Run the Unreal version
1. Install **Unreal Engine 5.8** from the Epic Games Launcher. The launcher may offer 5.9 first: choose 5.8 in the version list.
2. Install **Visual Studio 2022**, version 17.14, with the *Game development with C++* workload. Epic builds 5.8 with it. Some people with only Visual Studio 2026 report that 5.8 asks for 2022.
3. Get the files: on GitHub pick this branch, then **Code**, **Download ZIP**. Unzip it into a short folder such as `C:\Blame`. Do not run it from inside the ZIP.
4. Double-click `BuildAndPlay.bat`. If Windows warns about a downloaded file, choose **More info**, **Run anyway**. It finds Unreal by itself. If it cannot, open a command prompt in the folder and give it the path: `BuildAndPlay.bat "D:\Epic\UE_5.8"`.
5. If it fails, send back `build-log.txt`. If surfaces have no texture, send `materials-log.txt`.

`MakeExe.bat` makes a standalone game in `Packaged`, which runs without Unreal installed.

In the editor, open `Blame.uproject` and press Play. The map looks empty until then, because the City is built by code when the game starts.

## Controls
| Key | Action |
|---|---|
| W A S D, mouse | Move, look |
| Shift | Run (loud) |
| C or Ctrl | Sneak (quiet, hides behind low blocks) |
| Space | Jump |
| Hold left mouse | Charge and fire the GBE |
| Q | Scan the nearest human |
| G | Throw a bolt. Enemies go to the sound |
| H | Throw a flask of ash. Eyes cannot see through the cloud. Two after each rest |
| E | Rest and save, in a human pocket. Throw a switch in act 12 |
| Hold Tab or M | Sketch map |
| Esc or P | Pause and settings |

Every key can be changed under **Controls**. A gamepad also works, in the browser too. On a phone, footfalls and shots vibrate, and Settings can turn that off. Inside the editor, use P, because Esc stops the game.

**Photo mode** is in the pause menu. The game stands still and the camera flies. Click to save a picture: the browser downloads it, and Unreal puts it in `Saved/Screenshots`.

## The twelve acts
| # | Act | What it adds |
|---|---|---|
| 1 | The Wanderer | First steps, stealth, the GBE, shifting walls |
| 2 | The Capitol | Silicon Life, and the scientist, who opens locked doors |
| 3 | The Electro-Fishers | A village, and twin bridges that shift |
| 4 | The Safeguard Revealed | A hunter that never loses you |
| 5 | Transformation | The guardian, who destroys a chasing unit every 25 seconds |
| 6 | The Edge | Escort the child, who can be caught |
| 7 | Downdraft | Wind that pushes you on open ledges |
| 8 | The Flooded Works | Water that rises and falls, and the Keeper, who draws enemies away |
| 9 | The Foundry | Floor vents that burn |
| 10 | Blackout | Lamps that fail. Enemies see less and hear more |
| 11 | The Listening Floor | Listeners, which are blind and hunt by sound |
| 12 | The Last Switch | Seven switches that open the way to the end |

Each act has its own walls, light, fog and props. The names and order of acts 1 to 6 come from the team's concept document, which says they must still be checked against the manga. Acts 7 to 12 are an original continuation: see `Docs/Design/acts-7-12.md`. People are called the scientist, the visitor and the child, and their looks and lines are original.

**Endless descent:** opens in the main menu once act 1 is finished. Each floor is joined at random from 28 stretches of the City, so no two runs match. Floors get longer, enemies get sharper, and wind, darkness and water take turns. You start with three lives and win one back per floor, up to five. After each floor you choose one of three things to carry, such as quieter boots, one more charge or two more lives, and it stays with you for that run. The menu keeps your deepest floor. It does not touch the story's save.

**Enemies**
- **Safeguard:** patrol, hear, see, chase, search, give up. Faster clicking means more danger.
- **Silicon Life:** sleeps in place. Sneaking past is safe. If woken it scrapes, rushes for a few seconds, then tires. Safeguard destroy it, so lure one into the other.
- **Hunter:** always knows roughly where you are. The GBE only stuns it for eight seconds. You run slightly faster than it does.
- **Listener:** has no eyes. Stand still or sneak, and throw a bolt to send it elsewhere.
- **Sentry:** a mast with one lens that sweeps its light from side to side. It never moves. Stay in its light too long and it calls everything nearby. Sneak, keep behind cover, or shoot it.

**To find:** charge cells refill one GBE charge, and are left where they are if you are full. Records are short written notes, and **Records** in the main menu lists the ones you have read. The Acts menu shows how many, and your best time.

**GBE:** three charges shown on the weapon. It cuts walls, floors and units. It calls everything nearby, and a new unit arrives 20 seconds later. Two shots within about 20 seconds cause a blackout.

**Difficulty:** Easy, Normal and Hard change how fast enemies notice and chase you, how many charges you carry, and how fast an empty emitter recovers. On Easy and Normal, being caught more than once from the same rest place makes enemies notice you 12% more slowly each time, up to 48%. Resting somewhere new ends it.

## The film
A new game opens with **The Last Lamp**, a short film of about 50 seconds. Any key skips it, and the title screen can play it again. If the video cannot play, the game goes straight on.

It is an original story. The figures in it, which are also the figures in the game, are the project's own designs. They are not characters or scenes from the manga.

- `Tools/Blender/make_film.py` stages and renders the shots in Blender, with the game's own figures, walls and motion capture. It takes over an hour on four cores and can be stopped and started.
- `Tools/cut_film.py` adds the title, grain and sound, and writes `Web/film.mp4` and `Content/Movies/TheLastLamp.mp4`.

## Bodies and movement
- `Tools/Blender/people.py` builds each figure from separate parts: MakeHuman body shapes (CC0), with original clothes, armour and gear.
- Walking, running, sneaking, stalking, sitting, falling, getting up, throwing and looking around are real motion capture from Carnegie Mellon University (free to use, credited in the game). `Tools/make_moves.py` turns the recordings into `CityMoves.h` for Unreal, `Web/moves.js` for the browser and `SourceArt/Moves` for Blender. The original recordings are not in this repository.
- `Tools/Blender/city.py` builds the panels, pipes, ducts, ledges and trusses that cover the walls. `AddSkin` in `CityGenerator.cpp` and `clothe` in `Web/city.js` hang them by the same rule, so keep the two the same.

## Graphics
| Feature | Browser (`Web/effects.js`) | Unreal |
|---|---|---|
| Photoscanned surfaces | Only if scans are in `SourceArt/Scans` when you export | `Prepare.bat` downloads them from Poly Haven |
| Clearcoat flakes | Armour and the GBE | `M_Flake` |
| Dynamic reflections | Puddles mirror the scene (Ultra) | Screen-space, or Lumen at Epic |
| Parallax occlusion | Walls and floors | `M_Concrete`, `M_Panel`, `M_Plate`, `M_Growth` |
| Leaf translucency | Plants beside pocket lamps | `M_Leaf` |
| Cascaded shadows | Three cascades | Four cascades |
| Ripples | A simulated water surface around the player | Rings worked out in the floor material |
| Volumetric smoke | Stoves and GBE blasts | `M_Smoke`, drawn in the volumetric fog |
| Heat haze | Stoves and a hot GBE | `M_Haze` |
| God rays | Shadowed light in the haze | Volumetric fog |
| Per-object motion blur | Characters (Ultra) | High and Epic |

**Browser:** Settings, Detail. High and Ultra use these effects and need a real graphics card. Low and Medium do not. The game lowers Detail by itself if it runs slowly.

**Unreal:** if surfaces show as grey checkers, set `PLAIN = True` in `Tools/Unreal/make_materials.py`, delete `Content/City` and run `Prepare.bat` again.

## The mason
From act 2 a building machine comes down on a cable into a street ahead of the player, welds for a while and goes up again. It harms nobody. Within 14 metres of its torch, enemies hear footsteps from only a third of the distance.

**The porter:** from act 4 on, a machine taller than the walls sometimes walks over the whole City with a block of streets on its back. It does not notice you. Each footfall shakes the ground and hides your footsteps for a second, so walk when it walks.

## Echoes
Reading a record wakes an echo: the pale shape of whoever left it. It walks to a place to rest, or to the end of the act, and waits when you fall behind. Nothing else can see it. In Unreal it glows only after `Prepare.bat` has made the materials.

## The power drops
From act 3 on, in acts and floors without wind, water or darkness, the power fails about every two minutes. The lamps fade for 16 seconds and enemies see only 60% as far. It is the moment to cross open ground.

## Dares
From the second floor of the endless descent on, each floor sets a dare: let nothing chase you, fire only to open the way, do not be caught or fall, do not stop to rest, ring two bells, or put out three lamps. Keep it and you choose two finds instead of one. The pause menu shows the dare and how it stands.

## Descent of the day
On the title screen, under the endless descent. Everybody who plays on the same day (UTC) in the same version of the game gets the same floors and finds, always with three lives. The Unreal and browser versions make different floors.

## Marks
A whole run of an act, from its start to its end, can earn three marks: **Unseen** (nothing but the hunter chased you), **No shot wasted** (you only fired to open a sealed wall) and **Never lost** (never caught, never fell). The Acts page counts them. Every twelve marks give one more life in the endless descent.

## Bells
From act 2 on, some lamp posts carry a bell. Wind it with the rest key (E) and leave. After six seconds it strikes three times, and everything within 42 metres comes to look. It can be wound again 20 seconds after the last stroke. Hunters and sentries ignore it.

## Dark places
A bolt thrown at the head of a street lamp puts it out, and so does a shot that passes through it. While you stand within 11 m of a broken lamp, and no working one is that near, enemies see about half as far. The bolt is heard where the lamp stood, so let them come and look before you use the dark. The lamps where people live cannot be broken. Lamps come back when you return to a rest place.

The sketch map marks what you have passed: a triangle for a bell, an open V on its side for a listening horn, and a diamond for a broken lamp.

## Listening horns
Some lamp posts, from act 2 on, carry a horn with an ear cup. Press E beside one and for nine seconds every machine that moves within 50 m of it is marked, even behind walls. Sentries and sleeping Silicon Life make no sound, so they are not marked. A horn can be used again after 40 seconds.

## Trams
Lit trams cross the City on rails above the streets, two at a time at most. They are scenery and change nothing.

## Moths
From act 3, about one lamp in five has a moth, a small machine that is harmless by itself. Walk past upright and it follows, chirping, and everything near hears it. Sneak for five seconds, outrun it, enter a pocket, throw ash or fire the GBE to lose it.

## Playtesting
The game records how long each act took and where the player was caught or fell.
- **Browser:** title screen, **Playtest report**, **Copy**.
- **Unreal:** send `Saved/playtest.txt`.

Row and column match the map in `CityMaps.h`, counting from 0.

## Change things
| To change | Edit |
|---|---|
| Dialogue, records, cutscenes, act names | `Source/Blame/CityActs.h`. Then run `python Tools/check_levels.py` |
| Levels | `Tools/core_maps.txt` holds the hand-made sections, and `Tools/grow_city.py` adds the districts around them. Run it to write `Source/Blame/CityMaps.h`, then run `python Tools/check_levels.py`. You can also edit `CityMaps.h` by hand, but running `grow_city.py` again replaces it |
| Models | `SourceArt/Models/Blame.blend`, or `Tools/Blender/make_models.py`. Keep part names and pivots. `--kit` rebuilds only the large City pieces, sentries, Listeners, switches, props, cells and records |
| Voices | Record over the `.wav` files in `SourceArt/Voices`, keeping their names. New lines: `node Tools/make_voices.mjs` |
| Sounds | Add recordings to `SourceArt/Sounds`, see the README there |
| Music | `SourceArt/Music`: `title`, `chase`, `ending` and `shelter`, which plays where people live. Made by `Tools/make_music.py` |
| Credits, and each act's look and props | `Credits` and `FLook` in `Source/Blame/CityActs.h` |
| Difficulty levels | `Levels` in `CityGameMode.cpp`, and `LEVELS` in `Web/game.js` |
| Player and GBE numbers | `Source/Blame/Wanderer.h` |
| Enemy numbers | `Source/Blame/SafeguardUnit.h` |
| Fog, light, brightness | `AddLighting` in `Source/Blame/CityGenerator.cpp` |
| Bodies | `Tools/Blender/people.py`, then `make_models.py --people` |
| Animation | `Tools/make_moves.py` for the recordings, `Animate` in `Source/Blame/CityLook.cpp` and `Web/city.js` for how they mix |
| The film | `Tools/Blender/make_film.py`, then `Tools/cut_film.py` |
| Textures | `SourceArt/Textures`, and photoscans in `SourceArt/Scans` |

After changing any art in `SourceArt`, delete `Content/City` and run `Prepare.bat` to import it again.

## Not done yet
- Voices are made by the open-source eSpeak NG synthesiser as stand-ins for actors.
- Sounds are made in code. The slots for real recordings are ready but empty.
- Bodies are separate rigid parts moved by motion capture, so there is no skinned mesh, facial animation or lip sync.
- Difficulty numbers are guesses until people have played it.

## Optional 3D tools
None of these is needed to run the game. They run on your own PC, not in the project.

| Tool | Use here | Needs |
|---|---|---|
| [Blender MCP](https://github.com/ahujasid/blender-mcp) | Lets Claude edit `SourceArt/Models/Blame.blend` in an open Blender window | Blender and `uv`. Follow its README |
| [Poly Haven](https://polyhaven.com) | Free CC0 surfaces. `Prepare.bat` already downloads four | Internet |
| [Hunyuan3D 2.1](https://github.com/Tencent-Hunyuan/Hunyuan3D-2.1) | Makes a model from an image | A graphics card with 10 GB or more. Its licence excludes the EU, UK and South Korea |
| [UniRig](https://github.com/VAST-AI-Research/UniRig) | Adds a skeleton to a model | An NVIDIA card with 8 GB or more |
| [MapAnything](https://github.com/facebookresearch/map-anything) | Turns photos of a place into 3D points | An NVIDIA card is advised. Check the licence of the model you download |

To add a model to the game, save it as `SourceArt/Models/SM_prop_name.fbx`, add `name` to an act's props in `CityActs.h`, delete `Content/City` and run `Prepare.bat`.

## Android test build
`python Tools/make_apk.py game.apk test.keystore` wraps the browser version as an Android app (Android 7 or newer). It needs no internet and its only permission is to vibrate. The script's first lines list what it needs. Back pauses the game, and leaves it from the title screen.

This is the browser version, not the Unreal one. It was tested with the app's own files in a phone-sized browser, not yet on a real phone.
