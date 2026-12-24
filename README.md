# BLAME! (an adaptation)

A third-person stealth-survival game in six short acts, made in Unreal Engine C++. Non-commercial student fan adaptation of Tsutomu Nihei's manga. All code, sounds and dialogue here are original, and no manga art is included.

**Status: not yet compiled in Unreal.** The code was compiled against stand-in Unreal headers. In an automated test all six acts could be played from start to finish, along with menus, saving, enemies and partners. The first real compile may still show errors. The material script has not been run in Unreal either. Nobody has judged the final look, sound levels, difficulty or speed yet.

## Play it in a browser
`Web/` is a lighter version of the same game for phones and laptops that cannot run Unreal. It has the same levels, rules and dialogue. Open `Web/index.html` in a browser (it needs internet for the 3D library).

After changing `Source/Blame/CityActs.h`, run `python Tools/export_web.py` to copy the levels into it. Enemy and player numbers are separate, in `Web/game.js`.

## Run the Unreal version
1. Install **Unreal Engine 5.8** from the Epic Games Launcher.
2. Install **Visual Studio** with the *Game development with C++* workload. Check Epic's release notes for the version 5.8 needs.
3. Double-click `BuildAndPlay.bat`. If Unreal is not on C:, run it with the folder: `BuildAndPlay.bat "D:\Epic\UE_5.8"`.
4. If it fails, send back `build-log.txt`. If surfaces have no texture, send `materials-log.txt`.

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
| E | Rest and save, in a human pocket |
| Hold Tab or M | Sketch map |
| Esc or P | Pause and settings |

A gamepad also works. Inside the editor, use P, because Esc stops the game.

## The six acts
| # | Act | What it adds |
|---|---|---|
| 1 | The Wanderer | Stealth, the GBE, shifting walls |
| 2 | The Capitol | Silicon Life, and the scientist, who opens locked doors |
| 3 | The Electro-Fishers | A village, and twin bridges that shift |
| 4 | The Safeguard Revealed | A hunter that never loses you |
| 5 | Transformation | The guardian, who destroys a chasing unit every 25 seconds |
| 6 | The Edge | Escort the child, who can be caught |

Act names and order come from the team's concept document, which says they must still be checked against the manga. People are called the scientist, the visitor and the child, and their looks and lines are original.

**Enemies**
- **Safeguard:** patrol, hear, see, chase, search, give up. Faster clicking means more danger.
- **Silicon Life:** sleeps in place. Sneaking past is safe. If woken it scrapes, rushes for a few seconds, then tires. Safeguard destroy it, so lure one into the other.
- **Hunter:** always knows roughly where you are. The GBE only stuns it for eight seconds. You run slightly faster than it does.

**GBE:** three charges shown on the weapon. It cuts walls, floors and units. It calls everything nearby, and a new unit arrives 20 seconds later. Two shots within about 20 seconds cause a blackout.

## Change things
| To change | Edit |
|---|---|
| Levels, dialogue, act names | `Source/Blame/CityActs.h`, one character per 4 m tile. Then run `python Tools/check_levels.py` |
| Player and GBE numbers | `Source/Blame/Wanderer.h` |
| Enemy numbers | `Source/Blame/SafeguardUnit.h` |
| Fog, light, brightness | `AddLighting` in `Source/Blame/CityGenerator.cpp` |
| Bodies and animation | `Source/Blame/CityLook.cpp` |
| Textures | Edit `SourceArt/Textures`, delete `Content/City`, run `Prepare.bat` |
| Sounds | `Source/Blame/CityAudio.cpp` |

## Not done yet
Bodies are jointed shapes animated by code, ready to be replaced by Blender models. There are no cutscenes, voices or recorded sounds, and keys cannot be remapped in the game. The acts are short, and their difficulty needs human playtesting.
