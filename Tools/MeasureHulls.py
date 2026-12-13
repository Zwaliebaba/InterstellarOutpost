#!/usr/bin/env python3
"""Measure each ship's drawn hull in world tiles, as the hull boxes shots strike are sized (ADR-033).

For every facing of a ship (its `Idle_D<n>` tag), the first frame is composited as BakeSprites.py composites it, and every
pixel drawn at least half opaque is taken back from the screen to the world plane through the isometric projection (a tile is
a 32 x 16 diamond; world +X runs screen down-right, +Y screen down-left). Each pixel's centre is then measured from the
facing's `Pivot_D<n>` slice, which is where the game anchors the ship's position, along the art's own axis (`Gun_D<n>` minus
`Engine_D<n>`, or `Pivot_D<n>` minus `Engine_D<n>` for a ship with no gun) and across it. The furthest pixel back, forward
and to each side gives that facing's extent; the table is the median over the facings, with the range.

It also checks the art against the code: the largest angle, over the facings, between the art's axis and the heading the game
flies on, `Neuron::DirectionVector(D<n>)`, which is (-sin a, cos a) for a = 5.625 (n - 1) degrees (NeuronCore/Direction.cpp).
A hull box turns with that heading, so a large angle would put the box askew on the sprite.

Usage:
  python Tools/MeasureHulls.py Frigate Destroyer Miner      # Art/Spaceships/Spaceship-<name>.aseprite
"""

from __future__ import annotations

import argparse
import math
import re
import statistics
import sys
from pathlib import Path

import BakeSprites

SPACESHIPS = BakeSprites.DEFAULT_ART / "Spaceships"
IDLE_TAG = re.compile(r"Idle_D([0-9]+)")
DIRECTION_STEP_DEGREES = 5.625
OPAQUE_ALPHA = 128


def screen_to_world(x_pixels: float, y_pixels: float) -> tuple[float, float]:
  """A screen offset in pixels as a world offset in tiles: the inverse of Neuron::Project."""
  across = x_pixels / BakeSprites.TILE_HALF_WIDTH_PIXELS
  down = y_pixels / BakeSprites.TILE_HALF_HEIGHT_PIXELS
  return (across + down) / 2.0, (down - across) / 2.0


def direction_vector(number: int) -> tuple[float, float]:
  """Neuron::DirectionVector(D<number>): D1 is world +Y, each step 5.625 degrees clockwise on screen."""
  angle = math.radians((number - 1) * DIRECTION_STEP_DEGREES)
  return -math.sin(angle), math.cos(angle)


def angle_between_degrees(a: tuple[float, float], b: tuple[float, float]) -> float:
  """The angle from b to a, signed: positive when a is turned clockwise on screen from b."""
  dot = a[0] * b[0] + a[1] * b[1]
  cross = a[0] * b[1] - a[1] * b[0]
  return math.degrees(math.atan2(cross, dot))


def measure(name: str) -> dict[str, list[float]]:
  """Per facing: the hull's extent back, front, left and right of the pivot, and the art axis' signed angle off the heading."""
  sprite = BakeSprites.read_sprite(SPACESHIPS / f"Spaceship-{name}.aseprite")
  drawn = BakeSprites._drawn_layers(sprite)
  slices = {piece["name"]: piece["keys"][0] for piece in sprite.slices}
  extents: dict[str, list[float]] = {"back": [], "front": [], "left": [], "right": [], "angle": []}
  for tag in sprite.tags:
    match = IDLE_TAG.fullmatch(tag["name"])
    if not match:
      continue
    number = int(match.group(1))
    canvas = BakeSprites.composite_frame(sprite, tag["from"], drawn)
    pivot = slices[f"Pivot_D{number}"]
    engine = slices[f"Engine_D{number}"]
    nose = slices.get(f"Gun_D{number}", pivot)
    axis_x, axis_y = screen_to_world(nose["x"] - engine["x"], nose["y"] - engine["y"])
    length = math.hypot(axis_x, axis_y)
    axis_x, axis_y = axis_x / length, axis_y / length
    along: list[float] = []
    across: list[float] = []
    for y in range(sprite.height):
      for x in range(sprite.width):
        if canvas[(y * sprite.width + x) * 4 + 3] < OPAQUE_ALPHA:
          continue
        world_x, world_y = screen_to_world(x + 0.5 - pivot["x"], y + 0.5 - pivot["y"])
        along.append(world_x * axis_x + world_y * axis_y)
        across.append(world_y * axis_x - world_x * axis_y)
    extents["back"].append(-min(along))
    extents["front"].append(max(along))
    extents["left"].append(-min(across))
    extents["right"].append(max(across))
    extents["angle"].append(angle_between_degrees((axis_x, axis_y), direction_vector(number)))
  return extents


def main(argv: list[str] | None = None) -> int:
  parser = argparse.ArgumentParser(description="Measure ships' drawn hulls in world tiles, along and across their heading.")
  parser.add_argument("ships", nargs="+", help="ship names, as in Art/Spaceships/Spaceship-<name>.aseprite")
  args = parser.parse_args(argv)

  # The half width is the mean of the two sides' medians: the box is centred on the pivot across the heading.
  print(f"{'Class':<10} {'back':>6} {'front':>6} {'left':>6} {'right':>6} {'half width':>11}   art axis to heading: largest, median")
  for name in args.ships:
    extents = measure(name)
    if not extents["angle"]:
      print(f"{name}: no Idle_D<n> tags", file=sys.stderr)
      return 1
    medians = {label: statistics.median(values) for label, values in extents.items()}
    largest = max(abs(angle) for angle in extents["angle"])
    print(f"{name:<10} {medians['back']:6.2f} {medians['front']:6.2f} {medians['left']:6.2f} {medians['right']:6.2f} "
          f"{(medians['left'] + medians['right']) / 2.0:11.2f}   {largest:.1f} degrees, {medians['angle']:+.1f} degrees")
    for label in ("back", "front", "left", "right"):
      values = extents[label]
      print(f"  {label}: range {min(values):.2f} to {max(values):.2f} over {len(values)} facings")
  return 0


if __name__ == "__main__":
  sys.exit(main())
