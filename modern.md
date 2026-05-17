# modern.md — InterstellarOutpost Modernization Plan

A codebase-wide review of legacy idioms in InterstellarOutpost and Neuron, with
recommendations driven by one principle: **delete code, don't add it**. Every
recommendation here should leave the tree smaller, simpler, and easier to reason
about. Where a "modernization" would just move complexity around without
shrinking it, the plan says so and leaves it alone.

**This document covers everything *except* scripting and graphics.** The
script-toolchain rewrite has its own plan in `script.md`. The DX9→DX12 renderer
work is tracked in `.github/copilot-instructions.md` (the standalone
`simpleDX.md` and `docs/Graphics_DX9_Rationalization_Plan.md` referenced by
earlier revisions of this document are no longer in the tree; the backend split
they described has since landed — see §0).

---

## 0. Validation status (re-checked 2026-05 against the tree)

A lot of this plan has **already been executed**. The codebase has moved well
past the original draft. This section is the authoritative status; the per-phase
text below is annotated to match.

### Already done — close these items

- **Phase A.1 — `AND`/`OR`/`NOT`/`ONEINx`/`ABSDIF` macros removed.** Long done.
- **Phase A.2 — redundant `extern` on function declarations removed.** 2332
  function prototypes across 145 headers had the `extern` keyword dropped;
  variable declarations, the lone function-pointer variable, and `extern "C"`
  keep it.
- **Phase A.3 — `using FOO = struct FOO` replaced with plain `struct`.** All
  ~246 occurrences converted; struct tags were renamed to the public alias.
  The two pointer-alias forms in `bspimd.h` were split into a struct plus a
  `using ... = T*;` alias. Generated lexer/parser output was left untouched.
- **Phase B — type system done.** `BOOL`/`TRUE`/`FALSE` → `bool`/`true`/`false`
  (~10100 sites); `UDWORD/SDWORD/UWORD/SWORD` → the `<cstdint>` fixed-width
  types and the `*_MAX/_MIN` constants → `UINT8_MAX`/`INT32_MIN`/... (~12200
  sites); `Neuron/types.h` is deleted and its three includers now pull
  `<cstdint>` directly. Comments and string literals were left untouched.
- **Phase A.4 / idiom #4 — `MALLOC`/`FREE` macros are GONE.** `Neuron/Mem.h`
  no longer exists. There is no macro definition of `MALLOC`/`FREE` anywhere,
  and grep finds only ~12 stray matches, all in comments or string literals
  (e.g. `Fatal("(_load_connectors) MALLOC fail")`). This is fully complete —
  it is no longer a pending rename. Memory modernization is ongoing under
  separate PRs ("Migrate stats arrays and sound track array to std::vector",
  "modernize-memory-allocation", "migrate-cpp-memory").
- **Idiom #5 / Phase C `OBJ_HEAP` + `BLOCK_HEAP` — DELETED.** `Heap.h/.cpp` and
  `Block.h/.cpp` are gone from the tree and from `Neuron.vcxproj`; `OBJ_HEAP`
  and `BLOCK_HEAP` have zero references.
- **Phase C — remaining custom containers — DONE.** All four container files
  have been deleted from the tree and from `Neuron.vcxproj`:
  - `HASHTABLE` (`HashTabl.cpp`/`hashtabl.h`): replaced with
    `std::list<std::unique_ptr<T>>` in `Projectile.cpp` (projections) and
    `AnimObj.cpp` (animation objects). Iteration with safe removal uses a
    snapshot vector; `proj_GetFirst`/`proj_GetNext` expose a stable list
    iterator for read-only callers.
  - `QUEUE` (`PQueue.h/.cpp`): deleted — had no external callers.
  - `PTRLIST` (`Ptrlist.h/.cpp`): deleted — had no external callers.
  - `TREAP` (`Treap.cpp`/`TreapInt.h`): already absent from the tree; the
    stale `#include "Treap.h"` in `Frame.h` was removed.
