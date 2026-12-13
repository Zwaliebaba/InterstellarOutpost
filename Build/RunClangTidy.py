#!/usr/bin/env python3
"""Run clang-tidy over every translation unit in the solution, the way CI does (AGENTS.md §1, §6).

Usage:
  python Build/RunClangTidy.py                            every .cpp of every project
  python Build/RunClangTidy.py NeuronClient/Window.cpp    just these
  python Build/RunClangTidy.py --list                     print the commands and run nothing

Run it from a Developer PowerShell: clang finds the MSVC and Windows SDK headers through INCLUDE, and the unit-test
headers through VCINSTALLDIR. Install the pinned clang-tidy first:

  python -m pip install clang-tidy==22.1.8

Each .cpp is checked with its own project's Debug settings -- defines, include directories, language standard,
instruction set -- through clang's MSVC driver, so clang sees what cl.exe sees. Headers are checked through the
.cpp files that include them, filtered by .clang-tidy's HeaderFilterRegex. Precompiled headers are not used; pch.h
is an ordinary include here.

Exit 0 when clean, 1 on any finding or compile error, 2 when clang-tidy cannot run.
"""

from __future__ import annotations

import argparse
import os
import shutil
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor
from dataclasses import dataclass
from pathlib import Path, PureWindowsPath

from ProjectTree import ROOT, Project, expand, load_projects, relative, split_list, tag

CONFIGURATION = "Debug"

RUNTIME_LIBRARIES = {
  "MultiThreaded": "/MT",
  "MultiThreadedDebug": "/MTd",
  "MultiThreadedDLL": "/MD",
  "MultiThreadedDebugDLL": "/MDd",
}
INSTRUCTION_SETS = {
  "AdvancedVectorExtensions": "/arch:AVX",
  "AdvancedVectorExtensions2": "/arch:AVX2",
  "AdvancedVectorExtensions512": "/arch:AVX512",
}
LANGUAGE_STANDARDS = {
  "stdcpp20": "/std:c++20",
  "stdcpplatest": "/std:c++latest",
}


@dataclass
class Unit:
  source: Path
  arguments: list[str]


def compiler_arguments(project: Project) -> list[str]:
  """The cl.exe switches of the project's Debug configuration that change what clang parses. Warning levels are left
  out on purpose: cl.exe gates its own warnings, and clang's under /W4 are a different set that would arrive here as
  clang-diagnostic-* findings nobody asked for."""
  settings = project.settings(CONFIGURATION)

  def setting(name: str) -> str:
    return settings.get(("Tool", "ClCompile", name), "")

  arguments = ["--driver-mode=cl", "/EHsc", "/permissive-" if setting("ConformanceMode") == "true" else "/permissive"]
  standard = setting("LanguageStandard")
  arguments.append(LANGUAGE_STANDARDS.get(standard, "/std:c++latest"))
  if setting("EnableEnhancedInstructionSet") in INSTRUCTION_SETS:
    arguments.append(INSTRUCTION_SETS[setting("EnableEnhancedInstructionSet")])
  # The projects leave RuntimeLibrary to MSBuild, which derives it from UseDebugLibraries: the DLL CRT, debug or not.
  debug_crt = settings.get(("Property", "UseDebugLibraries")) == "true"
  arguments.append(RUNTIME_LIBRARIES.get(setting("RuntimeLibrary"), "/MDd" if debug_crt else "/MD"))
  if settings.get(("Property", "CharacterSet")) == "Unicode":
    # Not optional: without them IDC_ARROW is MAKEINTRESOURCEA, and every LoadCursorW call is a type error that
    # cl.exe never reports.
    arguments += ["/DUNICODE", "/D_UNICODE"]
  arguments += [f"/D{define}" for define in split_list(setting("PreprocessorDefinitions"))]

  for directory in split_list(setting("AdditionalIncludeDirectories")):
    resolved = expand(directory, project)
    if "$(" in resolved:
      raise ValueError(f"{relative(project.path)}: cannot resolve include directory {directory!r} (is VCINSTALLDIR "
                       "set? run from a Developer PowerShell)")
    path = Path(resolved)
    # A directory outside the repository is somebody else's headers -- the unit-test framework -- and is included as
    # a system directory, so clang-tidy reports nothing inside it.
    inside = path.resolve().is_relative_to(ROOT)
    arguments.append(("/I" if inside else "/imsvc") + str(path))
  arguments += [f"/imsvc{path}" for path in package_include_directories(project)]
  return arguments


