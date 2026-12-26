# Acts 7 to 12, and the parts added with them

These six acts are an original continuation. They are not in the concept document or taken from the manga, so the team should decide whether to keep them. To leave them out, delete their rows from `All` in `Source/Blame/CityActs.h` and run `python Tools/export_web.py`.

**Idea:** the first six acts look for someone who can speak to the City. The next six go down to the place where its orders start. Each act teaches one new danger, and the last act asks the player to end the building.

| # | Act | Partner | New danger |
|---|---|---|---|
| 7 | Downdraft | Child | Wind |
| 8 | The Flooded Works | Keeper | Tide |
| 9 | The Foundry | None | Floor vents |
| 10 | Blackout | Keeper | Lamps fail |
| 11 | The Listening Floor | None | Listeners |
| 12 | The Last Switch | Keeper | Seven switches, and all of the units |

## Dangers
| Danger | Calm, warning, danger | What it does | Answer |
|---|---|---|---|
| Wind | 14 s, 3 s, 5 s | Pushes sideways at up to 270 cm/s. Walking speed is 300 | Stand behind a wall, or sneak |
| Tide | 26 s, 5 s, 16 s | Walking in water is slow and loud | Wait on dry floor, or sneak, which also hides you better |
| Dark | 18 s, 2.5 s, 11 s | Enemies see 42% as far and hear 1.5 times as far | Move past eyes, slowly |
| Vents | Each vent blows every 7 s after 1.3 s of hiss | Burns the player and returns them to the last rest | Watch, then cross |

Human pockets are always safe.

## Listener
It has no eyes, and it hears 1.7 times as far as a Safeguard. Standing still beside it is safe. It runs at the last sound, searches there, then gives up. It can be drawn away with a bolt.

## Keeper
They carry a moving lamp and cannot be caught. About every 20 seconds they draw a nearby unit away.

## Switches
Each door in act 12 needs every switch above it. Switches stay thrown after a death and in a saved game. When the last one is thrown, all but one of the City's builders stop.

## Thrown bolt (all acts)
Key G, right shoulder on a gamepad. One throw every four seconds. Everything within 15 m of the landing goes to look there. It costs nothing, so that the player always has an answer that is not the GBE.

## Records page and results
The main menu lists every record found. Unread ones show as dots. The end of each act shows time, times caught, shots and records. The best time is kept only for an act played from its start.

## Endless descent
`Tools/grow_city.py` writes the stretches (`DEEP` lists the kinds) and checks each one by itself. `MakeFloor` in `CityGameMode.cpp` and `makeFloor` in `Web/game.js` join them, and must be kept the same.

| Rule | Value |
|---|---|
| Stretches on floor n | 3 + n / 2, up to 7, with a shelter after every two |
| Danger | None, wind, dark, tide, then again |
| Every fourth floor | A hunter starts walking from the entrance after the second stretch |
| Enemies notice faster | 6% per floor, up to 60% |
| Enemies run faster | 1% per floor, up to 10% |
| Lives | 3 at the start, 1 back per floor, 5 at most |

The test bot usually gets to floor 2 or 3 before its lives run out. People should do better, but nobody has checked.

## Rest stops
The test bot got caught over and over in the longest stretches without a rest, so more were added. The longest is now 96 rows (384 m).

## Needs a human to check
- Whether each danger is understood without being told.
- Whether the wind is unfair on the ledges in act 7.
- Whether the bolt makes the early acts too easy.
