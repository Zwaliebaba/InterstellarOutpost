#!/usr/bin/env python3
"""Draw Art/UI/UI-Hud.aseprite: the HUD's pixel-art pieces, one frame, each piece a slice named for what it is.

Design/HUD.md §7 and §10 list the pieces. They were drawn in Apollo, fully opaque, with a `BG` layer under the art and one
frame; the owner made VGA's default 256 colours the palette on 2026-12-13 (ADR-027) and converted the HUD with Vga.lua's
table, so every colour below is the VGA colour its Apollo one became, and this script checks each is one of the 256. The
HUD stays opaque until its panels are redrawn (HUD.md §7). Unlike the Lua recipes beside it, this one needs no Aseprite: it
writes the .aseprite format itself (https://github.com/aseprite/aseprite/blob/main/docs/ase-file-specs.md) with the
standard library, the format Tools/BakeSprites.py reads, so it runs wherever Python does, laid out as Aseprite saves it (a
colour profile, the 256-colour palette, the layers, the slices, then the cels). The output is the same bytes on every run.

  python Tools/ArtGen/Hud.py              rewrite Art/UI/UI-Hud.aseprite
  python Tools/ArtGen/Hud.py <file>       write it somewhere else
"""
import struct
import sys
import zlib
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent.parent))
from BakeSprites import VGA_COLORS  # the palette the bake accepts; this script only checks against it


def vga_palette():
  """VGA's 256 entries in the order of the hardware's table (Vga.lua builds the same list), each as three bytes."""
  dac = [(0, 0, 0), (0, 0, 42), (0, 42, 0), (0, 42, 42), (42, 0, 0), (42, 0, 42), (42, 21, 0), (42, 42, 42),
         (21, 21, 21), (21, 21, 63), (21, 63, 21), (21, 63, 63), (63, 21, 21), (63, 21, 63), (63, 63, 21), (63, 63, 63)]
  dac += [(v, v, v) for v in (0, 5, 8, 11, 14, 17, 20, 24, 28, 32, 36, 40, 45, 50, 56, 63)]
  for a, b, c, d, e in ((0, 16, 31, 47, 63), (31, 39, 47, 55, 63), (45, 49, 54, 58, 63),
                        (0, 7, 14, 21, 28), (14, 17, 21, 24, 28), (20, 22, 24, 26, 28),
                        (0, 4, 8, 12, 16), (8, 10, 12, 14, 16), (11, 12, 13, 15, 16)):
    dac += [(a, a, e), (b, a, e), (c, a, e), (d, a, e), (e, a, e), (e, a, d), (e, a, c), (e, a, b),
            (e, a, a), (e, b, a), (e, c, a), (e, d, a), (e, e, a), (d, e, a), (c, e, a), (b, e, a),
            (a, e, a), (a, e, b), (a, e, c), (a, e, d), (a, e, e), (a, d, e), (a, c, e), (a, b, e)]
  dac += [(0, 0, 0)] * 8
  return [bytes(round(v * 255 / 63) for v in entry) for entry in dac]


VGA = vga_palette()
assert len(VGA) == 256 and {r | g << 8 | b << 16 for r, g, b in VGA} == VGA_COLORS

# The HUD's colours: each the VGA colour (Vga.lua) of the Apollo one the panels were drawn in, which the comments name.
INK = {
  ".": None,
  "k": "000000",  # void, #090a14
  "f": "141414",  # panel fill, #10141f
  "s": "202020",  # shadow, #151d28
  "d": "2d2d2d",  # recess edge, #202e37
  "n": "003971",  # navy edge, unlit side, #253a5e
  "b": "005571",  # blue edge, #3c5e8b
  "l": "007dff",  # lit edge, #4f8fba
  "c": "00beff",  # cyan, #73bed3
  "w": "7ddfff",  # pale cyan, #a4dddb
  "W": "e3e3e3",  # white, #ebede9
  "G": "beff00",  # hull fill, light, #a8ca58
  "g": "55ff55",  # hull fill, #75a743
  "h": "00aa00",  # hull fill, dark, #468232
  "r": "ff0000",  # other side, #cf573c
  "R": "929292",  # rock, lit, #819796
  "m": "717171",  # rock, #577277
  "z": "454545",  # rock, shaded, #394a50
  "O": "ffdf7d",  # ore, lit, #e8c170
  "o": "ffbe00",  # ore, #de9e41
  "u": "ff7d00",  # ore, shaded, #be772b
  "H": "cacaca",  # the hull's lightest step: the faction ramp swaps it, #c7cfcc
  "N": "002041",  # deep navy, #172038
}
for value in INK.values():
  assert value is None or bytes.fromhex(value) in VGA, value

WIDTH, HEIGHT = 48, 32

