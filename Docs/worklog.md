# Work log

What was built, what is next, and what nobody has tested. New content is original: its own designs and names, not taken from the manga.

## Done
- Figures rebuilt in Blender, moved by motion capture. Same player in Unreal and the browser.
- Walls dressed with panels, pipes, ledges and trusses.
- Film player, with skip and a fallback. Gestures for throwing, reading, falling and getting up.

- Ash flasks: a thrown cloud that eyes cannot see through.
- Moths: small machines that follow the player and give them away. A simulated player met 1 to 4 per run and was caught as often as without them.
- The mason: a building machine that comes down on a cable, welds, and covers footsteps with its noise.

## Doing
- Rendering the opening film, The Last Lamp.

## Next
1. Cut the film and add it to both versions.
2. New ways to use the City: more to find, more to do on the way.
3. More for the endless descent.
4. Living scenery: machines, moving lights, distant movement.
5. Cheaper drawing for the browser version on Low.

## Not tested
- Real Unreal has never compiled this. It is checked against stand-in headers and a simulated player.
- No person has played it.

## Photo mode and the Android build
- Photo mode is in the pause menu, in both versions. Tested in the browser. In Unreal the flying camera and `HighResShot` are not tested.
- `Tools/make_apk.py` builds the APK. The user asked for one at the end: rebuild it from the final Web version and send it to them.
- Fixed: a tap now skips the film on a phone, and leaving the page during a paused cutscene no longer resumes it.
