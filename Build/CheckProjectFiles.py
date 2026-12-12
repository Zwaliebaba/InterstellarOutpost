#!/usr/bin/env python3
"""Check the build shape and the rules clang-tidy cannot see (AGENTS.md §1-§4).

Usage:
  python Build/CheckProjectFiles.py

Exit 0 when clean, 1 with one line per finding, 2 when there is nothing to check. What it checks:

- The solution: exactly one .slnx at the root, Debug and Release on x64 and nothing else, and every .vcxproj in
  the tree is in it, at <Name>/<Name>.vcxproj.
- Registration (R7, §2): every .h, .cpp and .hlsl in a project folder is in its .vcxproj and its .filters, and
  everything they list exists. No C++ source sits outside a project.
- Flat directories (§2): sources directly in the project folder; only Shader/ below it, holding <Name>VS.hlsl and
  <Name>PS.hlsl. No src/ or include/.
- File names (R7): PascalCase .h and .cpp, or one of the names the Visual Studio wizards use. No .hpp, .cc, .inl.
- Filters (§2): no Source Files / Header Files / Resource Files, and a .h in the same filter as its .cpp.
- Settings (§3, R16): v145, stdcpplatest, /permissive-, /W4 /WX, /fp:precise, /arch:AVX2 and Unicode in every
  configuration of every project, and Debug and Release identical except for the settings §3 lists.
- Include paths and references (§2, §3, R9): a project names other projects only as $(SolutionDir)<Project>, only
  projects it references, never itself; the references form no cycle, and nothing references a test project.
- Layers (§2, R9): Neuron* never references Game*, *Core and *Common reference no side, and the client's libraries
  (*Client, *App) and the server's (*Server, *Logic) never reference each other.
- Shaders (§2): stage matching the file name, headers to $(ProjectDir)CompiledShader\\%(Filename).h as
  g_%(Filename), no .cso, and the generated headers included by one .cpp only.
- The Windows macro family (§4): defined in exactly one header, set in no project, and <windows.h> included only by
  that header.
- Type names (R2): no I/C/S/E prefix, no Base/Abstract prefix, no Base/Abstract/Impl/_t suffix.
- Spellings (R11): identifiers and file names use the SDK's spelling: color, initialize, center, gray...
- .clang-tidy's header registry: its HeaderFilterRegex covers every project and names no project that is gone.
"""

from __future__ import annotations

import re
import sys
from dataclasses import dataclass
from pathlib import Path, PureWindowsPath

from ProjectTree import (CONFIGURATIONS, GENERATED_DIRECTORIES, PLATFORM, ROOT, Project, find_solution, relative, repository_files,
                         solution_configurations, solution_projects, split_list)

TESTS_FOLDER = "Tests" # every test project, and nothing else, lives in Tests/<Name>/ (AGENTS.md §2)
SOURCE_SUFFIXES = {".h", ".cpp"}
FORBIDDEN_SUFFIXES = {".hpp", ".hh", ".hxx", ".cc", ".cxx", ".c", ".inl", ".ipp"}
WIZARD_NAMES = {"pch.h", "pch.cpp", "framework.h", "targetver.h", "Resource.h"}
PASCAL_CASE = re.compile(r"^[A-Z][A-Za-z0-9]*$")
SHADER_NAME = re.compile(r"^[A-Z][A-Za-z0-9]*(VS|PS)\.hlsl$")
SHADER_STAGES = {"VS": "Vertex", "PS": "Pixel"}
DEFAULT_FILTERS = {"Source Files", "Header Files", "Resource Files"}

# §3: what every configuration of every project states.
REQUIRED_SETTINGS = {
  ("Property", "PlatformToolset"): "v145",
  ("Property", "CharacterSet"): "Unicode",
  ("Tool", "ClCompile", "LanguageStandard"): "stdcpplatest",
  ("Tool", "ClCompile", "ConformanceMode"): "true",
  ("Tool", "ClCompile", "WarningLevel"): "Level4",
  ("Tool", "ClCompile", "TreatWarningAsError"): "true",
  ("Tool", "ClCompile", "FloatingPointModel"): "Precise",
  ("Tool", "ClCompile", "EnableEnhancedInstructionSet"): "AdvancedVectorExtensions2",
}

