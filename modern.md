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

- **Phase A.1 — `AND`/`OR`/`NOT`/`ONEINx`/`ABSDIF` macros removed.** Confirmed:
  `Neuron/types.h` is 32 lines and defines only `UWORD/SWORD/UDWORD/SDWORD`
  plus the `*_MAX/_MIN` constants.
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

### Resolved open questions

- **Open question 4 (C++ standard) is resolved.** Both `.vcxproj` files set
  `LanguageStandard = stdcpplatest` for **`Debug|Win32`** and **`Debug|x64`**.
  The `Release|Win32` / `Release|x64` blocks do **not** set `LanguageStandard`
  explicitly — confirm the effective Release standard before doing any
  `std::format`-dependent work, or add `stdcpplatest` to the Release blocks
  (a one-line fix that removes the ambiguity).

### Still accurate — work that remains

- **Phase A.2 — `extern` on function decls:** ~2863 occurrences across ~158
  headers. Not started.
- **Phase A.3 — `using FOO = struct FOO { ... };`:** **183** occurrences (the
  original estimate of ~129 has drifted *up*). Not started.
- **Phase B — type system:** `BOOL` appears ~4142 times across 156 headers;
  `TRUE`/`FALSE` ~7647 times; the `UDWORD/SDWORD/UWORD/SWORD` family ~12692
  times. `Neuron/types.h` still exists. Not started.
- **Phase C — remaining containers:** `HashTabl.cpp`, `PQueue.cpp`,
  `Ptrlist.cpp`, `Treap.cpp` are all still present and compiled in
  `Neuron.vcxproj`. (`Heap`/`Block` are already done, above.)
- **Phase E — WinSock2 transport:** the DirectPlay *deps* are gone, but
  `NetPlayStub.*` / `NetPlayCompat.cpp` contain **no** WinSock2 code
  (`WSAStartup`/`SOCK_DGRAM` not present) — the real UDP transport is still
  unwritten.
- **Phase F.2 — assert macro consolidation:** down to 3 spellings (`Fatal`
  ~1192, `DEBUG_ASSERT` ~60, `ASSERT` ~33; `MSG_BOX` is gone), not 6, but not
  yet consolidated.
- **Phase G.1 — generated parser output still checked in:** `LexYacc/` still
  holds `script.l/.y`, `script_y.c/.h`, `Script_l.c`, `Resource.l/.y` and the
  generated `.c`; `Neuron/` compiles `Script_l.cpp`, `Script_y.cpp`,
  `Interp/Stack/Event/CodePrint/Parse`; `InterstellarOutpost/` compiles
  `ScriptVals_l.cpp`/`ScriptVals_y.cpp`. **This overlaps with `script.md`** —
  see the note in §4 Phase G.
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
save/load removal, the object-list rewrite, and the StrRes→JSON migration;
re-measure before quoting them.) Win32 + x64 project configs are present for
both projects.

Concrete legacy signatures still found by grep:

- `BOOL`/`TRUE`/`FALSE` and the `UDWORD/SDWORD/UWORD/SWORD` typedef family are
  pervasive (see §0 for counts) — Phase B has not started.
- `extern` on function prototypes (~2863) and the `using FOO = struct FOO`
  pattern (183) are untouched.
- The custom containers `HASHTABLE`, `PQueue`, `Ptrlist`, `Treap` still exist
  and compile. (`Heap`/`Block` slab allocators have been deleted.)
- The lex/yacc **script** toolchain (`script.l/.y`, `Script_l/_y`,
  `ScriptVals_l/_y`) and the **resource** toolchain (`Resource.l/.y`,
  `Resource_l/_y`) are still in the tree. The `script.*` half is the subject of
  `script.md`.
- DirectPlay-era networking still appears as `NetPlayStub.*` /
  `NetPlayCompat.cpp` plus frontend call sites — but only as stubs; the real
  transport is unwritten and the `dplay` linker deps are already gone.

