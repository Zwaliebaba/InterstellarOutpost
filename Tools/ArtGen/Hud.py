#!/usr/bin/env python3
"""Draw Art/UI/UI-Hud.aseprite: the HUD's pixel-art pieces, one frame, each piece a slice named for what it is.

Design/HUD.md §7 and §10 list the pieces. They were drawn in Apollo, fully opaque, with a `BG` layer under the art and one
frame; the owner made EGA's 64 colours the palette on 2026-12-13 (ADR-028) and converted the HUD with Ega.lua's table, so
every colour below is the EGA colour its Apollo one became, and this script checks each channel is 00, 55, AA or FF. The
HUD stays opaque until its panels are redrawn (HUD.md §7). Unlike the Lua recipes beside it, this one needs no Aseprite: it writes the .aseprite
format itself (https://github.com/aseprite/aseprite/blob/main/docs/ase-file-specs.md) with the standard library, the
format Tools/BakeSprites.py reads, so it runs wherever Python does, laid out as Aseprite saves it (a colour profile, the
64-colour palette, the layers, the slices, then the cel). The output is the same bytes on every run.

  python Tools/ArtGen/Hud.py              rewrite Art/UI/UI-Hud.aseprite
  python Tools/ArtGen/Hud.py <file>       write it somewhere else
"""
import struct
import sys
import zlib
from pathlib import Path

EGA_LEVELS = (0x00, 0x55, 0xAA, 0xFF)
EGA = [bytes((r, g, b)) for r in EGA_LEVELS for g in EGA_LEVELS for b in EGA_LEVELS]

# The HUD's colours: each the EGA colour (Ega.lua) of the Apollo one the panels were drawn in, which the comments name.
INK = {
  ".": None,
  "k": "000000",  # void, #090a14
  "f": "000000",  # panel fill, #10141f
  "s": "000000",  # shadow, #151d28
  "d": "000055",  # recess edge, #202e37
  "n": "0000aa",  # navy edge, unlit side, #253a5e
  "b": "0055aa",  # blue edge, #3c5e8b
  "l": "0055ff",  # lit edge, #4f8fba
  "c": "55aaff",  # cyan, #73bed3
  "w": "55ffff",  # pale cyan, #a4dddb
  "W": "ffffff",  # white, #ebede9
  "G": "aaff55",  # hull fill, light, #a8ca58
  "g": "55ff55",  # hull fill, #75a743
  "h": "55aa55",  # hull fill, dark, #468232
  "r": "ff5555",  # other side, #cf573c
  "R": "55aaaa",  # rock, lit, #819796
  "m": "555555",  # rock, #577277
  "z": "555555",  # rock, shaded, #394a50
  "O": "ffaa55",  # ore, lit, #e8c170
  "o": "ffaa00",  # ore, #de9e41
  "u": "ff5500",  # ore, shaded, #be772b
  "H": "aaffff",  # the hull's lightest step: the faction ramp swaps it, #c7cfcc
  "N": "000055",  # deep navy, #172038
}
for value in INK.values():
  assert value is None or bytes.fromhex(value) in EGA, value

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
  # The EGA palette as the old palette chunk, so the file opens in Aseprite with it.
  chunks.append(chunk(0x0004, struct.pack("<HBB", 1, 0, len(EGA)) + b"".join(EGA)))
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
  header += struct.pack("<B3xHBBhhHH", 0, len(EGA), 1, 1, 0, 0, 16, 16)
  header += bytes(128 - len(header))
  path.parent.mkdir(parents=True, exist_ok=True)
  path.write_bytes(header + frame)


if __name__ == "__main__":
  write(Path(sys.argv[1]) if len(sys.argv) > 1 else Path(__file__).resolve().parent.parent.parent / "Art" / "UI" / "UI-Hud.aseprite")