# §3: the whole list of what may differ between Debug and Release, as MSBuild spells it. _DEBUG and NDEBUG are
# handled apart, inside PreprocessorDefinitions.
OPTIMIZATION_SETTINGS = {"UseDebugLibraries", "RuntimeLibrary", "LinkIncremental", "WholeProgramOptimization",
                         "EnableCOMDATFolding", "OptimizeReferences", "Optimization", "FunctionLevelLinking",
                         "IntrinsicFunctions", "LinkTimeCodeGeneration"}
DEBUG_DEFINES = {"Debug": "_DEBUG", "Release": "NDEBUG"}

WINDOWS_MACROS = ("NOMINMAX", "WIN32_LEAN_AND_MEAN", "NOMCX", "NOSERVICE", "NOHELP")

# R11: the other spelling of each family, as it appears inside an identifier, and the SDK's.
BRITISH_SPELLINGS = {
  "colour": "color", "initialis": "initializ", "serialis": "serializ", "normalis": "normaliz",
  "quantis": "quantiz", "synchronis": "synchroniz", "behaviour": "behavior", "neighbour": "neighbor",
  "centre": "center", "grey": "gray", "cancelled": "canceled", "cancelling": "canceling",
}

TYPE_DECLARATION = re.compile(
  r"\b(?:class|struct|union|enum(?:\s+(?:class|struct))?)\s+(?:alignas\s*\([^)]*\)\s*)?(?:\[\[[^\]]*\]\]\s*)?"
  r"([A-Za-z_]\w*)\s*(?:final\s*)?(?::[^;{}()]*)?\{")
ALIAS_DECLARATION = re.compile(r"\b(?:using|concept)\s+([A-Za-z_]\w*)\s*=")
IDENTIFIER = re.compile(r"[A-Za-z_]\w*")
MACRO_DEFINITION = re.compile(r"^[ \t]*#[ \t]*define[ \t]+(\w+)", re.MULTILINE)
WINDOWS_INCLUDE = re.compile(r"^[ \t]*#[ \t]*include[ \t]*[<\"]windows\.h[>\"]", re.MULTILINE | re.IGNORECASE)
GENERATED_INCLUDE = re.compile(r"^[ \t]*#[ \t]*include[ \t]*\"CompiledShader[/\\](\w+)\.h\"", re.MULTILINE)


@dataclass
class Finding:
  where: str
  message: str
  line: int = 0

  def __str__(self) -> str:
    location = f"{self.where}({self.line})" if self.line else self.where
    return f"{location}: error: {self.message}"


class Report:
  def __init__(self) -> None:
    self.findings: list[Finding] = []

  def add(self, where: Path | str, message: str, line: int = 0) -> None:
    self.findings.append(Finding(relative(where) if isinstance(where, Path) else where, message, line))