What is **not** legacy anymore: per-player object storage is `ObjectList<T>`
(std::list of `unique_ptr`), `MALLOC/FREE` and the block heap are gone,
`DebugTrace` is `std::format`-based, and the renderer is split behind
`IRenderBackend`.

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
| 1 | `BOOL` / `TRUE` / `FALSE` | ~156 headers | **Open** — Windows.h typedef leak | `bool` / `true` / `false` |
| 2 | `UDWORD` / `SDWORD` / `UWORD` / `SWORD` | everywhere | **Open** — `Neuron/types.h:15-18` | `<cstdint>` |
| 3 | `AND` / `OR` / `NOT` / `ONEINx` / `ABSDIF` | (formerly `types.h`) | **Done** — already removed | Keep deleted; use `&&`/`||`/`!`/`rand()%n==0`/`std::abs` |
| 4 | `MALLOC` / `FREE` macros | (formerly `Mem.h`) | **Done** — `Mem.h` deleted, macros gone | `std::unique_ptr`, `std::vector`, `new`/`delete` |
| 5 | Custom `OBJ_HEAP` / `BLOCK_HEAP` slab allocators | (formerly `Heap.*`/`Block.*`) | **Done** — files deleted | direct heap alloc |
| 6 | `HASHTABLE` + `PJW` hash | `HashTabl.cpp` | **Open** — custom, untyped | `std::unordered_map` |
| 7 | `QUEUE` priority queue | `PQueue.h/.cpp` | **Open** — hand-rolled doubly-linked | `std::priority_queue` |
| 8 | `PTRLIST` | `Ptrlist.h/.cpp` | **Open** — linked list of `void*` | `std::vector<T*>` |
| 9 | `TREAP` | `Treap.cpp`, `TreapInt.h` | **Open** — random BST | `std::map` (or delete if cold) |
| 10 | Per-player object lists | `ObjMem.h` | **Done** — now `ObjectList<T>` (`std::list<unique_ptr<T>>`) | n/a |
| 11 | `memset(&s, 0, sizeof(s))` + `W_FORMINIT sFormInit;` | UI code | Open (low priority) | `W_FORMINIT s = {};` |
| 12 | `extern` function prototypes in headers | ~158 headers | **Open** | Implicit external linkage; delete `extern` |
| 13 | DirectPlay compatibility surface (`NetPlayStub.*`, `NetPlayCompat.cpp`) | networking | **Partly done** — `dplay` deps + `IDirectPlay*` gone; transport still stubbed | WinSock2 UDP behind the existing compat API |
| 14 | Manual COM `Release()` | DX9, DInput | Open — ~20 manual `Release()` in `Neuron/`; `winrt::com_ptr`/`check_hresult` used in ~14 files | `winrt::com_ptr<T>` |
| 15 | `HRESULT` `if (FAILED(hr)) return FALSE;` | rendering/audio | Open | `winrt::check_hresult` |
| 16 | `DebugTrace((...))` double-paren macro | (engine-wide) | **Done** — now single-paren `std::format` | n/a |
| 17 | `pch.cpp`/`pch.h` precompiled headers | both projects | **Keep** | — |
| 18 | `using FOO = struct FOO { ... };` C-tag-name pattern | 183 sites | **Open** | `struct FOO { ... };` |

---

## 4. Simplification plan, ordered by yield-per-effort

The phases below are independent of one another except where noted. Each phase
keeps the game runnable at every commit.

### Phase A — Free wins (0 risk, no behavior change)

**Goal:** Delete macros and dead code that nobody depends on.

1. **Done:** `AND`/`OR`/`NOT`/`ONEINx`/`ABSDIF` are no longer in `types.h`.
2. **Open — drop the `extern` keyword on function declarations.** It's the
   default for functions. Mechanical sed across `*.h`. ~158 headers, ~2863
   `extern` occurrences.
3. **Open — replace `using FOO = struct FOO { ... };` with plain
   `struct FOO { ... };`** in every header. 183 occurrences. The `using` form
   was needed in C89, never in C++.
