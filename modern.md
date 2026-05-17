# modern.md — InterstellarOutpost Modernization Plan

A codebase-wide review of legacy idioms in InterstellarOutpost and Neuron, with
recommendations driven by one principle: **delete code, don't add it**. Every
recommendation here should leave the tree smaller, simpler, and easier to reason
about. Where a "modernization" would just move complexity around without
shrinking it, the plan says so and leaves it alone.

This document complements two existing plans:

- `simpleDX.md` — collapses the DX9 renderer's four-layer state cascade.
- `docs/Graphics_DX9_Rationalization_Plan.md` — backend split + matrix-macro
  removal.

Both are graphics-specific. This document is everything else.

---

## 0. Validation status (checked against the tree)

The plan below was re-checked against the current codebase. Most of it still
holds, but a few claims are stale:

- **Phase A.1 is already done.** `Neuron/types.h` is currently 31 lines and defines
  only `UWORD/SWORD/UDWORD/SDWORD` plus the `*_MAX/_MIN` constants. The
  `AND`/`OR`/`NOT`/`ONEINTWO`/`ONEINTHREE`/`ABSDIF` macros are not present in
  `Neuron/types.h`.
- **The block-heap shim is already collapsed.** `Mem.h` defines
  `MALLOC(size)` as `malloc(size)` and `FREE(ptr)` as `free(ptr)` — there is no
  custom block heap behind them anymore. Phase A.4 / idiom #4 is therefore a
  cosmetic `MALLOC`→`malloc` rename, not a semantic migration.
- **Count values in this document are stale.** Exact `BOOL` header counts and
  `MALLOC`/`FREE` call-site counts should be refreshed before execution.
- **Open question 4 is partially resolved:** both `.vcxproj` files explicitly set
  `LanguageStandard = stdcpplatest` for Debug (`Win32`/`x64`). Release blocks do
  not currently set `LanguageStandard` explicitly in-project, so standard choice
  there should be confirmed from effective build settings.
- **DirectPlay file surface changed:** `Mpdpxtra.cpp`/`mpdpxtra.h` were not found
  in the current tree; networking compatibility appears centered around
  `NetPlayStub.*` + `NetPlayCompat.cpp` plus frontend call sites.

Still accurate: the custom containers (`HashTabl`, `PQueue`, `Ptrlist`,
`Treap`, `Heap`, `Block`), the DirectPlay surface, the tracked lex/yacc
output, `pieMatrix.h` + `pie_Mat*`, and the ~129 `using FOO = struct FOO`
declarations are all still present as described.

**Implementation note:** every code phase here is a whole-tree mechanical
refactor, and §6 of this plan requires building x86 Debug+Release and running
four gameplay checkpoints at each phase boundary. Those phases must be done in
an environment that can compile and run the game; they cannot be landed from a
build-less environment without risking silent breakage.

---

## 1. What the codebase looks like today

| Project | LOC (cpp+h) | Role |
| --- | --- | --- |
| `InterstellarOutpost/` | ~142k | Gameplay: AI, scripting, UI screens, game objects |
| `Neuron/` | ~65k | Engine: rendering, audio, input, widgets, networking |
| **Total** | **~207k** | Win32 + x64 project configs present (QMixer/runtime constraints still apply) |

Concrete legacy signatures found by grep:

- The exact count of headers referencing the `BOOL`/`UDWORD`/`SWORD` typedef
  family has drifted; refresh via grep before executing this plan.
- `MALLOC`/`FREE` call-site totals have drifted, and these macros now directly
  map to `malloc`/`free` in `Neuron/Mem.h` (`#define MALLOC(size) malloc(size)`,
  `#define FREE(ptr) free(ptr)`).
- DirectPlay-era compatibility still appears in current networking/frontend
  paths (`NetPlayStub.*`, `NetPlayCompat.cpp`, and frontend users such as
  `MultiInt.cpp` / `Wrappers.cpp`).
- Two engines for "list of objects": per-player linked lists with hand-rolled
  `psNext` (`InterstellarOutpost/ObjMem.h:16-19`) *and* a 100% custom container
  set (`PQueue`, `Ptrlist`, `HashTabl`, `Heap`, `Treap`).
- `Neuron/types.h` no longer defines `AND`, `OR`, `NOT`, `ONEINTWO`,
  `ONEINTHREE`, `ABSDIF`, etc. (that work item is already complete).