def strip_code(text: str, keep_strings: bool = False) -> str:
  """C++ (or HLSL) with every comment, and unless keep_strings every string and character literal, blanked to spaces,
  keeping line breaks so line numbers still match. Handles raw strings and digit separators. The preprocessor checks
  keep strings, because an #include names its file in one."""
  out = list(text)
  i, length = 0, len(text)

  def blank(start: int, end: int) -> None:
    for k in range(start, min(end, length)):
      if out[k] != "\n":
        out[k] = " "

  while i < length:
    c = text[i]
    if text.startswith("//", i):
      end = text.find("\n", i)
      end = length if end < 0 else end
      blank(i, end)
      i = end
    elif text.startswith("/*", i):
      end = text.find("*/", i + 2)
      end = length if end < 0 else end + 2
      blank(i, end)
      i = end
    elif c in "\"'":
      # The identifier or number run just before the quote: an encoding prefix, a raw-string R, or a number with
      # digit separators.
      start = i
      while start > 0 and (text[start - 1].isalnum() or text[start - 1] == "_"):
        start -= 1
      run = text[start:i]
      if c == "'" and run and run[0].isdigit():
        i += 1  # a digit separator, as in 1'000
        continue
      if c == '"' and run in ("R", "u8R", "uR", "UR", "LR"):
        open_paren = text.find("(", i)
        delimiter = text[i + 1:open_paren]
        closing = text.find(")" + delimiter + '"', open_paren)
        end = length if closing < 0 else closing + len(delimiter) + 2
        if not keep_strings:
          blank(i + 1, end - 1)
        i = end
        continue
      j = i + 1
      while j < length and text[j] != c and text[j] != "\n":
        j += 2 if text[j] == "\\" else 1
      if not keep_strings:
        blank(i + 1, j)
      i = j + 1
    else:
      i += 1
  return "".join(out)


def line_of(text: str, offset: int) -> int:
  return text.count("\n", 0, offset) + 1


def check_solution(report: Report, solution: Path, projects: list[Project], project_paths: list[Path]) -> None:
  build_types, platforms = solution_configurations(solution)
  if sorted(build_types) != sorted(CONFIGURATIONS):
    report.add(solution, f"the solution's build types are {build_types}; they must be exactly Debug and Release")
  if platforms != [PLATFORM]:
    report.add(solution, f"the solution's platforms are {platforms}; x64 is the only platform (AGENTS.md §3)")
  for path in project_paths:
    if not path.is_file():
      report.add(solution, f"lists {relative(path)}, which does not exist")
  listed = {path for path in project_paths}
  for path in sorted(ROOT.glob("**/*.vcxproj")):
    if not any(part in GENERATED_DIRECTORIES for part in path.relative_to(ROOT).parts) and path.resolve() not in listed:
      report.add(path, "is not in the solution")
  for project in projects:
    home = ROOT / TESTS_FOLDER if project.is_test else ROOT
    if project.folder.parent != home or project.folder.name != project.name:
      where = f"{TESTS_FOLDER}/<Name>/<Name>.vcxproj" if project.is_test else "<Name>/<Name>.vcxproj"
      report.add(project.path, f"this project lives at {where} (AGENTS.md §2)")
    if not project.filters_path.is_file():
      report.add(project.path, "has no .filters file beside it")


def check_files(report: Report, projects: list[Project], files: list[Path]) -> dict[Project, list[Path]]:
  """Names, placement and suffixes of every file; returns each project's sources."""
  sources: dict[Project, list[Path]] = {project: [] for project in projects}
  for path in files:
    suffix = path.suffix.lower()
    if suffix in FORBIDDEN_SUFFIXES:
      report.add(path, f"{suffix} is not used here; C++ is .h and .cpp only (R7)")
      continue
    if suffix not in SOURCE_SUFFIXES and suffix != ".hlsl":
      continue
    project = next((candidate for candidate in projects if path.is_relative_to(candidate.folder)), None)
    if project is None:
      report.add(path, "is C++ or HLSL source outside every project (AGENTS.md §2)")
      continue
    inner = path.relative_to(project.folder).parts
    if suffix == ".hlsl":
      if len(inner) != 2 or inner[0] != "Shader":
        report.add(path, "a shader lives in <Project>/Shader/ (AGENTS.md §2)")
      elif not SHADER_NAME.match(inner[1]):
        report.add(path, "a shader is named <Shader>VS.hlsl or <Shader>PS.hlsl, in PascalCase (AGENTS.md §2)")
    else:
      if len(inner) != 1:
        report.add(path, "sources sit directly in the project folder; a header in a subdirectory is never linted "
                         "(AGENTS.md §2)")
      if path.name not in WIZARD_NAMES and not PASCAL_CASE.match(path.stem):
        report.add(path, "file names are PascalCase (R7)")
    for part in inner[:-1]:
      if part.lower() in ("src", "include", "source", "inc"):
        report.add(path, f"there is no {part}/ in a project (AGENTS.md §2)")
    sources[project].append(path)
  return sources


