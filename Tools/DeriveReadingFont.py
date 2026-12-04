"""Derive the editorial heading face; fontTools 4.63.0 is development-only."""
from hashlib import sha256
from pathlib import Path
import fontTools
from fontTools.ttLib import TTFont
from fontTools.varLib.instancer import instantiateVariableFont

root = Path(__file__).resolve().parents[1]
source = root / "assets/fonts/CrimsonPro.ttf"
destination = root / "assets/fonts/MooDXReading-Semibold.ttf"
assert fontTools.__version__ == "4.63.0"
assert sha256(source.read_bytes()).hexdigest() == "16aa9fb7300a93637da51fac03a071b2ff08b6bbf65f99c794c25f040b58af6a"
font = TTFont(source, recalcTimestamp=False)
created, modified = font["head"].created, font["head"].modified
font = instantiateVariableFont(font, {"wght": 600}, inplace=True, updateFontNames=False)
names = {1: "MooDX Reading", 2: "SemiBold", 3: "MooDX-Reading-600-CrimsonPro-20260921",
         4: "MooDX Reading SemiBold", 6: "MooDXReading-SemiBold",
         16: "MooDX Reading", 17: "SemiBold", 25: "MooDXReading"}
for record in font["name"].names:
    if record.nameID in names:
        record.string = names[record.nameID].encode(record.getEncoding())
font["head"].created, font["head"].modified = created, modified
font.recalcTimestamp = False
assert "fvar" not in font and font["OS/2"].usWeightClass == 600
font.save(destination)
print(f"{destination.name}: {destination.stat().st_size} bytes, SHA256 {sha256(destination.read_bytes()).hexdigest()}")