def package_include_directories(project: Project) -> list[Path]:
  """The include folders the project's NuGet packages add in their .targets, which this script does not evaluate. MsQuic
  adds the include folder beside its .targets (ADR-019); a package with no such folder adds nothing here. Packages are
  somebody else's headers, so they are system directories, though restored inside the repository."""
  directories = []
  for element in project.root.iter(tag("Import")):
    targets = PureWindowsPath(element.get("Project", ""))
    if "packages" not in targets.parts or targets.suffix != ".targets":
      continue
    include = (project.folder / targets.parent.as_posix() / "include").resolve()
    if include.is_dir():
      directories.append(include)
  return directories


def collect_units(projects: list[Project], only: set[Path]) -> list[Unit]:
  units = []
  for project in projects:
    arguments = compiler_arguments(project)
    for item in project.items_of("ClCompile"):
      source = (project.folder / item.path.as_posix()).resolve()
      if only and source not in only:
        continue
      units.append(Unit(source, arguments))
  return units


def run(clang_tidy: str, unit: Unit) -> tuple[Unit, int, str]:
  command = [clang_tidy, "--quiet", str(unit.source), "--", *unit.arguments]
  result = subprocess.run(command, cwd=ROOT, capture_output=True, text=True, encoding="utf-8", errors="replace")
  # clang-tidy prints "N warnings generated." and suppression counts on stderr even under --quiet; keep only what a
  # reader needs.
  noise = ("warnings generated", "warning generated", "Suppressed ", "Use -header-filter", "Use -system-headers")
  stderr = "\n".join(line for line in result.stderr.splitlines() if not any(word in line for word in noise))
  return unit, result.returncode, (result.stdout + stderr).strip()


def main() -> int:
  parser = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
  parser.add_argument("files", nargs="*", help="translation units to check (default: all)")
  parser.add_argument("--clang-tidy", default="clang-tidy", help="the clang-tidy executable")
  parser.add_argument("--jobs", type=int, default=os.cpu_count() or 4, help="parallel runs")
  parser.add_argument("--list", action="store_true", help="print the commands and run nothing")
  args = parser.parse_args()

  solution, projects, problem = load_projects()
  if solution is None:
    print(f"error: {problem}", file=sys.stderr)
    return 2
  only = {Path(name).resolve() for name in args.files}
  try:
    units = collect_units(projects, only)
  except ValueError as error:
    print(f"error: {error}", file=sys.stderr)
    return 2
  missing = only - {unit.source for unit in units}
  for path in sorted(missing):
    print(f"error: {path} is not a ClCompile item of any project in the solution", file=sys.stderr)
  if missing:
    return 2

  if args.list:
    for unit in units:
      print(subprocess.list2cmdline([args.clang_tidy, "--quiet", relative(unit.source), "--", *unit.arguments]))
    return 0

  if shutil.which(args.clang_tidy) is None:
    print(f"error: {args.clang_tidy} not found; python -m pip install clang-tidy==22.1.8", file=sys.stderr)
    return 2
  version = subprocess.run([args.clang_tidy, "--version"], capture_output=True, text=True).stdout
  line = next((text.strip() for text in version.splitlines() if "version" in text), version.strip())
  print(line)
  pinned = os.environ.get("CLANG_TIDY_VERSION")
  if pinned and f"version {pinned}" not in version:
    print(f"error: this is not clang-tidy {pinned}, the version CI pins", file=sys.stderr)
    return 2
  if "INCLUDE" not in os.environ:
    print("error: INCLUDE is not set; run from a Developer PowerShell so clang can see the Windows SDK",
          file=sys.stderr)
    return 2

  failed = 0
  with ThreadPoolExecutor(max_workers=max(1, args.jobs)) as pool:
    for unit, code, output in pool.map(lambda unit: run(args.clang_tidy, unit), units):
      if code != 0 or output:
        print(f"\n== {relative(unit.source)} {'(failed)' if code != 0 else ''}")
        if output:
          print(output)
      if code != 0:
        failed += 1

  if failed:
    print(f"\n{failed} of {len(units)} translation units failed clang-tidy", file=sys.stderr)
    return 1
  print(f"{len(units)} translation units checked, clean")
  return 0


if __name__ == "__main__":
  sys.exit(main())