The `copilot-instructions.md` already states the migration direction
("LEGACY block heap → modern C++", "DirectPlay → WinSock2", "lex/yacc scripting
will be replaced"). What is missing is a concrete delete-list and an ordering.

---

## 2. Goals

1. **Simplify by deleting**, not by abstracting. If a modernization adds an
   abstraction layer, it has to delete more than it adds.
2. **One way to do each thing.** No parallel APIs maintained "in case" old
   callers come back.
3. **Stay buildable at every step.** Migrations are mechanical and per-file.
4. **Don't touch what already works.** Stable subsystems (pathfinding, AI,
   stats parsing) get cosmetic-only changes.

Non-goals: a new engine, a DX12 port (covered separately), 64-bit migration
(blocked by 32-bit QMixer; addressed in §11), Linux/macOS support.

---

## 3. Inventory of legacy idioms (what to fix)

| # | Idiom | Where | Today | Target |
| --- | --- | --- | --- | --- |
| 1 | `BOOL` / `TRUE` / `FALSE` | count drifted (refresh before phase) | Windows.h typedef leak | `bool` / `true` / `false` |
| 2 | `UDWORD` / `SDWORD` / `UWORD` / `SWORD` | everywhere | `Neuron/types.h:15-18` | `<cstdint>` |
| 3 | `AND` / `OR` / `NOT` / `ONEINx` / `ABSDIF` | (previously `types.h`) | **Already removed** | Keep deleted; use `&&`/`||`/`!`/`rand()%n==0`/`std::abs` |
| 4 | `MALLOC` / `FREE` macros | count drifted (refresh before phase) | `Mem.h:39-40` now maps directly to `malloc/free` | `std::unique_ptr`, `std::vector`, `new`/`delete` |
| 5 | Custom `OBJ_HEAP` slab allocator | `Heap.h/cpp` | 250 LOC | Direct heap alloc + `std::pmr::unsynchronized_pool_resource` *only* for the few hot paths that need it |
| 6 | `HASHTABLE` + `PJW` hash | `HashTabl.cpp` | Custom, untyped | `std::unordered_map` |
| 7 | `QUEUE` priority queue | `PQueue.h` | Hand-rolled doubly-linked | `std::priority_queue` |
| 8 | `PTRLIST` | `Ptrlist.h/cpp` | Linked list of `void*` | `std::vector<T*>` |
| 9 | `TREAP` | `Treap.cpp`, `TreapInt.h` | Random BST | `std::map` (or delete if cold) |
| 10 | Hand-rolled intrusive `psNext`/`psPrev` object lists | `ObjMem.h:16-19`, `Droid.h`, `Structure.h` | Per-player linked lists | **Keep** — intrusive lists are correct here, just type-safe their iteration with a `for_each_player_obj` helper |
| 11 | `memset(&s, 0, sizeof(s))` + `W_FORMINIT sFormInit;` | UI code | Zeroing C-style | `W_FORMINIT s = {};` (codebase rule already says this) |
| 12 | `extern` function prototypes in headers | every header | C style | Implicit external linkage; just delete `extern` on functions |
| 13 | DirectPlay compatibility surface (`NetPlayStub.*`, `NetPlayCompat.cpp`, frontend call sites) | networking | Deprecated since XP | WinSock2 UDP transport behind the existing compatibility API |
| 14 | Manual COM `Release()` | DX9, DInput | Hand-balanced | `winrt::com_ptr<T>` (rule already in `copilot-instructions.md`) |
| 15 | `HRESULT` `if (FAILED(hr)) return FALSE;` | rendering/audio | Verbose | `winrt::check_hresult` |
| 16 | `DebugTrace((...))` double-paren macro | engine-wide | Variadic-macro hack | `std::format`-based single-paren `DebugTrace(...)` |
| 17 | `pch.cpp`/`pch.h` precompiled headers | both projects | Fine | **Keep** |
| 18 | `using FOO = struct FOO { ... };` C-tag-name pattern | `PQueue.h:5-24`, `Heap.h:10-52` | Half-modernized C struct | `struct FOO { ... };` |

---

## 4. Simplification plan, ordered by yield-per-effort

The phases below are independent of one another except where noted. Each phase
keeps the game runnable at every commit.

### Phase A — Free wins (0 risk, no behavior change)

**Goal:** Delete macros and dead code that nobody depends on. This unblocks
everything else.

