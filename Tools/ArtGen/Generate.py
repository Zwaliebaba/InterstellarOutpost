#!/usr/bin/env python3
"""Regenerate the sprites Claude made from scripts, or check that the scripts still reproduce what is committed.

Every recipe below writes one or more files under Art/. They draw from nothing: the 3D ship and station models in
Models/, rendered by RenderModels.lua, and the procedural stations, decks, effects and icons. (The conversions that once
reworked the owner's hand-drawn stations from git went when those stations became models.)

  python Tools/ArtGen/Generate.py                  every recipe, written into Art/
  python Tools/ArtGen/Generate.py ships stations   only the recipes named
  python Tools/ArtGen/Generate.py --verify         regenerate into a temporary folder and compare the baked result with
                                                   the committed art; writes nothing into Art/
  python Tools/ArtGen/Generate.py --list           the recipes and what they write

Aseprite runs headless; set ASEPRITE if it is not at its default path.
"""

from __future__ import annotations

import argparse
import filecmp
import os
import subprocess
import sys
import tempfile
from collections.abc import Callable
from dataclasses import dataclass
from pathlib import Path

HERE = Path(__file__).resolve().parent
REPO_ROOT = HERE.parent.parent
ART = REPO_ROOT / "Art"
ASEPRITE = Path(os.environ.get("ASEPRITE", r"C:\Program Files\Aseprite\Aseprite.exe"))


class Job:
  """One recipe's run: a scratch folder, and the art root its outputs go to."""

  def __init__(self, work: Path, art: Path) -> None:
    self.work = work
    self.art = art

  def aseprite(self, script: str, **params: str | int) -> None:
    command = [str(ASEPRITE), "-b"]
    for key, value in params.items():
      command += ["--script-param", f"{key}={value}"]
    command += ["--script", str(HERE / script)]
    result = subprocess.run(command, capture_output=True, text=True)
    if result.returncode != 0 or "error" in (result.stdout + result.stderr).lower():
      raise RuntimeError(f"{script} {params}: {result.stdout}{result.stderr}")

  def out(self, relative: str) -> Path:
    path = self.art / relative
    path.parent.mkdir(parents=True, exist_ok=True)
    return path

  def deck(self, source: Path, target: Path, a: int, x0: int, y0: int, depth: int, *extra: str) -> None:
    params: dict[str, str | int] = {"src": source.as_posix(), "out": target.as_posix(), "a": a, "b": a, "x0": x0, "y0": y0, "T": depth}
    for item in extra:
      key, value = item.split("=", 1)
      params[key] = value
    self.aseprite("Deck.lua", **params)


@dataclass
class Recipe:
  name: str
  outputs: list[str]
  run: Callable[[Job], None]
  note: str


# ── Generators ──────────────────────────────────────────────────────────────────────────────────────────────────────

SHIPS = {
  "Frigate": "Spaceships/Spaceship-Frigate.aseprite",
  "ElectronicWarfare": "Spaceships/Spaceship-ElectronicWarfare.aseprite",
  "Battleship": "Spaceships/Spaceship-Battleship.aseprite",
  "Carrier": "Spaceships/Spaceship-Carrier.aseprite",
  "Colonyship": "Spaceships/Spaceship-Colonyship.aseprite",
  "Cruiser": "Spaceships/Spaceship-Cruiser.aseprite",
  "Destroyer": "Spaceships/Spaceship-Destroyer.aseprite",
  "Tanker": "Spaceships/Spaceship-Tanker.aseprite",
  "Freighter": "Spaceships/Spaceship-Freighter.aseprite",
  "Miner": "Spaceships/Spaceship-Miner.aseprite",
  "Probe": "Spaceships/Probe-Voyager1.aseprite",
  "Fighter": "Units/Unit-Fighter.aseprite",
}