# Each piece: name, top-left on the canvas, rows of ink, and the nine-patch centre (x, y, w, h) inside it, if it stretches.
PIECES = [
  # A panel: dark fill, its top and left edges lit, its bottom and right in shade, the corners rounded by two pixels.
  ("Panel", (0, 0), [
    "..lll..",
    ".lfffn.",
    "lfffffn",
    "lfffffn",
    "lfffffn",
    ".nfffn.",
    "..nnn..",
  ], (3, 3, 1, 1)),
  # The top bar: one column, stretched across the window; its foot is a lit line over a shadow.
  ("TopBar", (8, 0), ["f"] * 13 + ["b", "l", "s"], None),
  # The minimap's frame: a two-pixel rim with cyan corner brackets, open in the middle so the map shows through.
  ("MinimapFrame", (10, 0), [
    "ccccbbbcccc",
    "csssssssssc",
    "cs.......sc",
    "cs.......sc",
    "bs.......sb",
    "bs.......sb",
    "bs.......sb",
    "cs.......sc",
    "cs.......sc",
    "csssssssssc",
    "ccccbbbcccc",
  ], (4, 4, 3, 3)),
  # A recessed well: the bar track, and the ship's portrait behind it.
  ("Well", (22, 0), [
    "sds",
    "dkd",
    "sds",
  ], (1, 1, 1, 1)),
  # Bar fills, one column each, stretched to the bar's length: light on top.
  ("HullFill", (26, 0), ["G", "g", "h"], None),
  ("ShieldFill", (28, 0), ["w", "c", "l"], None),
  ("Separator", (30, 0), ["n"] * 10, None),
  ("Marker", (32, 0), [
    "wccc",
    "cccc",
    "cccl",
    "ccll",
  ], None),
  ("BlipOwn", (37, 0), [
    ".W.",
    "WWW",
    ".W.",
  ], None),
  ("BlipAlly", (41, 0), ["cc", "cc"], None),
  ("BlipOther", (44, 0), ["rr", "rr"], None),
  # The game's emblem, the chevron the Starbase carries (Design.md, New art from the mockup), in the HUD's cyan.
  ("Emblem", (22, 12), [
    "w...........w",
    "ww.........ww",
    "wcw.......wcw",
    ".wcw.....wcw.",
    ".wccw...wccw.",
    "..wccw.wccw..",
    "..wcccwcccw..",
    "...wcclccw...",
    "...wcllccw...",
    "....wclcw....",
    ".....wcw.....",
  ], None),
  # Added for the Miners (Design/MVP-Mining.md §6). The ore icon: a chunk of rock lit from the top left, as bright as the
  # sample screen's resource icons, with a vein of ore across it.
  ("OreIcon", (37, 5), [
    "..HHR..",
    ".HRRmO.",
    "HRRmOoz",
    "RmmOomz",
    ".mmozz.",
    "..zzd..",
  ], None),
  # A Miner's hold, one column stretched to the ore it carries: the ore's ramp, light on top.
  ("HoldFill", (45, 5), ["O", "o", "u"], None),
  # A selected Miner's row: a cyan rim round a deep navy band, as the sample screen marks its selected fleet.
  ("Highlight", (37, 13), [
    "ccc",
    "cNc",
    "ccc",
  ], (1, 1, 1, 1)),
  # An own Miner on the minimap, in the hull's lightest step so the faction ramp colours it, and the ring round a selected one.
  ("BlipMiner", (41, 13), ["HH", "HH"], None),
  ("BlipSelected", (44, 13), [
    "WWWW",
    "W..W",
    "W..W",
    "WWWW",
  ], None),
]


def pixel_rows():
  canvas = [[None] * WIDTH for _ in range(HEIGHT)]
  for name, (x0, y0), rows, _center in PIECES:
    width = len(rows[0])
    for dy, row in enumerate(rows):
      assert len(row) == width, (name, row)
      for dx, ch in enumerate(row):
        assert canvas[y0 + dy][x0 + dx] is None, (name, dx, dy)
        canvas[y0 + dy][x0 + dx] = INK[ch]
  return canvas


def rgba_bytes(canvas):
  out = bytearray()
  for row in canvas:
    for value in row:
      if value is None:
        out += b"\0\0\0\0"
      else:
        out += bytes(int(value[i:i + 2], 16) for i in (0, 2, 4)) + b"\xff"
  return bytes(out)


def string(text):
  data = text.encode("utf-8")
  return struct.pack("<H", len(data)) + data


def chunk(kind, body):
  return struct.pack("<IH", 6 + len(body), kind) + body


def write(path):
  canvas = pixel_rows()
  chunks = []
  chunks.append(chunk(0x2007, struct.pack("<HHI8x", 1, 0, 0)))  # the sRGB colour profile
  # The VGA palette as the old palette chunk (one packet, a count of 0 meaning 256), so the file opens in Aseprite with it.
  chunks.append(chunk(0x0004, struct.pack("<HBB", 1, 0, 0) + b"".join(VGA)))
  for name in ("BG", "Hud"):
    chunks.append(chunk(0x2004, struct.pack("<HHHHHHB3x", 3, 0, 0, 0, 0, 0, 255) + string(name)))
  for name, (x0, y0), rows, center in PIECES:
    flags = 1 if center else 0
    body = struct.pack("<III", 1, flags, 0) + string(name)
    body += struct.pack("<IiiII", 0, x0, y0, len(rows[0]), len(rows))
    if center:
      body += struct.pack("<iiII", *center)
    chunks.append(chunk(0x2022, body))
  backdrop = bytes.fromhex("000000ff") * (WIDTH * HEIGHT)
  for layer, pixels in ((0, backdrop), (1, rgba_bytes(canvas))):
    body = struct.pack("<HhhBHh5x", layer, 0, 0, 255, 2, 0) + struct.pack("<HH", WIDTH, HEIGHT) + zlib.compress(pixels)
    chunks.append(chunk(0x2005, body))

  frame_body = b"".join(chunks)
  frame = struct.pack("<IHHH2xI", 16 + len(frame_body), 0xF1FA, len(chunks), 100, len(chunks)) + frame_body
  header = struct.pack("<IHHHHHIHII", 128 + len(frame), 0xA5E0, 1, WIDTH, HEIGHT, 32, 1, 100, 0, 0)
  header += struct.pack("<B3xHBBhhHH", 0, len(VGA), 1, 1, 0, 0, 16, 16)
  header += bytes(128 - len(header))
  path.parent.mkdir(parents=True, exist_ok=True)
  path.write_bytes(header + frame)


if __name__ == "__main__":
  write(Path(sys.argv[1]) if len(sys.argv) > 1 else Path(__file__).resolve().parent.parent.parent / "Art" / "UI" / "UI-Hud.aseprite")