4. **Done:** the block-heap shim and `MALLOC`/`FREE` macros are gone; `Mem.h`
   was deleted. No remaining call sites.
5. **Mostly done:** `pieMatrix.h` is now a forwarding shim to `Transform.h`.
   One real `pie_Mat*` call site remains (`Geometry.cpp`); the rest are
   forwarding macros in `Transform.h`/`ivispatch.h`. Finish by porting that
   last call site and deleting the shim + the forwarding macros.

### Phase B — Type system cleanup

**Goal:** Make `bool` actually mean `bool` and integer widths self-documenting.
**Not started.**

1. **`BOOL` → `bool` / `TRUE` → `true` / `FALSE` → `false`.** The most
   pervasive change but also the safest: `BOOL` is `int` in `windows.h`, so the
   only places this matters are bitfields (grep finds zero `BOOL :1` bitfields)
   and `printf("%d", b)` formatting (cosmetic). The Windows API still uses
   `BOOL` at its boundary — that's fine, one cast at the call site.
2. **`UDWORD`/`SDWORD` → `uint32_t`/`int32_t`, `UWORD`/`SWORD` →
   `uint16_t`/`int16_t`.** Add `<cstdint>` includes in the same commit per file.
3. **Delete `Neuron/types.h` entirely** once items 1–2 are done. `UBYTE_MAX`
   et al. live in `<cstdint>` as `UINT8_MAX`.

**Risk:** Low and mechanical; `.clang-tidy` is present and already enforces
some of this.

### Phase C — Replace the remaining custom containers

`Heap`/`Block` are already deleted. Remaining work:

| Container | Files | Recommendation |
| --- | --- | --- |
| `HASHTABLE` (`HashTabl.cpp`) | few call sites | Replace with `std::unordered_map`. Net delete ~350 LOC. |
| `QUEUE` (`PQueue.cpp`) | pathfinding, AI | Replace with `std::priority_queue<T, std::vector<T>, Cmp>`. Net delete ~200 LOC. |
| `PTRLIST` (`Ptrlist.cpp`) | few call sites | Replace with `std::vector<T*>`. Net delete ~150 LOC. |
| `TREAP` (`Treap.cpp`) | few call sites | Replace with `std::map`, or delete if unused. Net delete ~250 LOC. |

Audit exact call-site counts before each conversion; several are low enough
that the container file can simply be deleted after a handful of edits.

> **Obsolete guardrail (kept for the record):** an earlier revision of this plan
> said *do not* replace the per-player intrusive `psNext`/`psPrev` lists with
> `std::list`, calling it a 3-week, code-*adding* project. The team decided
> otherwise and **already did it** — `ObjMem.h` now uses
> `ObjectList<T>` (`std::list<unique_ptr<T>>`). That guardrail no longer
> applies; the `for_each_player_obj` helper it recommended is moot.

### Phase D — Memory: owning smart pointers in the hot files

The `MALLOC`/`FREE` macros are already gone (Phase A.4) and several subsystems
have moved to `std::vector`/`std::unique_ptr` under separate PRs. Remaining
work is opportunistic, not a sweep:

1. **Owning resources held for the program lifetime** (sound buffers, IMD
   models, textures): `std::unique_ptr<T, Deleter>` where `Deleter` calls the
   existing free function. One commit per owning subsystem.
2. **Short-lived scratch buffers** (`p = malloc(n); ... free(p);` in one
   function): replace with `std::vector<uint8_t>(n)`.
3. **Everything else stays on `malloc`/`free`** until it changes for an
   unrelated reason.

### Phase E — Networking: finish retiring DirectPlay

The DirectPlay *dependencies* are already gone (`dplay.lib`/`dplayx.lib` linker
refs removed; zero `IDirectPlay*` symbols). What remains:

1. **Implement a real WinSock2 UDP transport** behind the existing
   `NetPlayStub` C API. Today `NetPlayStub.*` / `NetPlayCompat.cpp` are stubs
   with no `WSAStartup`/`SOCK_DGRAM` code. The wire protocol is already framed
   in `NetSystem.cpp`/`NetSupp.cpp`; the goal is just to fill in the transport.
