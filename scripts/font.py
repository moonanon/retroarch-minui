#!/usr/bin/env python3
"""Makes assets/minui/BPreplayBold.ttf from the .otf beside it: the same letters with TrueType outlines.

RetroArch without FreeType, as on PaperPlane, cannot read the original's CFF outlines. Needs fonttools (made with 4.60.1)."""
import pathlib

from fontTools.pens.cu2quPen import Cu2QuPen
from fontTools.pens.ttGlyphPen import TTGlyphPen
from fontTools.ttLib import TTFont, newTable

ASSETS = pathlib.Path(__file__).resolve().parent.parent / "assets/minui"

font = TTFont(ASSETS / "BPreplayBold.otf", recalcTimestamp=False)
order = font.getGlyphOrder()
glyphs = font.getGlyphSet()
glyf = newTable("glyf")
glyf.glyphOrder = order
glyf.glyphs = {}
for name in order:
    pen = TTGlyphPen(glyphs)
    glyphs[name].draw(Cu2QuPen(pen, font["head"].unitsPerEm / 2000, reverse_direction=True))
    glyf.glyphs[name] = pen.glyph()
font["loca"] = newTable("loca")
font["glyf"] = glyf
for name in order:
    glyf[name].recalcBounds(glyf)
    font["hmtx"][name] = font["hmtx"][name][0], getattr(glyf[name], "xMin", 0)
maxp = font["maxp"]
maxp.tableVersion = 0x00010000
for field in ("maxTwilightPoints", "maxStorage", "maxFunctionDefs", "maxInstructionDefs", "maxStackElements", "maxSizeOfInstructions"):
    setattr(maxp, field, 0)
maxp.maxZones = 1
for table in ("CFF ", "VORG"):
    if table in font:
        del font[table]
font["post"].formatType = 2.0
font["post"].extraNames = []
font["post"].mapping = {}
font["post"].glyphOrder = order
font.sfntVersion = "\x00\x01\x00\x00"
font.save(ASSETS / "BPreplayBold.ttf")
