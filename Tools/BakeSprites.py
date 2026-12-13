#!/usr/bin/env python3
"""Bake the Aseprite sprites in Art/ into DDS textures, each with a JSON sidecar.

Design/ADR/ADR-001-sprite-textures.md records what this tool decides and why. In short:

- It reads .aseprite files itself, following the published format
  (https://github.com/aseprite/aseprite/blob/main/docs/ase-file-specs.md), so it needs neither Aseprite nor
  any package outside the Python standard library, and it can run anywhere Python runs, CI included.
- Each .aseprite file becomes one texture: every frame composited without its `BG` layer (normal blending, with
  pixel alpha, cel opacity and layer opacity, as Aseprite does), trimmed to its visible pixels, identical frames
  stored once, packed on shelves with a 1 px gap.
- The texture is uncompressed B8G8R8A8_UNORM with straight alpha and one mip level, so every pixel keeps its exact
  colour, which runtime faction recolouring matches.
- The sidecar carries the frames, tags and slices the game needs, in the art's own canvas coordinates.
- It enforces the art conventions in Design/Design.md and fails instead of guessing: a `BG` bottom layer,
  normal blending only, every drawn pixel one of VGA's default 256 colours (alpha is free), and a footprint slice on
  every station.

Usage:
  python Tools/BakeSprites.py                 # every sprite under Art/ into x64/Sprites/
  python Tools/BakeSprites.py --check         # read and validate only; write nothing
  python Tools/BakeSprites.py Art/Units/Unit-Fighter.aseprite --out some/dir
"""

from __future__ import annotations

import argparse
import fnmatch
import json
import math
import re
import struct
import sys
import time
import zlib
from dataclasses import dataclass, field
from pathlib import Path, PurePosixPath

REPO_ROOT = Path(__file__).resolve().parent.parent
DEFAULT_ART = REPO_ROOT / "Art"
DEFAULT_OUT = REPO_ROOT / "x64" / "Sprites"

# Not game sprites: the drawing guide (exempt from the palette lock, Design.md).
EXCLUDED = ("Isometric Template/*",)

BACKDROP_LAYER = "BG"

# Stations carry a Footprint_<a>x<b> slice: the bounding box of their footprint's diamond, a tiles along +X (screen
# down-right) and b along +Y (screen down-left), on the 32 x 16 tile (Design.md).
FOOTPRINT_FOLDERS = ("Orbitals", "Structures")
FOOTPRINT_NAME = re.compile(r"Footprint_([1-9][0-9]*)x([1-9][0-9]*)")
TILE_HALF_WIDTH_PIXELS = 16
TILE_HALF_HEIGHT_PIXELS = 8

# No frame is shorter than this (Design.md, "Frame durations"). Shorter is a slip in the art, as the Frigate's D7 frames
# at 7 ms were: they flash past faster than a 60 Hz display can show them.
MIN_FRAME_DURATION_MS = 20

# A building's states (Design/StationStates.md §3): none of these, or every one of them, once, and maybe PowerUp.
STATE_TAGS = ("On", "Dark", "Damaged1", "Damaged2", "Damaged3", "Damaged4", "Damaged5", "Destroyed")
OPTIONAL_STATE_TAGS = ("PowerUp",)
BREACH_SLICES = tuple(f"Breach_{n}" for n in range(1, 6))

SHEET_GAP_PIXELS = 1
MAX_TEXTURE_PIXELS = 16384  # D3D12_REQ_TEXTURE2D_U_OR_V_DIMENSION
SIDECAR_VERSION = 1



