# ADR-005 — Three NuGet packages

**Status:** accepted, 2026-12-12. An exception to AGENTS.md R14, which was rewritten to point here.

## Context

R14 allowed the Windows SDK and the MSVC standard library and nothing else, and forbade a package manager. The owner added three NuGet packages for the MMO to come, in commits `806aa52` and `e9f6710`, as `packages.config` references in every project. Nothing calls them yet.

The owner settled that the server runs on **Windows only** (`Design/Design.md`). That settles the main cost of two of the packages: the Schannel build of MsQuic and C++/WinRT both tie whatever uses them to Windows.

## Decision

| Package | Version | Used for | Referenced by |
|---|---|---|---|
| `Microsoft.Native.Quic.MsQuic.Schannel` | 2.6.5 | The network transport, a second `Transport` beside the loopback (ADR-006) | `NeuronClient`, `NeuronServer` |
| `Microsoft.Windows.CppWinRT` | 3.1.261203.4 | Windows Runtime APIs from C++ | `NeuronClient` |
| `WinPixEventRuntime` | 1.0.240308001 | PIX markers for GPU and CPU captures | `NeuronClient` |

- **Only where used.** A package is referenced by the library that will call it, and the owner chose that over all projects. The shared libraries (`NeuronCore`, `GameCommon`) reference none, so the transport interface they define stays free of MsQuic.
- **`packages.config`, restored into `packages/`** beside the solution, ignored by git. The projects import each package's `.props` and `.targets` by relative path, as Visual Studio writes them, and fail with NuGet's own message if a package is missing.
- **CI restores before it builds:** `msbuild <slnx> /t:Restore /p:RestorePackagesConfig=true`. Visual Studio restores by itself.
- **Packages are excluded from every checker**, the same way generated code is: `packages/` and C++/WinRT's `Generated Files/` are in `Build/ProjectTree.py`'s list of generated directories.

## What this forecloses

- **A cross-platform server built from these libraries.** MsQuic's Schannel build and C++/WinRT are Windows-only. A Linux server would need the OpenSSL build of MsQuic and no C++/WinRT on the server side; that would be a new decision.
- **A fourth package by habit.** R14's list is still closed.

## Left open

- **Linking.** A static library passes on neither the import library nor the DLL a package's `.targets` would copy. The first code that calls MsQuic or PIX adds that package to every project that links it, the executable and the test DLL, so that `msquic.dll` or `WinPixEventRuntime.dll` lands beside them.
  *2026-12-13: settled for MsQuic by [ADR-019](ADR-019-quic-on-localhost.md). The executable imports it; no test DLL calls it.*
- **What C++/WinRT is for.** No API was named when it was added. Its targets generate projection headers on every build of `NeuronClient`, which is a build-time cost paid before anything uses them.
- **clang-tidy and package headers.** `Build/RunClangTidy.py` passes the include directories the project files list. A package adds its own through its `.props`, so the first file that includes a package header needs the runner to learn that directory.
  *2026-12-13: settled by [ADR-019](ADR-019-quic-on-localhost.md). MsQuic adds its directory in its `.targets`, and the runner now reads it from there.*
- **Licences.** The packages arrive through NuGet with their licence terms; whether any of them must ship a notice with the game is the owner's to settle before a release.
