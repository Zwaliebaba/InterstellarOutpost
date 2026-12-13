#!/usr/bin/env python3
"""Regenerate the sprites Claude made from scripts, or check that the scripts still reproduce what is committed.

Every recipe below writes one or more files under Art/. Generators draw from nothing (the 3D ship and station models in
Models/, rendered by RenderModels.lua, and the procedural stations, decks, effects and icons). Conversions rework the
owner's original art, read from the git revision just before it was converted, so they never stack on their own output.

  python Tools/ArtGen/Generate.py                  every recipe, written into Art/
  python Tools/ArtGen/Generate.py ships decks      only the recipes named
  python Tools/ArtGen/Generate.py --verify         regenerate into a temporary folder and compare the baked result with
                                                   the committed art; writes nothing into Art/
  python Tools/ArtGen/Generate.py --list           the recipes and what they write

Aseprite runs headless; set ASEPRITE if it is not at its default path. Needs git (for the conversions' inputs).
"""

from __future__ import annotations

import argparse
import filecmp
import os
import shutil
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

  def from_git(self, revision: str, relative: str, folder: str) -> Path:
    """The file Art/<relative> as it was at <revision>, copied into the scratch folder and converted to EGA."""
    target = self.work / folder / Path(relative).name
    target.parent.mkdir(parents=True, exist_ok=True)
    blob = subprocess.run(["git", "show", f"{revision}:Art/{relative}"], cwd=REPO_ROOT, capture_output=True, check=True).stdout
    target.write_bytes(blob)
    self.aseprite("Ega.lua", f=target.as_posix())  # the originals are in Apollo; the scripts work in EGA (ADR-028)
    return target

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

# Model, output, footprint tiles, footprint top (the model's headroom) and deck depth.
STATIONS = [
  ("Radar", "Orbitals/Orbital-Radar.aseprite", 2, 46, 5),
  ("Greenhouse", "Orbitals/Orbital-Greenhouse.aseprite", 2, 14, 5),
  ("Habitat", "Orbitals/Orbital-Habitat.aseprite", 2, 20, 5),
  ("Module", "Orbitals/Orbital-Module.aseprite", 1, 22, 4),
  ("PowerStation", "Structures/Structure-PowerStation.aseprite", 5, 40, 9),
  ("PowerPlant", "Structures/Structure-PowerPlant.aseprite", 2, 24, 5),
  ("Fusionreactor", "Structures/Structure-Fusionreactor.aseprite", 2, 10, 5),
]

STATES = [(kind, size, depth, headroom) for kind in ("Scaffold", "Wreck") for size, depth, headroom in ((2, 5, 28), (5, 9, 36), (6, 9, 40))]


def ships(job: Job) -> None:
  for model, relative in SHIPS.items():
    job.aseprite("RenderModels.lua", model=model, out=job.out(relative).as_posix())


def stations(job: Job) -> None:
  for model, relative, size, top, depth in STATIONS:
    raw = job.work / f"{model}-raw.aseprite"
    job.aseprite("RenderModels.lua", model=model, out=raw.as_posix())
    job.deck(raw, job.out(relative), size, 0, top, depth)


def starbase(job: Job) -> None:
  raw = job.work / "Starbase-raw.aseprite"
  job.aseprite("Starbase.lua", out=raw.as_posix())
  decked = job.work / "accents" / "Orbital-Starbase.aseprite"
  decked.parent.mkdir(parents=True, exist_ok=True)
  job.deck(raw, decked, 6, 0, 44, 9)
  job.aseprite("Accents.lua", dir=decked.parent.as_posix())
  shutil.copyfile(decked, job.out("Orbitals/Orbital-Starbase.aseprite"))


def environment(job: Job) -> None:
  job.aseprite("MiningRig.lua", out=job.out("Orbitals/Orbital-MiningRig.aseprite").as_posix())
  job.aseprite("Environment.lua", outdir=job.out("Environment/Planet.aseprite").parent.as_posix())
  job.aseprite("Solarfield.lua", out=job.out("Orbitals/Orbital-Solarfield.aseprite").as_posix())


def states(job: Job) -> None:
  for kind, size, depth, headroom in STATES:
    relative = f"Structures/Structure-{kind}-{size}x{size}.aseprite"
    job.aseprite("StationStates.lua", kind=kind.lower(), a=size, b=size, T=depth, up=headroom, out=job.out(relative).as_posix())
  job.aseprite("StationDamage.lua", out=job.out("Effects/Effect-StationDamage.aseprite").as_posix())


def icons(job: Job) -> None:
  job.aseprite("Icons.lua", icons=job.out("Icons/Icon-ShipClass.aseprite").as_posix(),
               spark=job.out("Effects/Effect-MiningSpark.aseprite").as_posix())


def selection(job: Job) -> None:
  job.aseprite("Selection.lua", out=job.out("UI/UI-Selection.aseprite").as_posix())


def hud(job: Job) -> None:
  # Hud.py writes the .aseprite itself, so this recipe needs no Aseprite.
  subprocess.run([sys.executable, str(HERE / "Hud.py"), str(job.out("UI/UI-Hud.aseprite"))], check=True)


# ── Conversions of the owner's art ──────────────────────────────────────────────────────────────────────────────────

