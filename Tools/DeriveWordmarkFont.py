"""Create the pinned Cinzel 600 instance used by the MooD-X wordmark.

Build-time asset tool only; fontTools is not a plug-in dependency.
Run from any directory with Python and fontTools 4.63.0.
The original variable font and its OFL/copyright notice remain unchanged.
"""
from hashlib import sha256
from pathlib import Path

import fontTools
from fontTools.ttLib import TTFont
from fontTools.varLib.instancer import instantiateVariableFont

root = Path(__file__).resolve().parents[1]
source = root / "assets/fonts/Cinzel.ttf"
destination = root / "assets/fonts/MooDXInscription-Semibold.ttf"
assert fontTools.__version__ == "4.63.0", "Use the recorded fontTools version"
assert sha256(source.read_bytes()).hexdigest() == "f4d83d34d1f6c741193e4acf4b3dff9531e5a67b6aa65228d00a7db72a4e0f34"
font = TTFont(source, recalcTimestamp=False)
created, modified = font["head"].created, font["head"].modified
# This upstream STAT table does not name 600; select the real interpolation
# coordinate and set our independent family/style records explicitly below.
font = instantiateVariableFont(font, {"wght": 600}, inplace=True, updateFontNames=False)
# Give the derived asset its own internal identity. Preserve copyright/license
# records (IDs 0, 13, 14) and all outlines from the genuine 600 instance.
names = {1: "MooDX Inscription", 2: "SemiBold", 3: "MooDX-Inscription-600-Cinzel-20260921",
         4: "MooDX Inscription SemiBold", 6: "MooDXInscription-SemiBold",
         16: "MooDX Inscription", 17: "SemiBold", 25: "MooDXInscription"}
for record in font["name"].names:
    if record.nameID in names:
        record.string = names[record.nameID].encode(record.getEncoding())
font["head"].created, font["head"].modified = created, modified
font.recalcTimestamp = False
assert "fvar" not in font and font["OS/2"].usWeightClass == 600
font.save(destination)
print(f"Cinzel 600 instance: {destination.name}, sha256={sha256(destination.read_bytes()).hexdigest()}")
