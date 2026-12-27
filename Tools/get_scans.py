"""Downloads the photoscanned surfaces from Poly Haven (polyhaven.com) into SourceArt/Scans.

Run it by hand with: python Tools/get_scans.py
Prepare.bat also runs it. If there is no internet, the game uses its drawn textures.
The scans are CC0: free for any use. Their API asks for a clear credit, which is in the game's credits.
3D assets from Poly Haven, free and CC0 thanks to donations: https://polyhaven.com/support-us
"""
import hashlib
import json
import os
import urllib.request

FOLDER = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "SourceArt", "Scans")
AGENT = {"User-Agent": "BlameStudentGame/1.0 (https://github.com/zay8t/Blame; student game surfaces)"}
# Where each scan is used, and its name on Poly Haven. Swap in any other texture name from the site.
SCANS = {"Concrete": "concrete_wall_008", "Panel": "plastered_wall", "Plate": "rusty_metal_sheet", "Growth": "concrete_wall_008"}


def read(url):
    with urllib.request.urlopen(urllib.request.Request(url, headers=AGENT), timeout=30) as reply:
        return reply.read()


def fetch(say=print):
    """Returns {surface: file} for every scan that is here or could be downloaded."""
    found = {}
    for look, name in SCANS.items():
        path = os.path.join(FOLDER, "D_" + look + ".jpg")
        try:
            if not os.path.exists(path):
                file = json.loads(read("https://api.polyhaven.com/files/" + name))["Diffuse"]["2k"]["jpg"]
                if not file["url"].startswith("https://dl.polyhaven.org/"):
                    raise ValueError("unexpected address " + file["url"])
                data = read(file["url"])
                if hashlib.md5(data).hexdigest() != file["md5"]:
                    raise ValueError("the download was damaged")
                os.makedirs(FOLDER, exist_ok=True)
                with open(path, "wb") as out:
                    out.write(data)
                say("Downloaded {} from Poly Haven".format(name))
            found[look] = path
        except Exception as problem:
            say("No scan for {}: {}".format(look, problem))
    return found


if __name__ == "__main__":
    fetch()