1. **Already done:** `AND`/`OR`/`NOT`/`ONEINTWO`/.../`ABSDIF` are no longer in
   `Neuron/types.h`. Keep this item closed unless regressions reintroduce them.
2. **Drop the `extern` keyword on function declarations.** It's the default for
   functions. Mechanical sed across `*.h`. ~165 headers, ~2000 `extern`
   prototypes; net delete is ~14 KB of source.
3. **Replace `using FOO = struct FOO { ... };` with plain `struct FOO { ... };`**
   in every header. The `using` form was needed in C89, never in C++.
4. **Remove the `// LEGACY` block-heap shim macros** in `Mem.h:39-40` —
   `MALLOC(s)` is already just `malloc(s)`. Replace remaining call sites with
   `malloc` / `free` in this phase (no semantic change yet; modernization to
   `unique_ptr` comes in Phase D).
5. **Delete `pieMatrix.h` and the `pie_Mat*` macros** — already specified by
   `docs/Graphics_DX9_Rationalization_Plan.md` Phase 3. Pulled forward to
   Phase A here because it is purely mechanical search-and-replace.

**Expected delta:** ~5k–8k LOC removed, zero runtime change.

### Phase B — Type system cleanup

**Goal:** Make `bool` actually mean `bool` and integer widths self-documenting.

1. **`BOOL` → `bool` / `TRUE` → `true` / `FALSE` → `false`.** This is the most
   pervasive change but also the safest: `BOOL` is `int` in `windows.h`, so the
   only places this matters are bitfields (the codebase has zero `BOOL :1`
   bitfields per grep) and `printf("%d", b)` formatting (cosmetic).
2. **`UDWORD`/`SDWORD` → `uint32_t`/`int32_t`, `UWORD`/`SWORD` → `uint16_t`/`int16_t`.**
   Once typedefs in `types.h` are removed, includes of `<cstdint>` need to be
   added; do this at the same commit per file.
3. **Delete `Neuron/types.h` entirely** once items 1–2 are done. The `UBYTE_MAX`
   et al. constants are all in `<cstdint>` as `UINT8_MAX`. The `ONEINx` macros
   are gone in Phase A.

**Why this is worth it:** `BOOL` is the second-most-common token in every
header. Removing it makes new code legible without first learning the
project's typedefs. Code-search and IDE refactors get more accurate.

**Risk:** Low. The change is mechanical; `clang-tidy` already enforces some of
this (`.clang-tidy` is present). The Windows API still uses `BOOL` at its
boundary; that's fine — only one cast at the call site.

### Phase C — Replace custom containers (only where it shrinks code)

Audit grep-counts of each custom container before deciding:

| Container | Files using it | Recommendation |
| --- | --- | --- |
| `HASHTABLE` (`HashTabl.cpp`) | 12 sites | Replace with `std::unordered_map`. Net delete ~350 LOC. |
| `QUEUE` (`PQueue.cpp`) | ~6 sites (pathfinding, AI) | Replace with `std::priority_queue<T, std::vector<T>, Cmp>`. Net delete ~200 LOC. |
| `PTRLIST` (`Ptrlist.cpp`) | ~30 sites | Replace with `std::vector<T*>`. Net delete ~150 LOC. |
| `TREAP` (`Treap.cpp`) | ~3 sites | Replace with `std::map` or delete if unused. Net delete ~250 LOC. |
| `OBJ_HEAP` (`Heap.cpp`) | object pools | **Keep, but trim.** Used for `DROID`/`STRUCTURE`/`FEATURE` allocation, where slab allocation is genuinely faster than per-object `new`. Remove `DEBUG_HEAP` instrumentation (250 LOC of usage tracking that no one reads) and slim it to ~80 LOC. |
| `BLOCK_HEAP` (`Block.cpp`) | gameplay reset path | **Delete.** It exists to free everything at once on level unload. `std::pmr::monotonic_buffer_resource` does the same thing in 0 LOC of project code. Migrate the few level-load owners. |

**Critical guardrail:** Don't replace `psNext`/`psPrev` intrusive lists on
`DROID`/`STRUCTURE`/`FEATURE` with `std::list`. The intrusive form is
zero-overhead and is used in 200+ places; replacing it is a 3-week project
that *adds* code. Just write one helper:

