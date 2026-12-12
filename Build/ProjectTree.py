"""What the Build/ checkers share: the repository, its solution, the projects in it and their settings.

Not a script. CheckFormat.py, CheckProjectFiles.py and RunClangTidy.py import it, so that the three agree on what
the tree is: which files are hand-written, which project owns them, and what the compiler is told about them.
Standard library only (AGENTS.md R14 binds the executable, not the tools, but nothing here needs more).
"""

from __future__ import annotations

import os
import re
import subprocess
import xml.etree.ElementTree as ET
from dataclasses import dataclass
from pathlib import Path, PureWindowsPath

ROOT = Path(__file__).resolve().parent.parent

MSBUILD_NS = "http://schemas.microsoft.com/developer/msbuild/2003"
CONFIGURATIONS = ("Debug", "Release")
PLATFORM = "x64"

# Build output, restored NuGet packages and generated code such as CppWinRT's projection headers (AGENTS.md §2). Ignored
# by git, and skipped here as well so that a checker run straight after a build still sees only hand-written files.
GENERATED_DIRECTORIES = {"CompiledShader", "Generated Files", "packages", "x64", ".vs", "TestResults"}

CONDITION = re.compile(r"'\$\(Configuration\)\|\$\(Platform\)'\s*==\s*'([^|']+)\|([^']+)'")


def tag(name: str) -> str:
  return f"{{{MSBUILD_NS}}}{name}"


def local_name(element: ET.Element) -> str:
  return element.tag.split("}", 1)[-1]


def relative(path: Path) -> str:
  """A path as the reports print it: relative to the repository, with forward slashes."""
  try:
    return path.resolve().relative_to(ROOT).as_posix()
  except ValueError:
    return str(path)


def repository_files() -> list[Path]:
  """Every file git tracks or would track, so build output and anything .gitignore'd are left out."""
  try:
    result = subprocess.run(["git", "ls-files", "--cached", "--others", "--exclude-standard", "-z"], cwd=ROOT,
                            capture_output=True, check=True)
    names = [name for name in result.stdout.decode("utf-8").split("\0") if name]
    files = [ROOT / name for name in names]
  except (OSError, subprocess.CalledProcessError):
    files = [Path(folder) / name for folder, folders, names in os.walk(ROOT) for name in names]
    files = [path for path in files if ".git" not in path.relative_to(ROOT).parts]
  return sorted(path for path in files if path.is_file() and not GENERATED_DIRECTORIES.intersection(
    path.relative_to(ROOT).parts))


@dataclass
class Item:
  """One item of a project: a ClCompile, ClInclude, FxCompile or ProjectReference, with its metadata."""
  kind: str
  include: str            # as written in the project, with backslashes
  metadata: dict[str, str]  # unconditioned metadata
  conditioned: dict[str, dict[str, str]]  # configuration -> metadata set only for it

  @property
  def path(self) -> PureWindowsPath:
    return PureWindowsPath(self.include)