2. Delete any residual dead transport shims once UDP is wired.

**Why it still matters:** with the stub in place the game builds and runs, but
LAN multiplayer does nothing until the transport exists.

### Phase F — Debug/log macros

1. **Done:** `DebugTrace` is already a single-paren `std::format`-based call.
2. **Open — collapse the assert macros.** There are now 3 spellings
   (`Fatal`, `DEBUG_ASSERT`, `ASSERT`) doing overlapping jobs. Collapse to two:
   `IO_ASSERT(cond, fmt, ...)` (runtime, always on) and `IO_DEBUG(fmt, ...)`
   (no-op in release).

### Phase G — Tools and build

1. **Open — stop checking in generated lex/yacc output.** `Script_l/_y`,
   `ScriptVals_l/_y`, `Resource_l/_y` and the `LexYacc/` originals are still
   tracked and compiled. **Coordinate with `script.md`:** that plan *deletes*
   the entire `script.*` toolchain (Phase 6 there). Do **not** spend effort
   "modernizing" the script lexer/parser build here — it is slated for removal.
   The `Resource.l/.y` toolchain is the only lex/yacc that this document's
   Phase G should address (and `script.md` §12.6 explicitly leaves Resource
   out of scope, so it has no other owner).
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

Phases are independent except as noted. Recommended order maximizes "delete
first, simplify second" — and skips everything already done in §0:

1. **Phase A.2 / A.3 — `extern` + `using struct` sweeps.** One day. Pure
   readability, zero behavior change.
2. **Phase B — Type system.** Two days. Mechanical; touches every file but no
   semantic change.
3. **Phase C — Remaining containers.** Per-container commits; each one deletes
   a custom file.
4. **Phase D — Memory hot files.** Opportunistic; stop when grep stops paying
   out.
5. **Phase F.2 — Assert consolidation.** Half day.
6. **Phase G.1 / G.3 — Resource lex/yacc + CMake.**
7. **Phase E — WinSock2 transport.** Largest behavior risk; wants its own QA
   cycle. Only if LAN multiplayer is in scope (see §8).

At each phase boundary: build x86 Debug + Release, boot to title screen, load a
campaign mission, host a LAN multiplayer match. (The old "save/load a game"
checkpoint is dropped — save/load has been removed from the game.)

---

## 7. Expected line-count outcome

The original line-count table is stale — `Heap`/`Block`/`Mem.h`, `StrRes` lex,
the object-list rewrite, and save/load removal have all already landed and
changed the baseline. Re-measure before quoting a target. The remaining
*open* deletions are roughly:

| Area | Approx. delta |
| --- | --- |
| `Neuron/types.h` + `BOOL`/`UDWORD` typedef declarations | ~−1.5k |
| `extern` keyword on function decls | ~−14k chars |
| `HashTabl.cpp` / `Ptrlist.cpp` / `Treap.cpp` / `PQueue.cpp` | ~−950 |
| `DebugTrace`/`Fatal`/`ASSERT` consolidation | ~−40 |
| Resource lex/yacc generated output | re-measure |

---

## 8. Open questions for the team

1. **Resource lex/yacc policy.** With `script.l/.y` slated for removal by
   `script.md` and `StrRes` already on JSON, `Resource.l/.y` is the last
   lex/yacc parser with no migration owner. Keep it (and document the
   flex/bison build dependency), or fold it into a hand-written parser too?
2. **Multiplayer scope.** Is LAN multiplayer in-scope for shipping? If not,
   Phase E shrinks to "delete the stub entry points" and the WinSock2 work
   disappears.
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

- type aliases (`UDWORD`, `BOOL`),
- macros (`MALLOC` ✓ gone, `AND` ✓ gone, `pie_MatBegin`),
- container APIs (`hashTable_Create`, `queue_Enqueue`),
- transport (`DirectPlay` ✓ deps gone).

Everything in that list is replaced by something a C++ programmer already
knows. That is the entire point of this plan.