```cpp
template<class T, class F>
void for_each_player_obj(T* (&heads)[MAX_PLAYERS], F&& fn) {
    for (uint32_t p = 0; p < MAX_PLAYERS; ++p)
        for (T* it = heads[p]; it; it = it->psNext) fn(p, it);
}
```

and use it. The eight lines above replace ~150 hand-rolled double-`for` loops.

**Expected delta:** ~1k LOC removed, no behavior change.

### Phase D — Memory: `MALLOC`/`FREE` → owning smart pointers, in the hot files only

Don't try to convert every remaining site in one pass. Prioritize:

1. **Owning resources held for the program lifetime** (sound buffers, IMD
   models, textures): convert to `std::unique_ptr<T, Deleter>` where
   `Deleter` calls the existing free function. One commit per owning subsystem.
2. **Short-lived scratch buffers** (`pBuf = MALLOC(n); ... FREE(pBuf);`):
   replace with `std::vector<uint8_t>(n)`. Look for `MALLOC` + `FREE` in the
   same function; many of these are trivial mechanical replacements.
3. **Everything else stays on `malloc`/`free`** until it changes for an
   unrelated reason. The block-heap macros are gone (Phase A) but the call
   shape is identical, so this is *not* a blocker for shipping.

**Why not "convert everything"?** Many remaining sites are inside allocators
(`HASHTABLE`, `QUEUE`, etc.) that Phase C deletes wholesale. Doing Phase C
first reduces Phase D's surface area substantially.

### Phase E — Networking: retire DirectPlay

DirectPlay has been deprecated since Windows XP, missing on modern installs,
and `NetPlayStub.*` already exists as the stub interface. The path forward:

1. Audit DirectPlay compatibility call sites in the current tree:
   `NetPlayStub.*`, `NetPlayCompat.cpp`, `MultiInt.cpp`, `Wrappers.cpp`.
2. Make `NetPlayStub` a real WinSock2 UDP transport behind the same C API.
   The protocol on the wire is already framed in `NetSystem.cpp`/`NetSupp.cpp`;
   the goal is just to swap the transport.
3. Delete residual `IDirectPlay*` compatibility symbols and dead transport
   shims once WinSock2 UDP is fully wired behind the compatibility API.
4. Drop the `dplay.lib`/`dplayx.lib` linker references in
   `Neuron.vcxproj` / `InterstellarOutpost.vcxproj`.

**Why this matters even if multiplayer is rarely used:** DirectPlay pulls in
two DLLs that may not exist on the user's machine, which currently makes the
game *fail to load on clean Win10/11 installs* unless those redists are
installed. Removing the dep also removes a class of "won't start" bugs.

**Expected delta:** −1.5k LOC, +0.8k LOC (WinSock2 transport), net **−700**
plus one fewer runtime dependency.

### Phase F — Debug/log macros

1. **Replace `DebugTrace((...))` (double-paren) with a single-paren
   `DebugTrace(fmt, ...)` using `std::format`.** The double-paren is a hack
   to support a variadic `printf` wrapper from before `__VA_ARGS__`. C++20
   has both `__VA_ARGS__` and `std::format`; the wrapper can be one
   function template, not a macro.
2. **Collapse `Fatal`/`DEBUG_ASSERT`/`ASSERT`/`MSG_BOX`** to two macros:
   `IO_ASSERT(cond, fmt, ...)` (runtime, always on) and `IO_DEBUG(fmt, ...)`
   (no-op in release). Today there are 6 spellings, all doing the same
   thing.

### Phase G — Tools and build

1. **Stop checking in generated lex/yacc output** and generate parser/lexer
   outputs via `.vcxproj` custom build features from `LexYacc/*.l`/`*.y`.
2. **Delete `Tools/unifdef.exe`, `pcx2dds.exe`, `DirectXTex.dll` and
   `libpng16d.dll`** if no build step references them. Grep
   `*.vcxproj`/`compile.cmd` first.
3. **Add a CMakeLists.txt** *in addition to* the `.vcxproj`. Don't replace;
   add. This unblocks CI on Linux runners (compile-only) and Clang Tools
   integration for `.clang-tidy`. ~150 LOC of CMake.

---

## 5. What NOT to modernize

These are deliberately out of scope because the change would *add* code and
complexity for no real reader benefit:

- **Per-player intrusive `psNext` lists** on game objects — already optimal.
- **PIE format / IMD model loader** — stable, file-format-frozen, no reason
  to touch.