class Project:
  """A .vcxproj and its .filters, read once."""

  def __init__(self, path: Path):
    self.path = path
    self.name = path.stem
    self.folder = path.parent
    self.filters_path = path.with_name(path.name + ".filters")
    self.root = ET.parse(path).getroot()
    self.items = self._read_items(self.root)

  @property
  def is_test(self) -> bool:
    return self.name.endswith("Tests")

  @staticmethod
  def _configuration_of(element: ET.Element) -> str | None:
    """The configuration a Condition selects, or None for an unconditioned element. Platforms are not filtered
    here: CheckProjectFiles reports any that is not x64."""
    condition = element.get("Condition")
    if condition is None:
      return None
    match = CONDITION.search(condition)
    return match.group(1) if match else condition

  def _read_items(self, root: ET.Element) -> list[Item]:
    items = []
    for group in root.iter(tag("ItemGroup")):
      if group.get("Label") == "ProjectConfigurations":
        continue
      for element in group:
        metadata: dict[str, str] = {}
        conditioned: dict[str, dict[str, str]] = {}
        for child in element:
          configuration = self._configuration_of(child)
          target = metadata if configuration is None else conditioned.setdefault(configuration, {})
          target[local_name(child)] = (child.text or "").strip()
        items.append(Item(local_name(element), element.get("Include", ""), metadata, conditioned))
    return items

  def items_of(self, kind: str) -> list[Item]:
    return [item for item in self.items if item.kind == kind]

  def project_configurations(self) -> list[str]:
    return [element.get("Include", "") for group in self.root.iter(tag("ItemGroup"))
            if group.get("Label") == "ProjectConfigurations" for element in group]

  def conditions(self) -> list[str]:
    """Every Condition attribute in the project, for the platform check."""
    return [element.get("Condition", "") for element in self.root.iter() if element.get("Condition") is not None]

  def settings(self, configuration: str, *, conditioned_only: bool = False) -> dict[tuple[str, ...], str]:
    """The project-wide settings of one configuration, keyed ("Property", name) or ("Tool", tool, name).

    Unconditioned PropertyGroups and ItemDefinitionGroups apply to every configuration and are included unless
    conditioned_only is set, which is what the Debug/Release comparison wants: settings written once for both
    cannot disagree.
    """
    found: dict[tuple[str, ...], str] = {}
    for element in self.root:
      kind = local_name(element)
      if kind not in ("PropertyGroup", "ItemDefinitionGroup"):
        continue
      selected = self._configuration_of(element)
      if selected is None and conditioned_only:
        continue
      if selected is not None and selected != configuration:
        continue
      if kind == "PropertyGroup":
        for child in element:
          found[("Property", local_name(child))] = (child.text or "").strip()
      else:
        for tool in element:
          for child in tool:
            found[("Tool", local_name(tool), local_name(child))] = (child.text or "").strip()
    return found

  def references(self) -> list[Path]:
    return [(self.folder / item.path.as_posix()).resolve() for item in self.items_of("ProjectReference")]


def split_list(value: str) -> list[str]:
  """An MSBuild list, without the inherited %(...) entry and empty entries."""
  return [entry.strip() for entry in value.split(";") if entry.strip() and not entry.strip().startswith("%(")]


def find_solution() -> tuple[Path | None, str | None]:
  """The single solution at the root, or an explanation of why there is not one."""
  found = sorted(path for path in ROOT.iterdir() if path.is_file() and path.suffix in (".slnx", ".sln"))
  if not found:
    return None, "no solution at the repository root"
  if len(found) > 1:
    return None, "more than one solution at the repository root: " + ", ".join(path.name for path in found)
  if found[0].suffix != ".slnx":
    return None, f"{found[0].name} is not a .slnx; the checkers read the Visual Studio 2026 XML solution"
  return found[0], None


def solution_projects(solution: Path) -> list[Path]:
  root = ET.parse(solution).getroot()
  return [(ROOT / PureWindowsPath(element.get("Path", "")).as_posix()).resolve() for element in root.iter("Project")]


def solution_configurations(solution: Path) -> tuple[list[str], list[str]]:
  """The solution's build types and platforms, with the .slnx format's defaults for a dimension that lists none:
  Debug and Release, and Any CPU. Visual Studio drops the default build types when it saves, so none means both."""
  root = ET.parse(solution).getroot()
  build_types = [element.get("Name", "") for element in root.iter("BuildType")]
  platforms = [element.get("Name", "") for element in root.iter("Platform")]
  return (build_types or ["Debug", "Release"], platforms or ["Any CPU"])


def expand(value: str, project: Project) -> str:
  """Resolves the MSBuild macros the project files use. An unknown macro is left in place for the caller to see."""
  replacements = {
    "$(SolutionDir)": str(ROOT) + os.sep,
    "$(ProjectDir)": str(project.folder) + os.sep,
    "$(ProjectName)": project.name,
  }
  vc_install = os.environ.get("VCINSTALLDIR")
  if vc_install:
    replacements["$(VCInstallDir)"] = vc_install.rstrip("\\/") + os.sep
  for macro, text in replacements.items():
    value = value.replace(macro, text)
  return value


def load_projects() -> tuple[Path | None, list[Project], str | None]:
  solution, problem = find_solution()
  if solution is None:
    return None, [], problem
  return solution, [Project(path) for path in solution_projects(solution) if path.is_file()], None