def _vga_palette() -> frozenset[int]:
  """VGA's default 256 colours, mode 13h (Design.md, "Palette"; ADR-027), each packed as R | G << 8 | B << 16: the 16
  EGA colours, a 16-step grey ramp, nine ramps of 24 hues, and black. A 6-bit DAC level v is v * 255 / 63, rounded."""
  dac = [(0, 0, 0), (0, 0, 42), (0, 42, 0), (0, 42, 42), (42, 0, 0), (42, 0, 42), (42, 21, 0), (42, 42, 42),
         (21, 21, 21), (21, 21, 63), (21, 63, 21), (21, 63, 63), (63, 21, 21), (63, 21, 63), (63, 63, 21), (63, 63, 63)]
  dac += [(v, v, v) for v in (0, 5, 8, 11, 14, 17, 20, 24, 28, 32, 36, 40, 45, 50, 56, 63)]
  for a, b, c, d, e in ((0, 16, 31, 47, 63), (31, 39, 47, 55, 63), (45, 49, 54, 58, 63),
                        (0, 7, 14, 21, 28), (14, 17, 21, 24, 28), (20, 22, 24, 26, 28),
                        (0, 4, 8, 12, 16), (8, 10, 12, 14, 16), (11, 12, 13, 15, 16)):
    dac += [(a, a, e), (b, a, e), (c, a, e), (d, a, e), (e, a, e), (e, a, d), (e, a, c), (e, a, b),
            (e, a, a), (e, b, a), (e, c, a), (e, d, a), (e, e, a), (d, e, a), (c, e, a), (b, e, a),
            (a, e, a), (a, e, b), (a, e, c), (a, e, d), (a, e, e), (a, d, e), (a, c, e), (a, b, e)]
  level = [round(v * 255 / 63) for v in range(64)]
  return frozenset(level[r] | level[g] << 8 | level[b] << 16 for r, g, b in dac)


VGA_COLORS = _vga_palette()
OPAQUE_RUN = re.compile(b"\xff+")
TRANSLUCENT = re.compile(b"[\x01-\xfe]")
VISIBLE = re.compile(b"[\x01-\xff]")

# Aseprite file format constants.
FILE_MAGIC = 0xA5E0
FRAME_MAGIC = 0xF1FA
CHUNK_OLD_PALETTE = 0x0004
CHUNK_LAYER = 0x2004
CHUNK_CEL = 0x2005
CHUNK_TAGS = 0x2018
CHUNK_PALETTE = 0x2019
CHUNK_SLICE = 0x2022
HEADER_LAYER_OPACITY_VALID = 1
HEADER_GROUP_OPACITY_VALID = 2  # groups composited on their own first, then blended with their opacity
HEADER_LAYER_UUIDS = 4
LAYER_VISIBLE = 1
LAYER_REFERENCE = 64
LAYER_NORMAL, LAYER_GROUP, LAYER_TILEMAP = 0, 1, 2
CEL_RAW, CEL_LINKED, CEL_COMPRESSED, CEL_TILEMAP = 0, 1, 2, 3
SLICE_NINE_PATCH, SLICE_PIVOT = 1, 2
TAG_DIRECTIONS = ("forward", "reverse", "pingpong", "pingpongReverse")


class SpriteError(Exception):
  """A file this tool cannot or will not bake. The message says which convention it breaks."""


@dataclass
class Layer:
  name: str
  flags: int
  kind: int
  blend: int
  opacity: int
  parent: int | None


@dataclass
class Cel:
  layer: int
  x: int
  y: int
  opacity: int
  z_index: int
  width: int = 0
  height: int = 0
  rgba: bytes = b""
  linked_frame: int | None = None


@dataclass
class Frame:
  duration_ms: int
  cels: dict[int, Cel] = field(default_factory=dict)


@dataclass
class Sprite:
  width: int
  height: int
  layers: list[Layer] = field(default_factory=list)
  frames: list[Frame] = field(default_factory=list)
  tags: list[dict] = field(default_factory=list)
  slices: list[dict] = field(default_factory=list)


# ── Reading ─────────────────────────────────────────────────────────────────────────────────────────────────────────


def _read_string(data: bytes, pos: int) -> tuple[str, int]:
  (length,) = struct.unpack_from("<H", data, pos)
  start = pos + 2
  return data[start:start + length].decode("utf-8"), start + length