def check_registration(report: Report, project: Project, sources: list[Path]) -> None:
  expected_kind = {".h": "ClInclude", ".cpp": "ClCompile", ".hlsl": "FxCompile"}
  listed: dict[Path, str] = {}
  for item in project.items:
    if item.kind in ("ClInclude", "ClCompile", "FxCompile", "None", "Text"):
      path = (project.folder / item.path.as_posix()).resolve()
      listed[path] = item.kind
      if not path.is_file():
        report.add(project.path, f"lists {item.include}, which does not exist")
      elif item.kind in expected_kind.values() and expected_kind.get(path.suffix.lower()) != item.kind:
        report.add(project.path, f"lists {item.include} as {item.kind}")
  for path in sources:
    if path.resolve() not in listed:
      report.add(path, f"is not in {project.path.name}; add it to the project and its filters (AGENTS.md §2)")

  if not project.filters_path.is_file():
    return
  filters = Project(project.filters_path)
  declared = {item.include for item in filters.items_of("Filter")}
  for name in declared:
    if name in DEFAULT_FILTERS:
      report.add(project.filters_path, f"the default filter '{name}' groups by file kind; filters are functional "
                                       "(AGENTS.md §2)")
  placed: dict[str, str] = {}
  for item in filters.items:
    if item.kind == "Filter":
      continue
    filter_name = item.metadata.get("Filter", "")
    placed[item.include.lower()] = filter_name
    if not filter_name:
      report.add(project.filters_path, f"{item.include} is in no filter")
    elif filter_name not in declared:
      report.add(project.filters_path, f"{item.include} is in '{filter_name}', which is not declared")
  for item in project.items:
    if item.kind in expected_kind.values() and item.include.lower() not in placed:
      report.add(project.filters_path, f"{item.include} is in the project but not in its filters")
  for include in placed:
    if not any(item.include.lower() == include for item in project.items):
      report.add(project.filters_path, f"{include} is in the filters but not in the project")
  for include, filter_name in placed.items():
    if include.endswith(".h"):
      partner = include[:-2] + ".cpp"
      if partner in placed and placed[partner] != filter_name:
        report.add(project.filters_path, f"{include} is in '{filter_name}' but its .cpp is in '{placed[partner]}'; "
                                         "a header sits with its source (AGENTS.md §2)")


def check_settings(report: Report, project: Project) -> None:
  configurations = sorted(project.project_configurations())
  wanted = sorted(f"{configuration}|{PLATFORM}" for configuration in CONFIGURATIONS)
  if configurations != wanted:
    report.add(project.path, f"configurations are {configurations}; they must be exactly {wanted}")
  for condition in project.conditions():
    if re.search(r"\|(Win32|x86|ARM64|ARM)'", condition):
      report.add(project.path, f"has a condition on another platform: {condition} (AGENTS.md §3)")

  for configuration in CONFIGURATIONS:
    settings = project.settings(configuration)
    for key, value in REQUIRED_SETTINGS.items():
      if settings.get(key) != value:
        report.add(project.path, f"{configuration}: {key[-1]} is {settings.get(key)!r}; it must be {value!r} "
                                 "(AGENTS.md §3)")
    for key, value in settings.items():
      if key[-1] == "PreprocessorDefinitions":
        for macro in WINDOWS_MACROS:
          if macro in split_list(value):
            report.add(project.path, f"{configuration}: defines {macro}, which WindowsHeaders.h owns (AGENTS.md §4)")

  debug = project.settings("Debug", conditioned_only=True)
  release = project.settings("Release", conditioned_only=True)
  for key in sorted(set(debug) | set(release)):
    name = key[-1]
    if name in OPTIMIZATION_SETTINGS:
      continue
    debug_value, release_value = debug.get(key), release.get(key)
    if name == "PreprocessorDefinitions" and debug_value is not None and release_value is not None:
      debug_defines, release_defines = split_list(debug_value), split_list(release_value)
      if DEBUG_DEFINES["Debug"] not in debug_defines or DEBUG_DEFINES["Release"] not in release_defines:
        report.add(project.path, f"{key[1]}: Debug defines _DEBUG and Release defines NDEBUG")
      debug_value = ";".join(sorted(set(debug_defines) - set(DEBUG_DEFINES.values())))
      release_value = ";".join(sorted(set(release_defines) - set(DEBUG_DEFINES.values())))
    if debug_value != release_value:
      report.add(project.path, f"Debug and Release disagree on {'/'.join(key[1:])}: {debug_value!r} against "
                               f"{release_value!r}; only optimisation settings may differ (AGENTS.md §3)")
  for item in project.items:
    for name in set(item.conditioned.get("Debug", {})) | set(item.conditioned.get("Release", {})):
      if name in OPTIMIZATION_SETTINGS:
        continue
      if item.conditioned.get("Debug", {}).get(name) != item.conditioned.get("Release", {}).get(name):
        report.add(project.path, f"{item.include}: Debug and Release disagree on {name} (AGENTS.md §3)")