# Model, output, footprint tiles, footprint top (the model's headroom, its `up`) and deck depth; None for a station that
# floats with no deck. Every one renders the eight station states (Design/StationStates.md).
STATIONS = [
  ("Radar", "Orbitals/Orbital-Radar.aseprite", 2, 46, 5),
  ("Greenhouse", "Orbitals/Orbital-Greenhouse.aseprite", 2, 14, 5),
  ("Habitat", "Orbitals/Orbital-Habitat.aseprite", 2, 20, 5),
  ("Module", "Orbitals/Orbital-Module.aseprite", 1, 22, 4),
  ("PowerStation", "Structures/Structure-PowerStation.aseprite", 5, None, None),
  ("PowerPlant", "Structures/Structure-PowerPlant.aseprite", 2, 24, 5),
  ("Fusionreactor", "Structures/Structure-Fusionreactor.aseprite", 2, 10, 5),
  # The owner's hand-drawn buildings, redrawn as models after their drawings (StationStates.md §0, item 3).
  ("PlasmaAccelerator", "Orbitals/Orbital-PlasmaAccelerator.aseprite", 2, None, None),
  ("Biosphere", "Orbitals/Orbital-Biosphere.aseprite", 2, 26, 5),
  ("City", "Orbitals/Orbital-City.aseprite", 2, 44, 5),
  ("Depot", "Orbitals/Orbital-Depot.aseprite", 2, 34, 5),
  ("Defenseplatform1", "Orbitals/Orbital-Defenseplatform1.aseprite", 1, None, None),
  ("Spacestation", "Orbitals/Orbital-Spacestation.aseprite", 2, 22, 5),
  ("Satellite", "Orbitals/Orbital-Satellite.aseprite", 1, None, None),
  ("Tradeport", "Orbitals/Orbital-Tradeport.aseprite", 1, None, None),
  ("Aerostat", "Orbitals/Orbital-Aerostat.aseprite", 1, None, None),
  ("Colony", "Orbitals/Orbital-Colony.aseprite", 1, None, None),
  ("Construction", "Orbitals/Orbital-Construction.aseprite", 2, None, None),
  ("Refinery", "Orbitals/Orbital-Refinery.aseprite", 2, 34, 5),
  ("Shipyard", "Orbitals/Orbital-Shipyard.aseprite", 2, 30, 5),
  ("Shipyard1", "Orbitals/Orbital-Shipyard1.aseprite", 2, 40, 5),
  ("Shipyard3", "Orbitals/Orbital-Shipyard3.aseprite", 2, None, None),
  ("Unknown", "Orbitals/Orbital-Unknown.aseprite", 2, 28, 5),
  ("FOB", "Structures/Structure-FOB.aseprite", 2, 32, 5),
  ("Mine", "Structures/Structure-Mine.aseprite", 2, 34, 5),
  # Once 2D scripts after the sample screen; the MiningRig's asteroid is still painted in 2D, behind the model.
  ("MiningRig", "Orbitals/Orbital-MiningRig.aseprite", 2, None, None),
  ("Solarfield", "Orbitals/Orbital-Solarfield.aseprite", 1, None, None),
]

STATES = [(kind, size, depth, headroom) for kind in ("Scaffold", "Wreck") for size, depth, headroom in ((2, 5, 28), (5, 9, 36), (6, 9, 40))]


def ships(job: Job) -> None:
  for model, relative in SHIPS.items():
    job.aseprite("RenderModels.lua", model=model, out=job.out(relative).as_posix())


def stations(job: Job) -> None:
  for model, relative, size, top, depth in STATIONS:
    if top is None:
      job.aseprite("RenderModels.lua", model=model, out=job.out(relative).as_posix())
      continue
    raw = job.work / f"{model}-raw.aseprite"
    job.aseprite("RenderModels.lua", model=model, out=raw.as_posix())
    job.deck(raw, job.out(relative), size, 0, top, depth)


def starbase(job: Job) -> None:
  # A ring station with no deck, after the owner's picture of 2026-12-13.
  job.aseprite("RenderModels.lua", model="Starbase", out=job.out("Orbitals/Orbital-Starbase.aseprite").as_posix())


def environment(job: Job) -> None:
  job.aseprite("Environment.lua", outdir=job.out("Environment/Planet.aseprite").parent.as_posix())


def states(job: Job) -> None:
  for kind, size, depth, headroom in STATES:
    relative = f"Structures/Structure-{kind}-{size}x{size}.aseprite"
    job.aseprite("StationStates.lua", kind=kind.lower(), a=size, b=size, T=depth, up=headroom, out=job.out(relative).as_posix())
  job.aseprite("StationDamage.lua", out=job.out("Effects/Effect-StationDamage.aseprite").as_posix())
  job.aseprite("StationDamage.lua", small="1", out=job.out("Effects/Effect-StationDamage-Small.aseprite").as_posix())


def icons(job: Job) -> None:
  job.aseprite("Icons.lua", icons=job.out("Icons/Icon-ShipClass.aseprite").as_posix(),
               spark=job.out("Effects/Effect-MiningSpark.aseprite").as_posix())


def selection(job: Job) -> None:
  job.aseprite("Selection.lua", out=job.out("UI/UI-Selection.aseprite").as_posix())