def _to_rgba(raw: bytes, depth: int, palette: list[bytes], transparent_index: int) -> bytes:
  if depth == 32:
    return raw
  if depth == 16:  # grayscale: value, alpha
    out = bytearray(len(raw) * 2)
    out[0::4] = raw[0::2]
    out[1::4] = raw[0::2]
    out[2::4] = raw[0::2]
    out[3::4] = raw[1::2]
    return bytes(out)
  if depth == 8:  # indexed
    lookup = [palette[i] if i < len(palette) else b"\0\0\0\0" for i in range(256)]
    lookup[transparent_index] = b"\0\0\0\0"
    return b"".join(lookup[i] for i in raw)
  raise SpriteError(f"unsupported colour depth {depth}")


def read_sprite(path: Path) -> Sprite:
  data = path.read_bytes()
  if len(data) < 128:
    raise SpriteError("file is too short to be an Aseprite file")
  _size, magic, frame_count, width, height, depth, header_flags = struct.unpack_from("<IHHHHHI", data, 0)
  if magic != FILE_MAGIC:
    raise SpriteError("not an Aseprite file")
  transparent_index = data[28]
  bytes_per_pixel = depth // 8
  sprite = Sprite(width, height)
  palette: list[bytes] = []
  raw_cels: list[tuple[int, Cel, bytes | None, bool]] = []  # frame, cel, pixel bytes, compressed
  level_parents: list[int] = []

  pos = 128
  for frame_index in range(frame_count):
    frame_bytes, frame_magic, old_chunks, duration, _reserved, new_chunks = struct.unpack_from("<IHHH2sI", data, pos)
    if frame_magic != FRAME_MAGIC:
      raise SpriteError(f"frame {frame_index}: bad frame header")
    sprite.frames.append(Frame(duration))
    chunk_pos = pos + 16
    for _ in range(new_chunks or old_chunks):
      chunk_size, chunk_type = struct.unpack_from("<IH", data, chunk_pos)
      body, end = chunk_pos + 6, chunk_pos + chunk_size

      if chunk_type == CHUNK_LAYER:
        flags, kind, level, _w, _h, blend, opacity = struct.unpack_from("<HHHHHHB", data, body)
        name, _ = _read_string(data, body + 16)
        del level_parents[level:]
        parent = level_parents[level - 1] if level > 0 else None
        level_parents.append(len(sprite.layers))
        if not header_flags & HEADER_LAYER_OPACITY_VALID:
          opacity = 255
        if kind == LAYER_GROUP and not header_flags & HEADER_GROUP_OPACITY_VALID:
          blend, opacity = 0, 255  # Aseprite ignores a group's own blend and opacity unless the header says otherwise
        sprite.layers.append(Layer(name, flags, kind, blend, opacity, parent))

      elif chunk_type == CHUNK_CEL:
        layer, x, y, opacity, cel_type, z_index = struct.unpack_from("<HhhBHh", data, body)
        cel = Cel(layer, x, y, opacity, z_index)
        p = body + 16
        if cel_type == CEL_LINKED:
          (cel.linked_frame,) = struct.unpack_from("<H", data, p)
          raw_cels.append((frame_index, cel, None, False))
        elif cel_type in (CEL_RAW, CEL_COMPRESSED):
          cel.width, cel.height = struct.unpack_from("<HH", data, p)
          if cel_type == CEL_RAW:
            raw_cels.append((frame_index, cel, data[p + 4:p + 4 + cel.width * cel.height * bytes_per_pixel], False))
          else:
            raw_cels.append((frame_index, cel, data[p + 4:end], True))
        elif cel_type == CEL_TILEMAP:
          raise SpriteError(f"frame {frame_index}: tilemap cels are not supported")
        else:
          raise SpriteError(f"frame {frame_index}: unknown cel type {cel_type}")

      elif chunk_type == CHUNK_TAGS:
        (count,) = struct.unpack_from("<H", data, body)
        p = body + 10
        for _t in range(count):
          first, last, direction, _repeat = struct.unpack_from("<HHBH", data, p)
          name, p = _read_string(data, p + 17)
          sprite.tags.append({
            "name": name, "from": first, "to": last,
            "direction": TAG_DIRECTIONS[direction] if direction < len(TAG_DIRECTIONS) else "forward",
          })

      elif chunk_type == CHUNK_PALETTE:
        size, first, last = struct.unpack_from("<III", data, body)
        if len(palette) < size:
          palette.extend(b"\0\0\0\0" for _ in range(size - len(palette)))
        p = body + 20
        for i in range(first, last + 1):
          entry_flags, r, g, b, a = struct.unpack_from("<HBBBB", data, p)
          p += 6
          if entry_flags & 1:
            _, p = _read_string(data, p)
          palette[i] = bytes((r, g, b, a))

      elif chunk_type == CHUNK_OLD_PALETTE and not palette:
        (packets,) = struct.unpack_from("<H", data, body)
        p, index = body + 2, 0
        for _p in range(packets):
          skip, count = data[p], data[p + 1] or 256
          p += 2
          index += skip
          for _c in range(count):
            while len(palette) <= index:
              palette.append(b"\0\0\0\0")
            palette[index] = bytes((data[p], data[p + 1], data[p + 2], 255))
            p += 3
            index += 1

      elif chunk_type == CHUNK_SLICE:
        key_count, slice_flags, _reserved2 = struct.unpack_from("<III", data, body)
        name, p = _read_string(data, body + 12)
        keys = []
        for _k in range(key_count):
          frame, x, y, w, h = struct.unpack_from("<IiiII", data, p)
          p += 20
          key = {"frame": frame, "x": x, "y": y, "width": w, "height": h}
          if slice_flags & SLICE_NINE_PATCH:
            cx, cy, cw, ch = struct.unpack_from("<iiII", data, p)
            p += 16
            key["center"] = {"x": cx, "y": cy, "width": cw, "height": ch}
          if slice_flags & SLICE_PIVOT:
            key["pivotX"], key["pivotY"] = struct.unpack_from("<ii", data, p)
            p += 8
          keys.append(key)
        sprite.slices.append({"name": name, "keys": keys})

      chunk_pos = end
    pos += frame_bytes

  for frame_index, cel, pixels, compressed in raw_cels:
    if pixels is not None:
      try:
        raw = zlib.decompress(pixels) if compressed else pixels
      except zlib.error as error:
        raise SpriteError(f"frame {frame_index}: cel image does not decompress ({error})") from None
      if len(raw) != cel.width * cel.height * bytes_per_pixel:
        raise SpriteError(f"frame {frame_index}: cel image has the wrong size")
      cel.rgba = _to_rgba(raw, depth, palette, transparent_index)
    sprite.frames[frame_index].cels[cel.layer] = cel
  return sprite