- **`W_FORMINIT` widget init structs** — the `= {}` rule in
  `copilot-instructions.md` already simplifies new code; old code is fine.
- **Fixed-function DX9** — `simpleDX.md` handles renderer simplification;
  a shader port is a real DX12 port, not a modernization.
- **3-stage init in `Init.cpp`** — the stages are load-order constraints
  (frame → systems → game state). Collapsing them breaks load order.
- **DirectXMath migration in Transform** — already done per
  `docs/Graphics_DX9_Rationalization_Plan.md`.

---

## 6. Suggested execution order

Phases are independent except as noted. Recommended order maximizes "delete
first, simplify second":

1. **Phase A — Free wins.** One day. Unblocks readability for everything else.
2. **Phase G.1/G.2 — Drop generated and unused tooling.** One day. Cleans
   `git status` of stale artifacts.
3. **Phase B — Type system.** Two days. Mechanical; touches every file but
   no semantic change.
4. **Phase C — Containers.** One week. Per-container commits. Each one
   either deletes a custom file or keeps it; either way the call sites get
   shorter.
5. **Phase D — Memory hot files.** One week. Owning resources first, then
   scratch buffers. Stops when grep stops paying out.
6. **Phase G — Debug macros.** Half day. Touches every translation unit.
7. **Phase E — DirectPlay retirement.** Two weeks. Largest behavior risk;
   wants its own QA cycle.

At each phase boundary: build x86 Debug + Release, boot to title screen,
load a campaign mission, save/load a game, host a LAN multiplayer match.
Those four checkpoints catch ≥90% of regressions in this codebase.

---

## 7. Expected line-count outcome

Rough estimates after the full plan lands (legacy graphics work covered by
the sibling plans, included for total context):

| Area | Before | After | Delta |
| --- | --- | --- | --- |
| `Neuron/types.h` + macros | 47 | 0 | −47 |
| `BOOL`/`UDWORD` typedef declarations | scattered | 0 | ~−1.5k |
| `extern` keyword on function decls | scattered | 0 | ~−14k chars |
| `Heap.cpp` / `Block.cpp` | ~600 | ~80 | −520 |
| `HashTabl.cpp` / `Ptrlist.cpp` / `Treap.cpp` / `PQueue.cpp` | ~1.4k | 0 | −1400 |
| `Mem.h` block-heap shim | 42 | 0 | −42 |
| DirectPlay compatibility surface (`NetPlayStub.h`, `NetPlayCompat.cpp`, frontend glue) | ~1.5k | ~0.8k | −700 (re-estimate after transport cutover) |
| `LexYacc/` + generated parser/lexer artifacts | ~6k tracked | 0 tracked | −~6k tracked |
| `DebugTrace`/`Fatal`/`ASSERT` variants | ~120 | ~40 | −80 |
| **Project subtotal** |  |  | **~−10k LOC tracked legacy/support code** |
| Graphics plans (`simpleDX.md`, DX9 rationalization) |  |  | −1k–2k (per those plans) |

---

## 8. Open questions for the team

1. **Lex/Yacc toolchain policy.** Do we standardize on specific flex/bison
   binaries (versions + path) in build docs/CI so custom build output is
   deterministic across machines?
2. **Multiplayer scope.** Is LAN multiplayer in-scope for shipping? If not,
   Phase E shrinks to "remove legacy compatibility entry points" and the
   WinSock2 work disappears.
3. **64-bit.** QMixer is 32-bit-only. If multiplayer matters, replacing
   QMixer with XAudio2 (already partially present — see `Neuron/XAudio2Track.cpp`)
   unblocks x64 and removes one runtime dependency. Worth its own document;
   not in this plan because the audio code is its own world.
4. **C++ standard.** Debug configs explicitly set `LanguageStandard = stdcpplatest`
   in both `.vcxproj` files; confirm effective Release standard before doing
   debug-macro consolidation. If Release is pinned to C++17, use `fmt::format`
   fallback there.

---

## 9. Definition of done

A future maintainer should be able to read any new file in the codebase and
not need to learn project-specific:

- type aliases (`UDWORD`, `BOOL`),
- macros (`MALLOC`, `AND`, `ONEINTEN`, `pie_MatBegin`),
- container APIs (`hashTable_Create`, `queue_Enqueue`),
- transport (`DirectPlay`),

Everything in that list is replaced by something a C++ programmer already
knows. That is the entire point of this plan.