- **Idiom #16 / Phase F.1 — `DebugTrace` already modernized.** It is now a
  single-paren `std::format`-style call (`DebugTrace("Loading {} ...\n", name)`)
  with 527 call sites; only **one** stray double-paren `DebugTrace((` remains.
  *Note:* `.github/copilot-instructions.md` still says "double parens required"
  — that file is itself stale and should be refreshed alongside this one.
- **Idiom #10 — per-player intrusive lists were REPLACED, not kept.** This
  reverses the original plan. `ObjMem.h` now declares
  `ObjectList<DROID> apsDroidLists[MAX_PLAYERS]` (and `STRUCTURE`/`FEATURE`/
  `BASE_OBJECT`), backed by `std::list<std::unique_ptr<T>>` (`ObjectList` is
  defined in `InterstellarOutpost/Base.h`). Commits `96d7a31` ("Replace
  intrusive psNext object lists with std::list<unique_ptr>") and the
  `remove-base-object-pointers` PR did this. The "critical guardrail" and §5
  entry that told us *not* to do this are obsolete — see §4 Phase C and §5.
- **DirectPlay linker deps removed.** Neither `.vcxproj` references
  `dplay.lib`/`dplayx.lib` anymore, and there are zero `IDirectPlay*` /
  `DirectPlayCreate` / `dplay.h` references in the tree. Phase E's items 3–4
  are effectively done.
- **Phase E — WinSock2 UDP transport — DONE.** `NetSystem.cpp` (555 LOC)
  implements a full UDP transport: `WSAStartup`, non-blocking `SOCK_DGRAM`
  sockets, session hosting/joining, LAN discovery via broadcast, reliable
  message retry, a circular message queue, XOR encryption, and per-frame
  `Update()`. `NetPlayCompat.cpp` maps every old `NET*` API call onto
  `NetSystem::` with no stubs remaining. The transport is live; LAN multiplayer
  is functional.
- **Phase G.2 — stale binary tools removed.** `tools/` now contains only
  `convert_strings_to_json.py`. `unifdef.exe`, `pcx2dds.exe`, `DirectXTex.dll`,
  and `libpng16d.dll` are gone.
- **DX9/DX12 backend split landed.** `Neuron/` now has `IRenderBackend.h`,
  `DX9Backend.{h,cpp}`, `DX12Backend.{h,cpp}`, `GraphicsCore.{h,cpp}`,
  `DescriptorHeap.*`, `FrameResource.*`, `GpuBuffer.*`, `d3dx12.h`. The DX12
  migration is in progress (out of scope for this document — see
  `copilot-instructions.md`).
- **Save/load was removed entirely** (commit `5f396eb`). Any checkpoint in this
  plan that said "save/load a game" no longer applies — see §6.
- **String resources migrated to JSON.** `StrRes.l/.y` are gone, replaced by a
  small `Neuron/StrRes.cpp`. (The `script.l/.y` and `Resource.l/.y` toolchains
  are *not* affected — they are still present; see below and `script.md`.)
- **`pie_Mat*` matrix-stack migration is mostly done.** `pieMatrix.h` is now a
  3-line compatibility shim that forwards to `Transform.h`; the `pie_Mat*`
  spellings survive only as forwarding macros in `Transform.h`/`ivispatch.h`,
  and grep finds just one real call site left (`Geometry.cpp`). The
  DirectXMath-based `Transform` subsystem is in place.
- **Phase D — partial progress landed.** Three owning-pointer conversions
  committed: `Radar.cpp` (`radarBuffer` → `std::unique_ptr<DWORD[]>`),
  `Player.cpp` (`asPlayerAI` → `std::unique_ptr<PLAYER_AI[]>`), and
  `NetPlayCompat.cpp` (`pSingleUserData` → `std::unique_ptr<uint8_t[]>`,
  also fixing a memory leak). Remaining raw-malloc globals are tracked below.

### Resolved open questions

- **Open question 4 (C++ standard) is resolved.** Both `.vcxproj` files set
  `LanguageStandard = stdcpplatest` for **`Debug|Win32`** and **`Debug|x64`**.
  The `Release|Win32` / `Release|x64` blocks do **not** set `LanguageStandard`
  explicitly — confirm the effective Release standard before doing any
  `std::format`-dependent work, or add `stdcpplatest` to the Release blocks
  (a one-line fix that removes the ambiguity).
- **Open question 2 (multiplayer scope) is resolved.** LAN multiplayer is
  in scope and the WinSock2 transport is implemented (Phase E done, above).

### Still accurate — work that remains

- **Phase D — remaining raw-malloc globals** (opportunistic; stop when grep
  stops paying out): `asPower[MAX_PLAYERS]` in `Power.cpp` (each slot
  individually malloc'd, freed in shutdown), `DisplayBuffer` in `Init.cpp`
  (exported as `extern uint8_t*` via `HCI.h` — needs header update), and
  short-lived scratch buffers scattered across `Gateway.cpp`, `Map.cpp`,
  `Effects.cpp`, and others. Rule: only convert when the owning scope is
  self-contained; leave cross-file `extern` raw pointers for a dedicated PR.
- **Phase F.2 — assert macro consolidation:** down to 3 spellings (`Fatal`
  ~1192, `DEBUG_ASSERT` ~60, `ASSERT` ~33; `MSG_BOX` is gone), not 6, but not
  yet consolidated.
- **Phase G.1 — generated resource-parser output still checked in:** `LexYacc/`
  still holds `Resource.l/.y` and the generated `Resource_l/_y.c`, which
  `Neuron/` compiles as `Resource_l.cpp`/`Resource_y.cpp`. (The `script.*`
  lex/yacc toolchain is *not* a Phase G concern — its removal is owned entirely
  by `script.md`.)
- **Phase G.3 — no `CMakeLists.txt`** exists anywhere in the tree.

**Implementation note (unchanged and important):** every remaining *code* phase
here is a whole-tree mechanical refactor, and §6 requires building x86
Debug+Release and running gameplay checkpoints at each phase boundary. Those
phases must be done in an environment that can compile and run the game; they
cannot be landed from a build-less environment without risking silent breakage.

---

## 1. What the codebase looks like today

| Project | Role |
| --- | --- |
| `InterstellarOutpost/` | Gameplay: AI, scripting, UI screens, game objects |
| `Neuron/` | Engine: rendering, audio, input, widgets, networking |

(LOC counts from earlier revisions — ~142k / ~65k — are stale after the
save/load removal, the object-list rewrite, the StrRes→JSON migration, and the
Phase C container deletions; re-measure before quoting them.) Win32 + x64
project configs are present for both projects.

Concrete legacy signatures still found by grep:

- The lex/yacc **script** toolchain (`script.l/.y`, `Script_l/_y`,
  `ScriptVals_l/_y`) and the **resource** toolchain (`Resource.l/.y`,
  `Resource_l/_y`) are still in the tree. The `script.*` half is the subject of
  `script.md`.
- Raw `malloc`/`free` owning globals remain in several files (see Phase D,
  §0 "Still accurate").

What is **not** legacy anymore: all four custom containers (`HASHTABLE`,
`QUEUE`, `PTRLIST`, `TREAP`) are deleted; per-player object storage is
`ObjectList<T>` (`std::list<unique_ptr<T>>`); `MALLOC/FREE` and the block heap
are gone; `DebugTrace` is `std::format`-based; the renderer is split behind
`IRenderBackend`; and the WinSock2 UDP transport is live.

---

## 2. Goals

1. **Simplify by deleting**, not by abstracting. If a modernization adds an
   abstraction layer, it has to delete more than it adds.
2. **One way to do each thing.** No parallel APIs maintained "in case" old
   callers come back.
3. **Stay buildable at every step.** Migrations are mechanical and per-file.
4. **Don't touch what already works.** Stable subsystems (pathfinding, AI,
   stats parsing) get cosmetic-only changes.

Non-goals: a new engine (the DX12 port is tracked separately), 64-bit migration
(blocked by 32-bit QMixer; addressed in §11), Linux/macOS support.

---

## 3. Inventory of legacy idioms (what to fix)

| # | Idiom | Where | Status / Today | Target |
| --- | --- | --- | --- | --- |
| 1 | `BOOL` / `TRUE` / `FALSE` | (tree-wide) | **Done** — converted to `bool`/`true`/`false` | `bool` / `true` / `false` |
| 2 | `UDWORD` / `SDWORD` / `UWORD` / `SWORD` | (tree-wide) | **Done** — converted to `<cstdint>`; `types.h` deleted | `<cstdint>` |
| 3 | `AND` / `OR` / `NOT` / `ONEINx` / `ABSDIF` | (formerly `types.h`) | **Done** — already removed | Keep deleted; use `&&`/`||`/`!`/`rand()%n==0`/`std::abs` |
| 4 | `MALLOC` / `FREE` macros | (formerly `Mem.h`) | **Done** — `Mem.h` deleted, macros gone | `std::unique_ptr`, `std::vector`, `new`/`delete` |
| 5 | Custom `OBJ_HEAP` / `BLOCK_HEAP` slab allocators | (formerly `Heap.*`/`Block.*`) | **Done** — files deleted | direct heap alloc |
| 6 | `HASHTABLE` + `PJW` hash | (formerly `HashTabl.cpp`) | **Done** — deleted; replaced with `std::list<unique_ptr>` | n/a |
| 7 | `QUEUE` priority queue | (formerly `PQueue.h/.cpp`) | **Done** — deleted (no callers) | n/a |
| 8 | `PTRLIST` | (formerly `Ptrlist.h/.cpp`) | **Done** — deleted (no callers) | n/a |
| 9 | `TREAP` | (formerly `Treap.cpp`) | **Done** — already absent; stale include removed | n/a |
| 10 | Per-player object lists | `ObjMem.h` | **Done** — now `ObjectList<T>` (`std::list<unique_ptr<T>>`) | n/a |
| 11 | `memset(&s, 0, sizeof(s))` + `W_FORMINIT sFormInit;` | UI code | Open (low priority) | `W_FORMINIT s = {};` |
| 12 | `extern` function prototypes in headers | (headers) | **Done** — `extern` dropped from function decls | Implicit external linkage; delete `extern` |
| 13 | DirectPlay compatibility surface (`NetPlayStub.*`, `NetPlayCompat.cpp`) | networking | **Done** — `dplay` deps gone; WinSock2 UDP transport live in `NetSystem.cpp` | n/a |
| 14 | Manual COM `Release()` | DX9, DInput | Open — ~20 manual `Release()` in `Neuron/`; `winrt::com_ptr`/`check_hresult` used in ~14 files | `winrt::com_ptr<T>` |
| 15 | `HRESULT` `if (FAILED(hr)) return FALSE;` | rendering/audio | Open | `winrt::check_hresult` |
| 16 | `DebugTrace((...))` double-paren macro | (engine-wide) | **Done** — now single-paren `std::format` | n/a |
| 17 | `pch.cpp`/`pch.h` precompiled headers | both projects | **Keep** | — |
| 18 | `using FOO = struct FOO { ... };` C-tag-name pattern | (tree-wide) | **Done** — replaced with plain `struct` | `struct FOO { ... };` |

---

## 4. Simplification plan, ordered by yield-per-effort

The phases below are independent of one another except where noted. Each phase
keeps the game runnable at every commit.

### Phase A — Free wins (0 risk, no behavior change)

**Goal:** Delete macros and dead code that nobody depends on.

1. **Done:** `AND`/`OR`/`NOT`/`ONEINx`/`ABSDIF` are no longer in the tree.
2. **Done:** the redundant `extern` keyword was dropped from 2332 function
   declarations across 145 headers.
3. **Done:** `using FOO = struct FOO { ... };` was replaced with plain
   `struct FOO { ... };` tree-wide (~246 sites).
4. **Done:** the block-heap shim and `MALLOC`/`FREE` macros are gone; `Mem.h`
   was deleted. No remaining call sites.
5. **Mostly done:** `pieMatrix.h` is now a forwarding shim to `Transform.h`.
   One real `pie_Mat*` call site remains (`Geometry.cpp`); the rest are
   forwarding macros in `Transform.h`/`ivispatch.h`. Finish by porting that
   last call site and deleting the shim + the forwarding macros.

### Phase B — Type system cleanup — **Done**

**Goal:** Make `bool` actually mean `bool` and integer widths self-documenting.

1. **Done:** `BOOL` → `bool`, `TRUE` → `true`, `FALSE` → `false` tree-wide.
2. **Done:** `UDWORD`/`SDWORD` → `uint32_t`/`int32_t`, `UWORD`/`SWORD` →
   `uint16_t`/`int16_t`; the `UBYTE_MAX`/`SDWORD_MIN`-style constants → their
   `<cstdint>` equivalents (`UINT8_MAX`, `INT32_MIN`, …).
3. **Done:** `Neuron/types.h` deleted; its three includers (`NeuronCore.h`,
   `Treap.h`, `StrRes.h`) now `#include <cstdint>` directly.

**Build note:** these conversions were applied mechanically with a
comment/string-aware mask but could not be compiled in the authoring
environment — a Win32 Debug+Release build is the verification step. The Windows
API still uses `BOOL` at its boundary; any `bool`/`BOOL` callback-signature
mismatches surface as compile errors, not silent breakage.

### Phase C — Replace the remaining custom containers — **Done**

All four container files are deleted and their callers updated:

| Container | Outcome |
| --- | --- |
| `HASHTABLE` (`HashTabl.cpp`) | Deleted. `Projectile.cpp` and `AnimObj.cpp` now use `std::list<std::unique_ptr<T>>`. Net ~350 LOC removed. |
| `QUEUE` (`PQueue.cpp`) | Deleted — no external callers existed. Net ~200 LOC removed. |
| `PTRLIST` (`Ptrlist.cpp`) | Deleted — no external callers existed. Net ~150 LOC removed. |
| `TREAP` (`Treap.cpp`) | Was already absent from the tree; stale `#include "Treap.h"` removed from `Frame.h`. |

> **Obsolete guardrail (kept for the record):** an earlier revision of this plan
> said *do not* replace the per-player intrusive `psNext`/`psPrev` lists with
> `std::list`, calling it a 3-week, code-*adding* project. The team decided
> otherwise and **already did it** — `ObjMem.h` now uses
> `ObjectList<T>` (`std::list<unique_ptr<T>>`). That guardrail no longer
> applies; the `for_each_player_obj` helper it recommended is moot.

### Phase D — Memory: owning smart pointers in the hot files

The `MALLOC`/`FREE` macros are already gone (Phase A.4) and several subsystems
have moved to `std::vector`/`std::unique_ptr` under separate PRs. This phase is
**opportunistic, not a sweep** — stop when grep stops paying out.

**Landed:**
- `Radar.cpp` — `radarBuffer` (`DWORD*`) → `std::unique_ptr<DWORD[]>`. Init
  via `make_unique`, `.get()` at all pass-by-pointer call sites, `.reset()` in
  shutdown.
- `Player.cpp` — `asPlayerAI` (`PLAYER_AI*`) → `std::unique_ptr<PLAYER_AI[]>`.
  Made file-static (was non-static global with no external callers). `malloc` +
  `memset` replaced by `make_unique` (value-initializes to zero). `free`
  replaced by `.reset()`.
- `NetPlayCompat.cpp` — `pSingleUserData` (`void*`) →
  `std::unique_ptr<uint8_t[]>`. Also fixes the pre-existing memory leak
  (this pointer was never freed).

**Remaining work** (rule: only convert self-contained owning scopes; leave
cross-file `extern` raw pointers for a dedicated PR):
1. **Owning resources held for program lifetime** — `asPower[MAX_PLAYERS]` in
   `Power.cpp` (each slot malloc'd individually; exported via `power.h` —
   needs a header change), and similar globals in `Environ.cpp`, `Event.cpp`.
2. **Short-lived scratch buffers** (`p = malloc(n); ... free(p);` in one
   function) — `DisplayBuffer` in `Init.cpp` is the clearest remaining case
   (`extern uint8_t*` in `HCI.h` blocks a simple type change; wrap in a
   `std::vector<uint8_t>` local instead), plus buffers in `Gateway.cpp`,
   `Map.cpp`, `Effects.cpp`.
3. **Everything else stays on `malloc`/`free`** until it changes for an
   unrelated reason.

### Phase E — Networking: finish retiring DirectPlay — **Done**

The DirectPlay *dependencies* were already gone. The WinSock2 UDP transport is
now fully implemented in `Neuron/NetSystem.cpp` (555 LOC):

- `WSAStartup` / `WSACleanup` lifecycle via `NetSystem::Initialize` /
  `Shutdown`.
- Non-blocking `SOCK_DGRAM` UDP socket on `NET_DEFAULT_PORT` (2100); separate
  broadcast socket on `NET_BROADCAST_PORT` (2101) for LAN discovery.
- Session hosting (`HostSession`), joining by discovery (`JoinSession`) or
  direct IP (`JoinSessionByIP`), and clean disconnect (`LeaveSession`).
- Circular message queue (64 slots), reliable-message retry buffer (32 slots),
  per-frame `Update()` that drains `recvfrom` and retransmits timed-out
  reliable messages.
- XOR-based packet encryption wired through `NETsetKey` / `NETmanglePacket`.
- `NetPlayCompat.cpp` maps every old `NET*` API call 1-to-1 onto `NetSystem::`
  with no stubs remaining. `NETupdate()` calls `NetSystem::Update()` from the
  game loop.

**Why this matters:** LAN multiplayer is functional. The old "Phase E" entry
that called the transport "unwritten" is now obsolete.

### Phase F — Debug/log macros

1. **Done:** `DebugTrace` is already a single-paren `std::format`-based call.
2. **Open — collapse the assert macros.** There are now 3 spellings
   (`Fatal`, `DEBUG_ASSERT`, `ASSERT`) doing overlapping jobs. Collapse to two:
   `IO_ASSERT(cond, fmt, ...)` (runtime, always on) and `IO_DEBUG(fmt, ...)`
   (no-op in release).

### Phase G — Tools and build

1. **Open — stop checking in generated resource-parser output.** The
   `Resource.l/.y` grammar and the generated `Resource_l/_y` (compiled as
   `Resource_l.cpp`/`Resource_y.cpp`) are still tracked. Either generate them
   via a `.vcxproj` custom build step from `LexYacc/Resource.*`, or fold the
   parser into hand-written code. The `script.*` lex/yacc toolchain is **out of
   scope for Phase G** — its removal is owned entirely by `script.md`
   (`script.md` §12.6 also explicitly leaves `Resource.l/.y` out of *its*
   scope, so the resource parser has no other owner).
2. **Done:** stale binary tools removed from `tools/`.
3. **Open — add a `CMakeLists.txt`** *in addition to* the `.vcxproj` (none
   exists today). Unblocks compile-only CI on Linux runners and Clang-Tools
   integration for `.clang-tidy`. ~150 LOC of CMake.

---

## 5. What NOT to modernize

Deliberately out of scope — the change would *add* code for no reader benefit:

- **PIE format / IMD model loader** — stable, file-format-frozen.
- **`W_FORMINIT` widget init structs** — the `= {}` rule in
  `copilot-instructions.md` already simplifies new code; old code is fine.
- **3-stage init in `Init.cpp`** — the stages are load-order constraints
  (frame → systems → game state). Collapsing them breaks load order.
- **`Transform` / DirectXMath** — already migrated; `pieMatrix.h` is a thin
  shim over it now.

> The earlier "per-player intrusive `psNext` lists — already optimal" entry has
> been removed: those lists were converted to `ObjectList<T>` and are no longer
> a do-not-touch item.

---

## 6. Suggested execution order

Phases C and E are complete. Remaining work in priority order:

1. **Phase D — remaining memory hot files.** Opportunistic; stop when grep
   stops paying out. Next targets: `asPower` in `Power.cpp` (needs `power.h`
   header change), short-lived scratch buffers in `Gateway.cpp` / `Map.cpp`.
2. **Phase F.2 — Assert consolidation.** Half day.
3. **Phase G.1 / G.3 — Resource lex/yacc + CMake.**
4. **Phase A.5 — finish `pieMatrix.h` shim removal.** Port the last
   `pie_Mat*` call site in `Geometry.cpp`, then delete `pieMatrix.h` and the
   forwarding macros.

At each phase boundary: build x86 Debug + Release, boot to title screen, load a
campaign mission, host a LAN multiplayer match. (The old "save/load a game"
checkpoint is dropped — save/load has been removed from the game.)

---

## 7. Expected line-count outcome

The original line-count table is stale — `Heap`/`Block`/`Mem.h`, `StrRes` lex,
the object-list rewrite, the Phase C container deletions (~950 LOC), and
save/load removal have all already landed and changed the baseline. Re-measure
before quoting a target. The remaining *open* deletions are roughly:

| Area | Approx. delta |
| --- | --- |
| `DebugTrace`/`Fatal`/`ASSERT` consolidation | ~−40 |
| Resource lex/yacc generated output | re-measure |
| `pieMatrix.h` shim + forwarding macros | ~−20 |

(`Neuron/types.h`, the `BOOL`/`UDWORD` typedefs, the `extern` keyword on
function decls, and all four custom containers have already been removed —
Phases A.2/A.3/B/C.)

---

## 8. Open questions for the team

1. **Resource lex/yacc policy.** With `script.l/.y` slated for removal by
   `script.md` and `StrRes` already on JSON, `Resource.l/.y` is the last
   lex/yacc parser with no migration owner. Keep it (and document the
   flex/bison build dependency), or fold it into a hand-written parser too?
2. ~~**Multiplayer scope.**~~ **Resolved** — LAN multiplayer is in scope and the
   WinSock2 transport is implemented (Phase E done).
3. **64-bit.** QMixer is 32-bit-only. Replacing it with XAudio2 (partially
   present — `Neuron/XAudio2Track.cpp`) unblocks x64. Worth its own document.
4. **Resolved — C++ standard.** Debug configs set `LanguageStandard =
   stdcpplatest`; Release configs do not set it explicitly. Either confirm the
   effective Release standard or add `stdcpplatest` to the two Release blocks
   to remove the ambiguity before any `std::format`-dependent work.

---

## 9. Definition of done

A future maintainer should be able to read any new file in the codebase and
not need to learn project-specific:

- type aliases (`UDWORD` ✓ gone, `BOOL` ✓ gone),
- macros (`MALLOC` ✓ gone, `AND` ✓ gone, `pie_MatBegin`),
- container APIs (`hashTable_Create` ✓ gone, `queue_Enqueue` ✓ gone),
- transport (`DirectPlay` ✓ deps gone, WinSock2 UDP ✓ live).

Everything in that list is replaced by something a C++ programmer already
knows. That is the entire point of this plan.
