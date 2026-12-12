#!/usr/bin/env python3
"""Check that every hand-written C++ file is formatted as /.clang-format says (AGENTS.md §4).

Usage:
  python Build/CheckFormat.py                          # check the whole tree; exit 1 if a file is not formatted
  python Build/CheckFormat.py --fix                    # rewrite the offenders in place
  python Build/CheckFormat.py --clang-format clang-format-18 NeuronClient/Window.cpp

The files are every .h and .cpp git tracks or would track, so build output (CompiledShader/, x64/) is never
checked. The answer that counts is CI's, on clang-format 18.1.3: other releases break long argument lists in other
places. A different version still runs, and the report says so.
"""

from __future__ import annotations

import argparse
import re
import subprocess
import sys
from pathlib import Path

from ProjectTree import ROOT, relative, repository_files

PINNED_VERSION = "18.1.3"
CPP_SUFFIXES = {".h", ".cpp"}

# Files per clang-format call: well inside the Windows command-line limit.
BATCH_FILES = 40


def clang_format_version(executable: str) -> str | None:
  try:
    output = subprocess.run([executable, "--version"], capture_output=True, text=True, check=True).stdout
  except (OSError, subprocess.CalledProcessError):
    return None
  match = re.search(r"version (\d+\.\d+\.\d+)", output)
  return match.group(1) if match else output.strip()


def main(argv: list[str] | None = None) -> int:
  parser = argparse.ArgumentParser(description="Check the C++ formatting against /.clang-format.")
  parser.add_argument("files", nargs="*", type=Path, help="files to check (default: the whole tree)")
  parser.add_argument("--clang-format", default="clang-format", help="the clang-format to run (default: clang-format)")
  parser.add_argument("--fix", action="store_true", help="rewrite unformatted files in place")
  args = parser.parse_args(argv)

  version = clang_format_version(args.clang_format)
  if version is None:
    print(f"error: cannot run {args.clang_format}; install clang-format {PINNED_VERSION} or name one with "
          "--clang-format", file=sys.stderr)
    return 2
  print(f"clang-format {version}")
  if version != PINNED_VERSION:
    print(f"note: CI pins clang-format {PINNED_VERSION}; another version can disagree about where a line breaks")

  if args.files:
    files = [path.resolve() for path in args.files]
  else:
    files = [path for path in repository_files() if path.suffix in CPP_SUFFIXES]
  if not files:
    print("no C++ files to check")
    return 0

  failed = False
  for start in range(0, len(files), BATCH_FILES):
    batch = [str(path) for path in files[start:start + BATCH_FILES]]
    mode = ["-i"] if args.fix else ["--dry-run", "--Werror"]
    result = subprocess.run([args.clang_format, "--style=file", *mode, *batch], cwd=ROOT, capture_output=True,
                            text=True)
    sys.stdout.write(result.stdout)
    sys.stderr.write(result.stderr)
    failed = failed or result.returncode != 0

  if failed and not args.fix:
    print("\nNot formatted (see above). Run: python Build/CheckFormat.py --fix", file=sys.stderr)
    return 1
  if failed:
    return 1
  verb = "formatted" if args.fix else "checked, all formatted"
  print(f"{len(files)} files {verb}")
  return 0


if __name__ == "__main__":
  sys.exit(main())