def check_edges(report: Report, project: Project, by_folder: dict[Path, Project]) -> None:
  referenced: set[str] = set()
  for path in project.references():
    target = by_folder.get(path.parent)
    if target is None or target.path.resolve() != path:
      report.add(project.path, f"references {relative(path)}, which is not a project in the solution")
      continue
    if target.is_test:
      report.add(project.path, f"references the test project {target.name}")
    referenced.add(target.name)

  for configuration in CONFIGURATIONS:
    directories = project.settings(configuration).get(("Tool", "ClCompile", "AdditionalIncludeDirectories"), "")
    for directory in split_list(directories):
      trimmed = directory.rstrip("\\/")
      if trimmed.startswith("$(VCInstallDir)"):
        continue
      if trimmed in ("$(ProjectDir)", ".", f"$(SolutionDir){project.name}"):
        report.add(project.path, f"{configuration}: puts its own folder on the include path (AGENTS.md §3)")
        continue
      match = re.fullmatch(r"\$\(SolutionDir\)([A-Za-z0-9]+)", trimmed)
      if match is None:
        report.add(project.path, f"{configuration}: include directory {directory!r}; another project is named as "
                                 "$(SolutionDir)<Project> (AGENTS.md §3)")
        continue
      if match.group(1) not in referenced and match.group(1) not in transitive(project, by_folder):
        report.add(project.path, f"{configuration}: includes from {match.group(1)}, which it does not reference; an "
                                 "edge is a ProjectReference (AGENTS.md §2)")


def transitive(project: Project, by_folder: dict[Path, Project]) -> set[str]:
  seen: set[str] = set()
  stack = [project]
  while stack:
    for path in stack.pop().references():
      target = by_folder.get(path.parent)
      if target is not None and target.name not in seen:
        seen.add(target.name)
        stack.append(target)
  return seen


def layer_of(name: str) -> tuple[str, str] | None:
  """A library's layer and side, read from its name (AGENTS.md §2): Neuron* is engine and Game* is game; *Core and
  *Common are shared, *Client and *App are the client's, *Server and *Logic are the server's. None for anything else."""
  match = re.fullmatch(r"(Neuron|Game)(Core|Common|Client|App|Server|Logic)", name)
  if match is None:
    return None
  layer = "engine" if match.group(1) == "Neuron" else "game"
  side = {"Core": "shared", "Common": "shared", "Client": "client", "App": "client", "Server": "server", "Logic": "server"}
  return layer, side[match.group(2)]


