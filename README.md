# BLAME! (an adaptation): vertical slice

A third-person stealth-survival slice made in Unreal Engine C++. Non-commercial student fan adaptation of Tsutomu Nihei's manga. All code, sounds and dialogue here are original, and no manga art is included.

**Status: first build, not yet compiled in Unreal.** The code was compiled against stand-in Unreal headers, and its rules (patrols, detection, wall shifts, GBE, checkpoints, ending) passed an automated test. The first real compile may still show errors. Look, sound levels and speed have not been judged by anyone yet.

## Run it
1. Install **Unreal Engine 5.8** from the Epic Games Launcher.
2. Install **Visual Studio** with the *Game development with C++* workload. Check Epic's release notes for the version 5.8 needs.
3. Double-click `BuildAndPlay.bat`. If Unreal is not on C:, run it with the folder: `BuildAndPlay.bat "D:\Epic\UE_5.8"`.
4. If it fails, send back `build-log.txt`.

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
| E | Rest, in the human pocket |
| Hold Tab or M | Sketch map |

## What is in the slice
Bridge, corridors, human pocket, shifting hall, sealed wall, edge.
- **Safeguard:** patrol, hear, see, chase, search, give up. Faster clicking means more danger.
- **GBE:** three charges shown on the weapon. It cuts walls, floors and units. It calls everything nearby, and a new unit arrives 20 seconds later. Two shots within about 20 seconds cause a blackout.
- **Shifting City:** rumbling and falling dust warn you for five seconds, then one route closes and another opens.

## Change things
| To change | Edit |
|---|---|
| Level layout | `Source/Blame/CityMap.h`, one character per 4 m tile |
| Player and GBE numbers | `Source/Blame/Wanderer.h` |
| Enemy numbers | `Source/Blame/SafeguardUnit.h` |
| Fog, light, brightness | `AddLighting` in `Source/Blame/CityGenerator.cpp` |
| Dialogue | `SurvivorLines` in `Source/Blame/CityGameMode.cpp` |
| Sounds | `Source/Blame/CityAudio.cpp` |

## Not done yet
Characters are placeholder shapes without animation, and surfaces have no textures. There is no menu, pause, settings or saving to disk. Silicon Life and the other acts are not included.