# ── Compositing ─────────────────────────────────────────────────────────────────────────────────────────────────────


def _drawn_layers(sprite: Sprite) -> dict[int, int]:
  """The layers that end up in the texture, each with its opacity (its own times its groups'), after checking the
  conventions every drawn layer must meet."""
  if not sprite.layers or sprite.layers[0].name != BACKDROP_LAYER:
    raise SpriteError(f"the bottom layer must be named '{BACKDROP_LAYER}'")
  drawn: dict[int, int] = {}
  for index, layer in enumerate(sprite.layers):
    if index == 0 or layer.kind == LAYER_GROUP:
      continue
    chain, shown, opacity = index, True, 255
    while chain is not None:
      ancestor = sprite.layers[chain]
      if not ancestor.flags & LAYER_VISIBLE or ancestor.flags & LAYER_REFERENCE:
        shown = False
        break
      if ancestor.blend != 0:
        raise SpriteError(f"layer '{ancestor.name}' uses a blend mode; only normal blending is allowed")
      if ancestor.kind == LAYER_GROUP and ancestor.opacity != 255:
        raise SpriteError(f"group '{ancestor.name}' has opacity {ancestor.opacity}; give its layers the opacity instead")
      opacity = _mul_un8(opacity, ancestor.opacity)
      chain = ancestor.parent
    if not shown:
      continue
    if layer.kind == LAYER_TILEMAP:
      raise SpriteError(f"layer '{layer.name}' is a tilemap layer, which is not supported")
    drawn[index] = opacity
  return drawn