def check_layers(report: Report, projects: list[Project], by_folder: dict[Path, Project]) -> None:
  """The edges run one way: the engine never knows the game (R9), shared code knows neither side, and the client and
  the server never reach into each other, so the server can leave the process without taking client code along."""
  for project in projects:
    own = layer_of(project.name)
    if own is None:
      continue
    for path in project.references():
      target = by_folder.get(path.parent)
      theirs = layer_of(target.name) if target is not None else None
      if theirs is None:
        continue
      if own[0] == "engine" and theirs[0] == "game":
        report.add(project.path, f"references {target.name}: the engine never knows the game (R9)")
      if theirs[1] != "shared" and theirs[1] != own[1]:
        report.add(project.path, f"references {target.name}: {own[1]} code reaches into {theirs[1]} code; only the "
                                 "executable and the tests bring the two together (AGENTS.md §2)")


def check_cycles(report: Report, projects: list[Project], by_folder: dict[Path, Project]) -> None:
  for project in projects:
    if project.name in transitive(project, by_folder):
      report.add(project.path, "is part of a reference cycle; the edges run one way (AGENTS.md §2)")


def check_shaders(report: Report, project: Project, texts: dict[Path, str]) -> None:
  shaders = project.items_of("FxCompile")
  for item in shaders:
    match = SHADER_NAME.match(item.path.name)
    stage = item.metadata.get("ShaderType")
    if match and stage != SHADER_STAGES[match.group(1)]:
      report.add(project.path, f"{item.include}: ShaderType is {stage!r}; a {match.group(1)} shader is "
                               f"{SHADER_STAGES[match.group(1)]!r}")
  if shaders:
    for configuration in CONFIGURATIONS:
      settings = project.settings(configuration)
      expected = {
        "HeaderFileOutput": r"$(ProjectDir)CompiledShader\%(Filename).h",
        "VariableName": "g_%(Filename)",
        "ObjectFileOutput": "",
      }
      for name, value in expected.items():
        actual = settings.get(("Tool", "FxCompile", name))
        if actual != value:
          shown = "empty, so no .cso is written" if name == "ObjectFileOutput" else repr(value)
          report.add(project.path, f"{configuration}: FxCompile {name} is {actual!r}; it must be {shown} "
                                   "(AGENTS.md §2)")
  names = {PureWindowsPath(item.include).stem for item in shaders}
  includers = []
  for path, text in texts.items():
    if path.parent != project.folder:
      continue
    for match in GENERATED_INCLUDE.finditer(text):
      if path.suffix != ".cpp":
        report.add(path, "only a .cpp includes a CompiledShader header (AGENTS.md §2)", line_of(text, match.start()))
      if match.group(1) not in names:
        report.add(path, f"includes CompiledShader/{match.group(1)}.h, but {project.name} compiles no such shader",
                   line_of(text, match.start()))
      if path not in includers:
        includers.append(path)
  if len(includers) > 1:
    report.add(project.path, "CompiledShader headers are included by " + ", ".join(relative(p) for p in includers) +
               "; the one .cpp that binds the pipeline includes them (AGENTS.md §2)")


def check_windows_macros(report: Report, texts: dict[Path, str]) -> None:
  owners: dict[str, list[Path]] = {macro: [] for macro in WINDOWS_MACROS}
  for path, text in texts.items():
    for match in MACRO_DEFINITION.finditer(text):
      if match.group(1) in owners:
        owners[match.group(1)].append(path)
  owner_files = {path for paths in owners.values() for path in paths}
  if len(owner_files) > 1:
    for path in sorted(owner_files):
      report.add(path, "defines part of the Windows macro family, which has one owner (AGENTS.md §4)")
  for macro, paths in owners.items():
    if not paths and owner_files:
      report.add(sorted(owner_files)[0], f"does not define {macro}; the owner sets the whole family")
  for path, text in texts.items():
    if path in owner_files or path.suffix == ".hlsl":
      continue
    for match in WINDOWS_INCLUDE.finditer(text):
      report.add(path, "includes <windows.h>; include the header that owns the Windows macros instead (AGENTS.md "
                       "§4)", line_of(text, match.start()))


