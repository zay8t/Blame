# Recorded sounds go here

The game makes its sounds in code until you add recordings. Save a mono .wav here with one of these names, and it is used instead:

`step` `click` `shriek` `down` `scrape` `charge` `blast` `rumble` `impact` `scan` `rest` `gust` `steam` `tide` `switch` `bolt` `bell`

| Name | What to record |
|---|---|
| step | One boot step on concrete |
| click | A small metallic tick, the Safeguard's warning |
| shriek | The Safeguard spotting you |
| down | A unit breaking apart |
| scrape | Silicon Life unfolding |
| charge | The emitter charging. Exactly 1.4 seconds |
| blast | The emitter firing, with a long echo |
| rumble | The City about to move |
| impact | A huge distant thud |
| scan | The scanner |
| rest | A short, quiet piece of music |
| gust | Wind rising through metal, about 8 seconds |
| steam | A vent firing |
| tide | Water moving in a very large room |
| switch | A heavy lever, then something turning over far away |
| bolt | A steel bolt landing on concrete, with two bounces |
| bell | One stroke of a cracked bell, about 6 seconds |

Then run `python Tools/export_web.py` for the browser version, and delete `Content/City` and run `Prepare.bat` for Unreal. Use only sounds you recorded or have a licence for.