def _mul_un8(a: int, b: int) -> int:
  """a * b / 255, rounded, in Aseprite's integer arithmetic (MUL_UN8)."""
  t = a * b + 0x80
  return ((t >> 8) + t) >> 8


def _toward_zero(numerator: int, denominator: int) -> int:
  """Integer division that truncates toward zero, as C++ does."""
  quotient = abs(numerator) // denominator
  return quotient if numerator >= 0 else -quotient


def _blend_normal(canvas: bytearray, at: int, source: bytes, offset: int, opacity: int) -> None:
  """One pixel of Aseprite's normal blend (rgba_blender_normal), straight alpha, onto the canvas at byte `at`."""
  sa = _mul_un8(source[offset + 3], opacity)
  if sa == 0:
    return
  ba = canvas[at + 3]
  if ba == 0:
    canvas[at:at + 3] = source[offset:offset + 3]
    canvas[at + 3] = sa
    return
  ra = sa + ba - _mul_un8(ba, sa)
  for channel in range(3):
    backdrop = canvas[at + channel]
    canvas[at + channel] = backdrop + _toward_zero((source[offset + channel] - backdrop) * sa, ra)
  canvas[at + 3] = ra


def _check_palette(cel: Cel) -> None:
  """Every visible pixel of a cel is a VGA colour. The cel is checked, not the composite: translucent layers blended
  over each other make colours between the palette's, as they are meant to."""
  odd = sorted({v & 0xFFFFFF for v in set(memoryview(cel.rgba).cast("I")) if v >> 24 and (v & 0xFFFFFF) not in VGA_COLORS})
  if odd:
    shown = ", ".join(f"#{v & 0xFF:02x}{(v >> 8) & 0xFF:02x}{(v >> 16) & 0xFF:02x}" for v in odd[:5])
    raise SpriteError(f"{len(odd)} colour{'s' if len(odd) > 1 else ''} outside the VGA palette ({shown})")


def _blit(canvas: bytearray, width: int, height: int, cel: Cel, opacity: int) -> None:
  """Draws a cel over the canvas: runs of opaque pixels are copied, everything else is blended."""
  alpha = cel.rgba[3::4]
  for row in range(cel.height):
    y = cel.y + row
    if not 0 <= y < height:
      continue
    row_start = row * cel.width
    if opacity == 255:
      for run in OPAQUE_RUN.finditer(alpha, row_start, row_start + cel.width):
        left = max(cel.x + run.start() - row_start, 0)
        right = min(cel.x + run.end() - row_start, width)
        if left >= right:
          continue
        source = row_start + left - cel.x
        canvas[(y * width + left) * 4:(y * width + right) * 4] = cel.rgba[source * 4:(source + right - left) * 4]
    blended = TRANSLUCENT if opacity == 255 else VISIBLE
    for pixel in blended.finditer(alpha, row_start, row_start + cel.width):
      x = cel.x + pixel.start() - row_start
      if 0 <= x < width:
        _blend_normal(canvas, (y * width + x) * 4, cel.rgba, pixel.start() * 4, opacity)


def composite_frame(sprite: Sprite, frame_index: int, drawn: dict[int, int]) -> bytearray:
  frame = sprite.frames[frame_index]
  cels = []
  for layer in drawn:
    cel = frame.cels.get(layer)
    if cel is None:
      continue
    if cel.linked_frame is not None:
      target = sprite.frames[cel.linked_frame].cels.get(layer)
      if target is None or target.linked_frame is not None:
        raise SpriteError(f"frame {frame_index}: linked cel on '{sprite.layers[layer].name}' has no source")
      cel = Cel(layer, target.x, target.y, target.opacity, cel.z_index, target.width, target.height, target.rgba)
    cels.append(cel)
  cels.sort(key=lambda c: (c.layer + c.z_index, c.z_index))  # the format's draw order for z-indexed cels

  canvas = bytearray(sprite.width * sprite.height * 4)
  for cel in cels:
    try:
      _check_palette(cel)
    except SpriteError as error:
      raise SpriteError(f"frame {frame_index}, layer '{sprite.layers[cel.layer].name}': {error}") from None
    _blit(canvas, sprite.width, sprite.height, cel, _mul_un8(cel.opacity, drawn[cel.layer]))
  return canvas


