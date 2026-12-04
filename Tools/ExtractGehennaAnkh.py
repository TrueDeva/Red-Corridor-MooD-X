"""Extract the original ankh paths from Geris's PDF-compatible Illustrator master.

Usage: python Tools/ExtractGehennaAnkh.py --source <Gehenna2035-V1.ai>
Reads only the pinned source; never changes the Illustrator master.
PyMuPDF 1.28.2 is an asset-preparation tool, not bundled with the plug-in.
"""
import argparse
from hashlib import sha256
from pathlib import Path
import xml.etree.ElementTree as ET
import pymupdf

parser = argparse.ArgumentParser()
parser.add_argument("--source", type=Path, required=True)
args = parser.parse_args()
assert pymupdf.VersionBind == "1.28.2"
assert sha256(args.source.read_bytes()).hexdigest() == "a60a429894f303ae4530cd31e8d5df4fdea0f175f84b6fc3dd0bf0035bcdff7d"
document = pymupdf.open(args.source)
assert len(document) == 1 and not document[0].get_images()
drawings = document[0].get_drawings()
assert len(drawings) == 125
# Objects 0..113 are the complete distressed ankh and ring. The remaining
# objects are two tiny source artifacts, the Gehenna lettering and the year.
selected = drawings[:114]
assert all(d["type"] == "f" and d["fill"] == (0, 0, 0) for d in selected)
bounds = pymupdf.Rect(selected[0]["rect"])
for drawing in selected[1:]:
    bounds |= drawing["rect"]
namespace = "http://www.w3.org/2000/svg"
source_svg = ET.fromstring(document[0].get_svg_image())
layer = source_svg.find(f"{{{namespace}}}g")
paths = list(layer.iter(f"{{{namespace}}}path"))
assert len(paths) == 125
ET.register_namespace("", namespace)
svg = ET.Element(f"{{{namespace}}}svg", {
    "viewBox": " ".join(f"{v:.6f}" for v in (bounds.x0, bounds.y0, bounds.width, bounds.height)),
    "width": f"{bounds.width:.6f}", "height": f"{bounds.height:.6f}", "fill": "#000000"})
for path in paths[:114]:
    svg.append(path)
destination = Path(__file__).resolve().parents[1] / "assets/branding/gehenna-ankh.svg"
destination.write_bytes(ET.tostring(svg, encoding="utf-8", xml_declaration=True) + b"\n")
print(f"{destination.name}: {destination.stat().st_size} bytes, SHA256 {sha256(destination.read_bytes()).hexdigest()}")
print(f"114 vector paths; artwork bounds: {bounds}")