# Commit 2dc2eb25 put eleven stations on lit decks. The structures had first had darker decks (8c3ee13e), so their
# input is the art before that; the rest come from just before 2dc2eb25. Name, input revision, deck and Deck.lua extras.
# The PowerStation, the PowerPlant and the Fusionreactor were among them until they became models (STATIONS).
SHADOW = "recolor=#000055>#000055,#005500>#000055"
DECKED = [
  ("Structures/Structure-Mine", "8c3ee13e~1", 2, 24, 31, 5, ("delete=Layer 5", "clip=shadow", "cliponly=#005500", SHADOW)),
  ("Structures/Structure-FOB", "8c3ee13e~1", 2, 0, 23, 5, ("delete=Layer 6", "clip=Layer 8", SHADOW)),
  ("Orbitals/Orbital-Biosphere", "2dc2eb25~1", 2, 0, 29, 5, ()),
  ("Orbitals/Orbital-City", "2dc2eb25~1", 2, 0, 38, 5, ()),
  ("Orbitals/Orbital-Depot", "2dc2eb25~1", 2, 0, 24, 5, ()),
  ("Orbitals/Orbital-Refinery", "2dc2eb25~1", 2, 0, 29, 5, ()),
  ("Orbitals/Orbital-Unknown", "2dc2eb25~1", 2, 0, 24, 5, ()),
  ("Orbitals/Orbital-Shipyard", "2dc2eb25~1", 2, 0, 26, 5, ()),
]

# Commit 7ab072c8 reworked the remaining orbitals in place (Orbitals.lua) and put two of them on decks.
REWORKED = ["PlasmaAccelerator", "Tradeport", "Satellite", "Defenseplatform1", "Colony", "Construction", "Shipyard3", "Aerostat"]
DECKED_LATER = [("Orbitals/Orbital-Spacestation", 0, 22), ("Orbitals/Orbital-Shipyard1", 22, 50)]


def decks(job: Job) -> None:
  folder = job.work / "decked"
  for relative, revision, size, x0, y0, depth, extra in DECKED:
    source = job.from_git(revision, relative + ".aseprite", "original")
    job.deck(source, folder / Path(relative + ".aseprite").name, size, x0, y0, depth, *extra)
  job.aseprite("Accents.lua", dir=folder.as_posix())
  for relative, *_ in DECKED:
    shutil.copyfile(folder / Path(relative + ".aseprite").name, job.out(relative + ".aseprite"))


def orbitals(job: Job) -> None:
  folder = job.work / "orbitals"
  for name in REWORKED:
    job.from_git("7ab072c8~1", f"Orbitals/Orbital-{name}.aseprite", "orbitals")
  job.aseprite("Orbitals.lua", dir=folder.as_posix())
  for relative, x0, y0 in DECKED_LATER:
    source = job.from_git("7ab072c8~1", relative + ".aseprite", "original")
    job.deck(source, folder / Path(relative + ".aseprite").name, 2, x0, y0, 5)
  job.aseprite("Accents.lua", dir=folder.as_posix())
  for name in REWORKED:
    shutil.copyfile(folder / f"Orbital-{name}.aseprite", job.out(f"Orbitals/Orbital-{name}.aseprite"))
  for relative, *_ in DECKED_LATER:
    shutil.copyfile(folder / Path(relative + ".aseprite").name, job.out(relative + ".aseprite"))




RECIPES = [
  Recipe("ships", list(SHIPS.values()), ships, "the twelve ship models (RenderModels.lua)"),
  Recipe("stations", [s[1] for s in STATIONS], stations, "the seven station models on decks (RenderModels.lua, Deck.lua)"),
  Recipe("starbase", ["Orbitals/Orbital-Starbase.aseprite"], starbase, "the HQ (Starbase.lua, Deck.lua, Accents.lua)"),
  Recipe("environment", ["Orbitals/Orbital-MiningRig.aseprite", "Orbitals/Orbital-Solarfield.aseprite"]
         + [f"Environment/{n}.aseprite" for n in ("Asteroid-Large", "Asteroid-Medium", "Asteroid-Small", "Planet")],
         environment, "the mining rig, the solar field, asteroids and planet (MiningRig.lua, Solarfield.lua, Environment.lua)"),
  Recipe("states", [f"Structures/Structure-{k}-{s}x{s}.aseprite" for k, s, _, _ in STATES] + ["Effects/Effect-StationDamage.aseprite"],
         states, "wreck and scaffold decks, station damage (StationStates.lua, StationDamage.lua)"),
  Recipe("icons", ["Icons/Icon-ShipClass.aseprite", "Effects/Effect-MiningSpark.aseprite"], icons, "class glyphs and the mining spark (Icons.lua)"),
  Recipe("selection", ["UI/UI-Selection.aseprite"], selection, "the selection bracket and the order marker (Selection.lua)"),
  Recipe("hud", ["UI/UI-Hud.aseprite"], hud, "the HUD's pieces (Hud.py, no Aseprite)"),
  Recipe("decks", [d[0] + ".aseprite" for d in DECKED], decks, "conversion: eight stations put on decks (Deck.lua, Accents.lua)"),
  Recipe("orbitals", [f"Orbitals/Orbital-{n}.aseprite" for n in REWORKED] + [d[0] + ".aseprite" for d in DECKED_LATER], orbitals,
         "conversion: the remaining orbitals reworked (Orbitals.lua, Deck.lua, Accents.lua)"),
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