def check_footprint(sprite: Sprite, relative: PurePosixPath) -> None:
  """A station has exactly one footprint slice, and its rectangle is the diamond its name gives, in every frame."""
  footprints = [s for s in sprite.slices if s["name"].startswith("Footprint")]
  if not footprints:
    if relative.parts[0] in FOOTPRINT_FOLDERS:
      raise SpriteError("a station needs a Footprint_<a>x<b> slice")
    return
  if len(footprints) > 1:
    raise SpriteError(f"{len(footprints)} footprint slices; a sprite has one")
  footprint = footprints[0]
  match = FOOTPRINT_NAME.fullmatch(footprint["name"])
  if not match:
    raise SpriteError(f"slice '{footprint['name']}' is not named Footprint_<a>x<b>")
  if len(footprint["keys"]) != 1 or footprint["keys"][0]["frame"] != 0:
    raise SpriteError(f"slice '{footprint['name']}' changes between frames; a footprint is the same in every frame")
  key = footprint["keys"][0]
  tiles = int(match[1]) + int(match[2])
  width, height = tiles * TILE_HALF_WIDTH_PIXELS, tiles * TILE_HALF_HEIGHT_PIXELS
  if (key["width"], key["height"]) != (width, height):
    raise SpriteError(f"slice '{footprint['name']}' is {key['width']}x{key['height']}; its diamond is {width}x{height}")
  if key["x"] < 0 or key["y"] < 0 or key["x"] + width > sprite.width or key["y"] + height > sprite.height:
    raise SpriteError(f"slice '{footprint['name']}' reaches outside the canvas")


def check_states(sprite: Sprite, relative: PurePosixPath) -> None:
  """A building with any state tag has all eight, no other tags but PowerUp, and its five breach points
  (Design/StationStates.md §3). A building without states has one animation, tagged or not."""
  names = [tag["name"] for tag in sprite.tags]
  if relative.parts[0] not in FOOTPRINT_FOLDERS or not any(name in STATE_TAGS for name in names):
    return
  missing = [name for name in STATE_TAGS if name not in names]
  if missing:
    raise SpriteError(f"a building with tags needs all eight states; missing {', '.join(missing)}")
  unknown = sorted({name for name in names if name not in STATE_TAGS + OPTIONAL_STATE_TAGS})
  if unknown:
    raise SpriteError(f"tag{'s' if len(unknown) > 1 else ''} {', '.join(unknown)} {'are' if len(unknown) > 1 else 'is'} not a state")
  repeated = sorted({name for name in names if names.count(name) > 1})
  if repeated:
    raise SpriteError(f"state{'s' if len(repeated) > 1 else ''} {', '.join(repeated)} tagged more than once")
  slices = {s["name"]: s for s in sprite.slices}
  for name in BREACH_SLICES:
    breach = slices.get(name)
    if breach is None:
      raise SpriteError(f"a building with states needs the slices {', '.join(BREACH_SLICES)}; missing {name}")
    key = breach["keys"][0]
    if len(breach["keys"]) != 1 or (key["width"], key["height"]) != (1, 1):
      raise SpriteError(f"slice '{name}' is a 1 x 1 point, the same in every frame")


def check_durations(sprite: Sprite) -> None:
  """Every frame lasts at least MIN_FRAME_DURATION_MS."""
  short = [(index, frame.duration_ms) for index, frame in enumerate(sprite.frames)
           if frame.duration_ms < MIN_FRAME_DURATION_MS]
  if short:
    shown = ", ".join(f"frame {index} at {duration_ms} ms" for index, duration_ms in short[:5])
    more = f" and {len(short) - 5} more" if len(short) > 5 else ""
    raise SpriteError(f"{shown}{more}; no frame may be shorter than {MIN_FRAME_DURATION_MS} ms")


