# Work log

What was built, what is next, and what nobody has tested. New content is original: its own designs and names, not taken from the manga.

## Done
- Figures rebuilt in Blender, moved by motion capture. Same player in Unreal and the browser.
- Walls dressed with panels, pipes, ledges and trusses.
- Film player, with skip and a fallback. Gestures for throwing, reading, falling and getting up.

- Ash flasks: a thrown cloud that eyes cannot see through.
- Moths: small machines that follow the player and give them away. A simulated player met 1 to 4 per run and was caught as often as without them.
- The mason: a building machine that comes down on a cable, welds, and covers footsteps with its noise.
- Finds in the endless descent: after each floor the player chooses one of three things to carry. Eight kinds, in both versions. Whether they are balanced needs people to play it.
- The browser version draws about 1 million triangles a frame, down from 2.5 to 2.8 million, by leaving out towers and people that the fog hides. The picture is the same.
- The porter: a giant that walks over the City from act 4 on. Its footfalls hide footsteps about half the time while it passes. In Unreal the fog may hide its body, so look at it there.
- Marks for clean runs of an act: Unseen, No shot wasted, Never lost. Twelve marks give one life in the endless descent. Balance not played by a person.
- Unreal check: added headers that Mason, Moth, Porter and others used without including, compared every member and local name with those of Unreal's own classes (no clashes), and moved the import marker to `made-10.txt` so a project that already ran `Prepare.bat` imports the newer models.
- The power drops now and then from act 3 on, and the descent of the day. The partner no longer blocks the camera.
- Walls redrawn after the user found them overdone. The swirls of acts 5 and 11 are now straight shallow ribs in plain concrete, and the scratches and blotches are nearly gone everywhere. Keep them calm: `cast()` in `Tools/make_textures.py` is the base. Close up, `T_Grain` is laid over walls instead of a small copy of the same wall. The roots photoscan is no longer used. The import marker is now `made-11.txt`.
- Echoes: reading a record shows the way to a place to rest. Checked in both versions on 24 records in four acts.
- Gamepad and vibration in the browser and Android versions. In Unreal, looking with a gamepad now follows the clock, not the frame rate. Tested only with a pretend gamepad.
- Looked at all twelve acts at phone settings. In acts 2, 8 and 12 the windows no longer appear on pipes, cover blocks and the bottom two metres of walls, and are softer. The browser's vent fires are drawn as flames, not white columns. The camera rises over low cover that would hide the player, in both versions. The import marker is now `made-12.txt`.
- Bells: the player winds one on a lamp post and it calls everything near six seconds later. 10 to 20 in each act from act 2, and in the descent. Tested in the browser on 15 bells in three acts: every machine left its patrol at the first stroke and walked there, sometimes by a long way round. The import marker is now `made-13.txt`.
- Cheaper drawing in the browser and Android versions: distant towers and wall pieces use plainer copies (`_far`, made by `Tools/Blender/shapes.py`, browser only). At 15 spots in five acts a frame has 24 to 40% fewer triangles on Low and 16 to 29% fewer on Medium. Compared side by side in acts 5 and 12, the picture is nearly the same. Speed on a real phone is not measured.
- Dares in the endless descent: a task on each floor that gives a second find. All five tested kept and broken in both versions. How hard they are needs people to play.
- Trams: lit cars on rails high over the streets, in every act and the descent. Seen in pictures of acts 5 and 12 in the browser. In Unreal check that their lights show through the fog. The import marker is now `made-14.txt`.
- Listening horns: 9 to 21 in each act from act 2 on, and in the descent. Same rules in both versions. In Unreal check that the marks sit on the enemies, because the stand-in test cannot check where they are drawn. The import marker is now `made-15.txt`.
- Browser, High graphics: acts 6, 7 and 12 were too bright, and act 7 was close to white. Light shafts are now weaker where the fog is already bright. Unreal's brightness for those acts has never been seen.
- Unreal check: the stand-in headers were too forgiving. A stricter set now copies Unreal's 64-bit rounding, whole-number and decimal `RandRange`, and its check of the values given to `Printf`. It found one line in `CityGenerator.cpp` that Unreal would have refused; that is fixed. Missing includes were added, and names that Windows redefines are cleared after `MinWindows.h`.
- Lamps can be put out with a bolt or a shot, for a dark place where enemies see 0.55 as far. Every street lamp was broken and restored in both versions. How it feels in play, and how dark it looks in Unreal, is not tested.
- A partner no longer fills the picture when standing between the camera and the player.
- The Unreal import brings in the models before the textures, and tries again at the next start if no model came in. The script was run against a pretend editor, with and without missing files, never in Unreal.
- The sketch map marks bells, listening horns and broken lamps in places already seen. The descent has two more finds, Long ear and Soot coat, and a sixth dare, to put out three lamps.
- The phone version draws each frame with about half as many draw calls on Low and Medium (139 to 234 in the views measured, 297 to 519 before). All lamp heads and halos are two calls, and enemies of one kind share theirs. High and Ultra only gain from the lamps. The pictures were compared with the old ones. Real phone speed is not measured.
- A bot walked the browser version through its own controls, with enemies away: all twelve acts from start to end, and 40 random floors of the descent, without a fall or a dead end. With enemies on, a simple bot that never waits or throws was caught often and finished few acts, so balance still needs people.
- Caught more than once from the same rest place, on Easy and Normal, the player is noticed more slowly, in both versions.
- Rehearsed the handover: a fresh clone had every file, the C++ there passed the stand-in compile, and a bot finished all twelve acts of its browser version. `Prepare.bat` now asks the Windows registry where Unreal 5.8 is. That line has not been run on Windows.

## Next
1. New ways to use the City: more to find, more to do on the way.
2. More for the endless descent.
3. Living scenery: machines, moving lights, distant movement.
4. Measure the speed on a real phone. Low now takes 139 to 234 draw calls a frame, about half of them pieces of the City.

## Not tested
- Real Unreal has never compiled this. It is checked against stand-in headers and a simulated player.
- No person has played it.

## Photo mode and the Android build
- Photo mode is in the pause menu, in both versions. Tested in the browser. In Unreal the flying camera and `HighResShot` are not tested.
- `Tools/make_apk.py` builds the APK. The user asked for one at the end: rebuild it from the final Web version and send it to them.
- Fixed: a tap now skips the film on a phone, and leaving the page during a paused cutscene no longer resumes it.
- The full film is cut and in both versions: nine shots, 49 seconds, 9.5 MB. Playing it in Unreal is not tested.