def hud(job: Job) -> None:
  # Hud.py writes the .aseprite itself, so this recipe needs no Aseprite.
  subprocess.run([sys.executable, str(HERE / "Hud.py"), str(job.out("UI/UI-Hud.aseprite"))], check=True)


RECIPES = [
  Recipe("ships", list(SHIPS.values()), ships, "the twelve ship models (RenderModels.lua)"),
  Recipe("stations", [s[1] for s in STATIONS], stations, "the 27 station models, most on decks (RenderModels.lua, Deck.lua)"),
  Recipe("starbase", ["Orbitals/Orbital-Starbase.aseprite"], starbase, "the HQ, a ring station (Models/Starbase.lua)"),
  Recipe("environment", [f"Environment/{n}.aseprite" for n in ("Asteroid-Large", "Asteroid-Medium", "Asteroid-Small", "Planet")],
         environment, "asteroids and the planet (Environment.lua)"),
  Recipe("states", [f"Structures/Structure-{k}-{s}x{s}.aseprite" for k, s, _, _ in STATES] + ["Effects/Effect-StationDamage.aseprite", "Effects/Effect-StationDamage-Small.aseprite"],
         states, "wreck and scaffold decks, station damage (StationStates.lua, StationDamage.lua)"),
  Recipe("icons", ["Icons/Icon-ShipClass.aseprite", "Effects/Effect-MiningSpark.aseprite"], icons, "class glyphs and the mining spark (Icons.lua)"),
  Recipe("selection", ["UI/UI-Selection.aseprite"], selection, "the selection bracket and the order marker (Selection.lua)"),
  Recipe("hud", ["UI/UI-Hud.aseprite"], hud, "the HUD's pieces (Hud.py, no Aseprite)"),
]


def bake(art: Path, files: list[Path], out: Path) -> None:
  command = [sys.executable, str(REPO_ROOT / "Tools" / "BakeSprites.py"), "--art", str(art), "--out", str(out)] + [str(f) for f in files]
  subprocess.run(command, check=True, capture_output=True)


def main(argv: list[str] | None = None) -> int:
  parser = argparse.ArgumentParser(description="Regenerate Claude's sprites from Tools/ArtGen, or verify they still match.")
  parser.add_argument("recipes", nargs="*", help="recipes to run (default: all)")
  parser.add_argument("--verify", action="store_true", help="regenerate into a temporary folder and compare the baked output")
  parser.add_argument("--list", action="store_true", help="list the recipes")
  args = parser.parse_args(argv)

  chosen = [r for r in RECIPES if not args.recipes or r.name in args.recipes]
  unknown = set(args.recipes) - {r.name for r in RECIPES}
  if unknown:
    parser.error(f"unknown recipe(s): {', '.join(sorted(unknown))}")
  if args.list:
    for recipe in chosen:
      print(f"{recipe.name:12} {recipe.note}")
      for output in recipe.outputs:
        print(f"{'':12}   Art/{output}")
    return 0
  if not ASEPRITE.is_file():
    print(f"Aseprite not found at {ASEPRITE}; set ASEPRITE.", file=sys.stderr)
    return 1

  with tempfile.TemporaryDirectory(prefix="artgen-") as temp:
    root = Path(temp)
    art = root / "Art" if args.verify else ART
    failures = 0
    for recipe in chosen:
      work = root / "work" / recipe.name
      work.mkdir(parents=True)
      recipe.run(Job(work, art))
      if not args.verify:
        print(f"{recipe.name}: wrote {len(recipe.outputs)} file(s)")
        continue
      generated = [art / o for o in recipe.outputs]
      committed = [ART / o for o in recipe.outputs]
      bake(art, generated, root / "baked-new" / recipe.name)
      bake(ART, committed, root / "baked-ref" / recipe.name)
      for output in recipe.outputs:
        stem = Path(output)
        same = all(filecmp.cmp(root / "baked-new" / recipe.name / stem.parent / (stem.stem + ext),
                               root / "baked-ref" / recipe.name / stem.parent / (stem.stem + ext), shallow=False)
                   for ext in (".dds", ".json"))
        failures += 0 if same else 1
        print(f"{recipe.name:12} {'same' if same else 'DIFFERENT':9} Art/{output}")
    if args.verify:
      total = sum(len(r.outputs) for r in chosen)
      print(f"{total - failures} of {total} sprites reproduce exactly")
      return 1 if failures else 0
  return 0


if __name__ == "__main__":
  sys.exit(main())