def _trim(canvas: bytearray, width: int, height: int) -> tuple[int, int, int, int, bytes] | None:
  """The opaque bounding box of a frame and its pixels, or None for an empty frame."""
  alpha = bytes(canvas[3::4])
  top = bottom = None
  left, right = width, 0
  for y in range(height):
    row = alpha[y * width:(y + 1) * width]
    lead = width - len(row.lstrip(b"\0"))
    if lead == width:
      continue
    top = y if top is None else top
    bottom = y
    left = min(left, lead)
    right = max(right, len(row.rstrip(b"\0")))
  if top is None:
    return None
  rows = (canvas[(y * width + left) * 4:(y * width + right) * 4] for y in range(top, bottom + 1))
  return left, top, right - left, bottom - top + 1, b"".join(rows)


# ── Packing and writing ─────────────────────────────────────────────────────────────────────────────────────────────


@dataclass
class Sheet:
  width: int
  height: int
  rgba: bytearray
  cells: list[dict]
  frames: list[dict]


def bake(sprite: Sprite) -> Sheet:
  drawn = _drawn_layers(sprite)
  images: list[tuple[int, int, bytes]] = []
  image_index: dict[tuple[int, int, bytes], int] = {}
  frames = []
  for frame_index, frame in enumerate(sprite.frames):
    trimmed = _trim(composite_frame(sprite, frame_index, drawn), sprite.width, sprite.height)
    if trimmed is None:
      frames.append({"cell": None, "offsetX": 0, "offsetY": 0, "durationMs": frame.duration_ms})
      continue
    left, top, w, h, pixels = trimmed
    key = (w, h, pixels)
    if key not in image_index:
      image_index[key] = len(images)
      images.append(key)
    frames.append({"cell": image_index[key], "offsetX": left, "offsetY": top, "durationMs": frame.duration_ms})
  if not images:
    raise SpriteError("no frame has any opaque pixel")

  # Shelf packing: tallest first, rows as wide as a square of the same area.
  area = sum((w + SHEET_GAP_PIXELS) * (h + SHEET_GAP_PIXELS) for w, h, _ in images)
  shelf_width = max(max(w for w, _, _ in images), math.ceil(math.sqrt(area)))
  placed = [(0, 0)] * len(images)
  x = y = shelf_height = 0
  for i in sorted(range(len(images)), key=lambda i: (-images[i][1], -images[i][0])):
    w, h, _ = images[i]
    if x > 0 and x + w > shelf_width:
      x, y, shelf_height = 0, y + shelf_height + SHEET_GAP_PIXELS, 0
    placed[i] = (x, y)
    x += w + SHEET_GAP_PIXELS
    shelf_height = max(shelf_height, h)
  width = max(px + images[i][0] for i, (px, _) in enumerate(placed))
  height = max(py + images[i][1] for i, (_, py) in enumerate(placed))
  if width > MAX_TEXTURE_PIXELS or height > MAX_TEXTURE_PIXELS:
    raise SpriteError(f"the sheet would be {width}x{height}, over the {MAX_TEXTURE_PIXELS} px texture limit")

  rgba = bytearray(width * height * 4)
  cells = []
  for (w, h, pixels), (px, py) in zip(images, placed):
    for row in range(h):
      start = ((py + row) * width + px) * 4
      rgba[start:start + w * 4] = pixels[row * w * 4:(row + 1) * w * 4]
    cells.append({"x": px, "y": py, "width": w, "height": h})
  return Sheet(width, height, rgba, cells, frames)


