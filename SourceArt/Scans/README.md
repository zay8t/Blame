# Photoscans

`Prepare.bat` downloads photoscanned surfaces from [Poly Haven](https://polyhaven.com) into this folder. They are CC0, so free for any use, and the game's credits name Poly Haven. To fetch them yourself, run `python Tools/get_scans.py`.

| File | Used on | Scan |
|---|---|---|
| D_Concrete.jpg | Floors everywhere, walls in acts 1, 4 and 6 | concrete_wall_008 |
| D_Panel.jpg | Walls in act 2 | plastered_wall |
| D_Plate.jpg | Walls in act 3 | rusty_metal_sheet |
| D_Growth.jpg | Walls in acts 5 and 11 | concrete_wall_008 |

To use a different scan, change its name in `Tools/get_scans.py` and delete the file here, or save your own square, seamless `.jpg` under the same name.

Then for Unreal, delete `Content/City` and run `Prepare.bat`. For the browser, run `python Tools/export_web.py`.

For whole scanned objects and people, Unreal's Fab window offers Quixel Megascans and MetaHuman. Check their licences first.