def check_names(report: Report, texts: dict[Path, str]) -> None:
  for path, text in texts.items():
    for pattern in (TYPE_DECLARATION, ALIAS_DECLARATION):
      for match in pattern.finditer(text):
        problem = affix_problem(match.group(1))
        if problem:
          report.add(path, f"type {match.group(1)}: {problem} (R2)", line_of(text, match.start(1)))
    reported: set[str] = set()
    for match in IDENTIFIER.finditer(text):
      word = match.group(0)
      lowered = word.lower()
      for british, sdk in BRITISH_SPELLINGS.items():
        if british in lowered and word not in reported:
          reported.add(word)
          report.add(path, f"identifier {word} spells '{british}'; the SDK's spelling is '{sdk}' (R11)",
                     line_of(text, match.start()))
  for path in texts:
    lowered = path.stem.lower()
    for british, sdk in BRITISH_SPELLINGS.items():
      if british in lowered:
        report.add(path, f"file name spells '{british}'; the SDK's spelling is '{sdk}' (R11)")


def affix_problem(name: str) -> str | None:
  if re.match(r"^[ICSE][A-Z][a-z]", name):
    return f"the '{name[0]}' prefix"
  if re.match(r"^(Base|Abstract)[A-Z]", name):
    return "a Base/Abstract prefix"
  if re.search(r"[a-z0-9](Base|Abstract|Impl)$", name):
    return "a Base/Abstract/Impl suffix"
  if name.endswith("_t"):
    return "a _t suffix"
  return None


def check_tidy_registry(report: Report, projects: list[Project]) -> None:
  config = ROOT / ".clang-tidy"
  if not config.is_file():
    report.add(".clang-tidy", "is missing")
    return
  match = re.search(r"^HeaderFilterRegex:\s*'(.*)'\s*$", config.read_text(encoding="utf-8"), re.MULTILINE)
  if match is None:
    report.add(config, "has no HeaderFilterRegex")
    return
  pattern = re.compile(match.group(1))
  for project in projects:
    folder = project.folder.relative_to(ROOT).parts
    for separator in ("/", "\\"):
      if not pattern.search(separator.join((*folder, "Probe.h"))):
        report.add(config, f"HeaderFilterRegex does not cover {project.name}; its headers would be linted by nothing")
        break
  names = {project.name for project in projects}
  group = re.match(r"\(([^)]*)\)", match.group(1))
  for alternative in (group.group(1).split("|") if group else []):
    if re.fullmatch(r"[A-Za-z0-9]+", alternative) and alternative not in names:
      report.add(config, f"HeaderFilterRegex names {alternative}, which is not a project in the solution")


def main() -> int:
  solution, problem = find_solution()
  if solution is None:
    print(f"error: {problem}", file=sys.stderr)
    return 2
  project_paths = solution_projects(solution)
  projects = [Project(path) for path in project_paths if path.is_file()]
  by_folder = {project.folder: project for project in projects}
  report = Report()

  files = repository_files()
  check_solution(report, solution, projects, project_paths)
  sources = check_files(report, projects, files)
  raw = {path: path.read_text(encoding="utf-8-sig") for paths in sources.values() for path in paths}
  texts = {path: strip_code(text) for path, text in raw.items()}
  directives = {path: strip_code(text, keep_strings=True) for path, text in raw.items()}
  for project in projects:
    check_registration(report, project, sources[project])
    check_settings(report, project)
    check_edges(report, project, by_folder)
    check_shaders(report, project, directives)
  check_cycles(report, projects, by_folder)
  check_layers(report, projects, by_folder)
  check_windows_macros(report, directives)
  check_names(report, texts)
  check_tidy_registry(report, projects)

  for finding in report.findings:
    print(finding)
  checked = f"{len(projects)} projects, {len(texts)} source files"
  if report.findings:
    print(f"\n{len(report.findings)} findings in {checked}", file=sys.stderr)
    return 1
  print(f"{checked} checked, clean")
  return 0


if __name__ == "__main__":
  sys.exit(main())