def write_dds(path: Path, width: int, height: int, rgba: bytearray) -> None:
  """An uncompressed DXGI_FORMAT_B8G8R8A8_UNORM texture with one mip level, in the legacy DDS header."""
  bgra = bytearray(rgba)
  bgra[0::4] = rgba[2::4]
  bgra[2::4] = rgba[0::4]
  flags = 0x1 | 0x2 | 0x4 | 0x8 | 0x1000  # CAPS | HEIGHT | WIDTH | PITCH | PIXELFORMAT
  header = (
    b"DDS "
    + struct.pack("<7I", 124, flags, height, width, width * 4, 0, 0)
    + bytes(44)
    + struct.pack("<8I", 32, 0x41, 0, 32, 0x00FF0000, 0x0000FF00, 0x000000FF, 0xFF000000)  # RGB | ALPHAPIXELS
    + struct.pack("<5I", 0x1000, 0, 0, 0, 0)  # DDSCAPS_TEXTURE
  )
  path.write_bytes(header + bgra)


def write_sidecar(path: Path, source: str, texture: str, sprite: Sprite, sheet: Sheet) -> None:
  sidecar = {
    "version": SIDECAR_VERSION,
    "source": source,
    "texture": texture,
    "textureFormat": "B8G8R8A8_UNORM",
    "textureWidth": sheet.width,
    "textureHeight": sheet.height,
    "canvasWidth": sprite.width,
    "canvasHeight": sprite.height,
    "cells": sheet.cells,
    "frames": sheet.frames,
    "tags": sprite.tags,
    "slices": sorted(sprite.slices, key=lambda s: s["name"]),  # by name: the order Aseprite stores them in is not meaningful
  }
  path.write_text(json.dumps(sidecar, indent=2) + "\n", encoding="utf-8", newline="\n")


# ── Command line ────────────────────────────────────────────────────────────────────────────────────────────────────


def discover(art: Path) -> list[Path]:
  found = []
  for path in sorted(art.rglob("*.aseprite")):
    relative = PurePosixPath(path.relative_to(art).as_posix())
    if not any(fnmatch.fnmatchcase(str(relative), pattern) for pattern in EXCLUDED):
      found.append(path)
  return found


def main(argv: list[str] | None = None) -> int:
  parser = argparse.ArgumentParser(description="Bake Aseprite sprites into DDS textures with JSON sidecars.")
  parser.add_argument("files", nargs="*", type=Path,
                      help="files to bake; default: every sprite under --art except the excluded guides and sheets")
  parser.add_argument("--art", type=Path, default=DEFAULT_ART, help="the art folder (default: Art/)")
  parser.add_argument("--out", type=Path, default=DEFAULT_OUT, help="the output folder (default: x64/Sprites/)")
  parser.add_argument("--check", action="store_true", help="read and validate only; write nothing")
  args = parser.parse_args(argv)

  art = args.art.resolve()
  files = [f.resolve() for f in args.files] or discover(art)
  started = time.perf_counter()
  failures = written_bytes = 0
  for path in files:
    try:
      relative = PurePosixPath(path.relative_to(art).as_posix())
    except ValueError:
      relative = PurePosixPath(path.name)
    try:
      sprite = read_sprite(path)
      check_footprint(sprite, relative)
      check_states(sprite, relative)
      check_durations(sprite)
      sheet = bake(sprite)
    except SpriteError as error:
      failures += 1
      print(f"{relative}: ERROR {error}", file=sys.stderr)
      continue
    line = f"{relative}: {len(sprite.frames)} frames, {len(sheet.cells)} cells, {sheet.width}x{sheet.height}"
    if not args.check:
      target = args.out / relative.parent
      target.mkdir(parents=True, exist_ok=True)
      dds = target / (path.stem + ".dds")
      write_dds(dds, sheet.width, sheet.height, sheet.rgba)
      write_sidecar(target / (path.stem + ".json"), str(relative), dds.name, sprite, sheet)
      written_bytes += dds.stat().st_size
    print(line)

  seconds = time.perf_counter() - started
  verb = "checked" if args.check else f"baked, {written_bytes / 1024:.0f} KiB of DDS written"
  print(f"{len(files) - failures} of {len(files)} sprites {verb} in {seconds:.1f} s")
  return 1 if failures else 0


if __name__ == "__main__":
  sys.exit(main())
