# script.md — Modern Script Interpreter Plan

A plan to retire the lex/yacc scripting toolchain and replace the `.slo`/`.vlo`
script pipeline with a hand-written, C++23, x64-clean interpreter.

Scope decisions confirmed with the team:

- **Refreshed syntax** — the language gets a cleaner surface syntax, and the
  ~202 existing asset files are converted to it (not kept byte-identical).
- **Full rewrite** — new lexer, parser, IR, interpreter, and event scheduler.
  Nothing of the lex/yacc pipeline or the `UDWORD`-bytecode VM survives.
- **Scripts only** — this plan covers `script.l`/`script.y` (`.slo`) and the
  `ScriptVals` value-file parser (`.vlo`). The sibling `Resource.l/.y` and
  `StrRes.l/.y` parsers are noted as related future work but are out of scope.

This document is a plan, not an implementation. It is deliberately concrete so
the work can be split into reviewable, individually-shippable phases.

---

## 1. What the script system looks like today

The game has two file types, both currently parsed by generated flex/bison C:

| File | Purpose | Parser today |
| --- | --- | --- |
| `.slo` | A *script program*: global/local variables, triggers, events, `if/else`, `while`, function calls. | `LexYacc/script.l` + `script.y` → generated `Neuron/Script_l.cpp` + `Script_y.cpp` (+`Script_y.h`) |
| `.vlo` | A *value file*: names a `.slo`, supplies initial values for its `public` variables, and either `run`s the script or stores it. | `InterstellarOutpost/ScriptVals_l.cpp` + `ScriptVals_y.cpp` (generated) |

Asset inventory: **69 `.slo`** files and **133 `.vlo`** files under
`InterstellarOutpost/Assets/Script/**` and `Assets/Multiplay/Script/**`.

### 1.1 The pipeline

```
.slo source ──► scriptCompile()  ──► SCRIPT_CODE (UDWORD bytecode)
                (script.l/.y)         │
.vlo source ──► scrvLoad()            ├──► eventNewContext() ──► SCRIPT_CONTEXT
                (ScriptVals_l/_y)     │
                                      ▼
                          interpRunScript()  (Neuron/Interp.cpp — stack VM)
                          eventProcessTriggers()  (Neuron/Event.cpp — scheduler)
                          Stack.cpp  (operand stack)
                          CodePrint.cpp  (disassembler / debug dump)
```

Entry points (`InterstellarOutpost/Data.cpp:1108-1155`):
`dataScriptLoad()` calls `scriptCompile`; `dataScriptLoadVals()` calls `scrvLoad`.

### 1.2 The two integration boundaries

The script system straddles two projects, and the rewrite must respect both:

**Neuron side (engine)** — `Neuron/Script.h` is the public facade. It owns the
compiler (`scriptCompile`), the interpreter (`Interp.cpp`), the operand stack
(`Stack.cpp`), the event/trigger scheduler (`Event.cpp`), and the symbol-table
types in `Parse.h`/`Interp.h`. It knows nothing about droids or structures.

**Game side (InterstellarOutpost)** — the game *registers* its vocabulary with
the engine through tables in `ScriptTabs.cpp`:

- `asTypeTable[]` — user types, keyed by the `SCR_USER_TYPES` enum in
  `ScriptTabs.h` (`ST_DROID`, `ST_STRUCTURE`, `ST_TEMPLATE`, `ST_GROUP`, …),
  each starting at `VAL_USERTYPESTART`.
- `asFuncTable[]` — several hundred callable C functions (`scrObjectInRange`,
  `scrBuildDroid`, …), each with a return type and a typed parameter list.
- `asObjTable[]` — object member variables with get/set accessor functions.
- `asExternTable[]` — external variables with get/set accessors.
- `asConstantTable[]` — named constants.
- callbacks declared via `SCR_CALLBACK_TYPES` (`CALL_GAMEINIT`,
  `CALL_DROID_ATTACKED`, …) starting at `TR_CALLBACKSTART`.

The engine receives these via `scriptSetTypeTab`, `scriptSetFuncTab`, etc.
**Any rewrite must keep this "engine defines the machinery, game defines the
vocabulary" split** — otherwise every gameplay function table entry has to be
rewritten too, which is out of scope.

### 1.3 The runtime semantics that must be preserved

These behaviours are load-bearing and the new design must reproduce them:

- **Triggers**: `init` (fires once), `wait`/`every` (timed), `code` (a boolean
  condition checked each tick), and callback triggers fired by game events.
- **Events** bound to triggers; an event runs when its trigger fires.
- **Pause / resume**: `pause` and `wait` suspend an event *mid-execution*. The
  VM records an instruction offset (`OP_PAUSE` → `eventAddPauseTrigger`) and the
  scheduler later resumes the event at that exact offset. This is the single
  hardest constraint on the new execution model.
- **Tick scheduling**: `eventProcessTriggers(currTime)` runs on a fixed tick
  (`SCR_TICKRATE = 100`).
- **Save/load**: `EvntSave.cpp` serialises live contexts and active triggers;
  `SCR_VAL_SAVE`/`SCR_VAL_LOAD` hooks per user type persist variable values.

---

## 2. Why replace it

### 2.1 lex/yacc problems

- **Generated C is checked into the tree** (`Script_l.cpp` 865 lines,
  `Script_y.cpp` 4330 lines, plus the `LexYacc/` originals and `.output`
  dumps — ~6k tracked lines of machine output).
- **Build depends on `C:\GnuWin32\bin\flex`/`bison`** hard-coded in
  `LexYacc/compile.cmd`. Not reproducible; not in CI.
- The generated code needs `#pragma warning(disable: ...)` and `--no-lines`
  hacks, uses `name-prefix` (`scr_`, `scrv_`) global-namespace mangling, and is
  effectively unreadable/unmaintainable.

### 2.2 x64 is structurally blocked by the current design

This is the decisive reason. The VM stores **everything as 32-bit `UDWORD`**,
including pointers:

- `OP_CALL` / `OP_VARCALL` store a raw C **function pointer** inline in the
  `UDWORD* pCode` stream and read it back with `scriptFunc = (SCRIPT_FUNC)*(ip+1)`
  (`Interp.cpp:376`). On x64 a function pointer is 64-bit — it does not fit in a
  `UDWORD` slot and is silently truncated.
- Object-typed **constants** and **string literals** are emitted into the same
  32-bit code stream.
- `stackPushResult(INTERP_TYPE, SDWORD data)` and
  `eventSetContextVar(..., UDWORD data)` pass object pointers through 32-bit
  integer parameters.
- `INTERP_VAL`'s union aliases a 32-bit `SDWORD ival` with a 64-bit
  `void* oval`; the VM copies values as `DWORD`.

None of this can be patched incrementally — the "every value is a `UDWORD`"
assumption is the architecture. A clean x64 build needs a value model and an
instruction model that are pointer-width-correct by construction. That is the
rewrite.

### 2.3 C++23 opportunity

A hand-written interpreter in modern C++ lets the value type be a
`std::variant`, lets diagnostics use `std::format`/`std::expected`, lets the IR
be a typed `std::vector<Instruction>` instead of bit-packed `UDWORD`s, and
removes the `BOOL`/`UDWORD`/`MALLOC` legacy idioms that `modern.md` is already
retiring elsewhere.

> **No on-disk binary format is needed.** Scripts are compiled from source at
> load time; there is no serialized compiled-script file to keep
> backward-compatible. This removes a whole class of format-versioning concerns
> and is why the new IR can be a plain in-memory C++ structure.

---

## 3. Goals and non-goals

**Goals**

1. Delete lex/yacc entirely from the script path: `script.l`, `script.y`, the
   generated `Script_l/_y`, `ScriptVals_l/_y`, and the `LexYacc/` script
   artifacts.
2. A hand-written lexer + recursive-descent parser, a typed AST, a typed IR,
   and a pointer-width-correct interpreter — all C++23, x64-clean, x86-clean.
3. Preserve every runtime semantic in §1.3, including pause/resume and
   save/load.
4. Preserve the engine/game split in §1.2 — the game keeps registering its
   vocabulary; only the *mechanism* of registration is modernized.
5. A refreshed, cleaner language surface, with all 202 asset files converted.
6. Make adding a language feature (new operator, new statement, new builtin) a
   localized change, not a grammar-file regeneration.

**Non-goals**

- Replacing `Resource.l/.y` or `StrRes.l/.y` (separate future work).
- Changing what the gameplay functions in `ScriptFuncs.cpp` *do*.
- An on-disk compiled-script format.
- A new scripting *paradigm* (it stays an imperative, event-driven language).

---

## 4. Target architecture

### 4.1 Module layout

New code lives in a `Neuron/Script/` folder (engine side); the `.vlo` loader
stays game-side because it depends on game tables.

| New file | Replaces | Role |
| --- | --- | --- |
| `Neuron/Script/ScriptDiag.h` | `scr_error` machinery | `std::expected`-based diagnostics: source location, message, severity. |
| `Neuron/Script/ScriptLexer.{h,cpp}` | `script.l` / `Script_l.cpp` | Source text → `std::vector<Token>`. |
| `Neuron/Script/ScriptAst.h` | (new) | AST node structs for declarations, statements, expressions. |
| `Neuron/Script/ScriptParser.{h,cpp}` | `script.y` / `Script_y.cpp` | Tokens → AST. Recursive-descent + Pratt expression parser. |
| `Neuron/Script/ScriptSema.{h,cpp}` | type-checking rules embedded in `script.y` | Name resolution, type checking, type-equivalence. |
| `Neuron/Script/ScriptValue.h` | `INTERP_VAL` | Pointer-width-correct tagged value. |
| `Neuron/Script/ScriptProgram.h` | `SCRIPT_CODE` / `Interp.h` IR | Typed IR: `std::vector<Instruction>`, trigger/event tables. |
| `Neuron/Script/ScriptCompiler.{h,cpp}` | codegen macros in `script.y` | AST → IR lowering. |
| `Neuron/Script/ScriptInterpreter.{h,cpp}` | `Interp.cpp` + `Stack.cpp` | Resumable IR walker + operand stack. |
| `Neuron/Script/ScriptEvents.{h,cpp}` | `Event.cpp` | Trigger/event scheduler, contexts, pause/resume. |
| `Neuron/Script/ScriptEngine.{h,cpp}` | `Script.h` / `Script.cpp` | Public facade + game-vocabulary registration API. |
| `Neuron/Script/ScriptDump.{h,cpp}` | `CodePrint.cpp` | Human-readable IR/AST dump (debug only). |
| `InterstellarOutpost/ScriptValueFile.{h,cpp}` | `ScriptVals_l/_y.cpp` | Hand-written `.vlo` parser, replaces `scrv_parse`. |

`Neuron/Script.h`, `Script.cpp`, `Interp.h`, `Interp.cpp`, `Stack.h`,
`Stack.cpp`, `Event.h`, `Event.cpp`, `Parse.h`, `CodePrint.h`, `CodePrint.cpp`
are deleted once callers move to `ScriptEngine.h`. `EvntSave.cpp` is rewritten
against the new context/trigger structs (it is not deleted — save/load stays).

### 4.2 Pipeline

```
.slo text
  └─► Lexer ──► tokens ──► Parser ──► AST ──► Sema ──► Compiler ──► ScriptProgram (IR)
                                                                        │
.vlo text ─► ScriptValueFile parser ─► instance request ────────────────┤
                                                                        ▼
                                              ScriptEngine::createContext()
                                                                        ▼
                                  ScriptEvents (scheduler) ─► ScriptInterpreter (IR walker)
```

Every stage returns `std::expected<T, ScriptDiag>` so a parse/type error is a
value, not a `longjmp`/global-error-flag dance. `Data.cpp` reports the
`ScriptDiag` (file, line, column, message) and fails the load cleanly.

### 4.3 The value model — `ScriptValue`

```cpp
// ScriptValue.h
enum class TypeId : int32_t { Bool, Int, String, Trigger, Event, Void,
                              UserTypeStart };   // game types extend from here

struct ScriptValue {
    TypeId type = TypeId::Void;
    std::variant<bool, int32_t, std::string,
                 void*>            // object handle for user/object types
        data;
};
```

Key property: the object case is `void*` — **native pointer width**. There is
no path where a pointer is squeezed into 32 bits. References (the old `VAL_REF`)
become a distinct `ScriptValue*`-carrying variant alternative rather than a
flag bit smuggled into the type enum.

This replaces `INTERP_VAL` and its 32/64-bit union aliasing. The per-user-type
`SCR_VAL_SAVE`/`SCR_VAL_LOAD` hooks survive unchanged in spirit — they are
re-expressed against `ScriptValue`.

### 4.4 The instruction model — typed IR, no bit-packing

```cpp
// ScriptProgram.h
enum class Op : uint8_t {
    PushConst, PushGlobal, PopGlobal, PushArray, PopArray, PushRef,
    Call, VarCall, Jump, JumpIfFalse, JumpIfTrue,
    BinaryOp, UnaryOp, Exit, Pause
};

struct Instruction {
    Op            op;
    BinUnOp       subOp;       // for BinaryOp/UnaryOp
    uint32_t      operand;     // index: const-pool / global / jump target / func table
    ScriptValue   inlineConst; // for PushConst (typed, pointer-safe)
};

struct ScriptProgram {
    std::vector<Instruction>          code;
    std::vector<TriggerDesc>          triggers;
    std::vector<EventDesc>            events;     // each: code range [begin,end)
    std::vector<TypeId>               globalTypes;
    std::vector<ArrayDesc>            arrays;
    std::vector<std::string>          debugNames; // names, line table
};
```

Crucially: **functions are referenced by index into a registered function
table**, never by raw pointer in the code stream. `Op::Call`'s `operand` is an
index; the interpreter resolves it through `ScriptEngine`'s function registry.
This is what makes the IR x64-clean *and* relocatable/save-safe.

Pause/resume stays trivial: a suspended event stores `{eventIndex,
instructionIndex}` — both plain integers — exactly as `OP_PAUSE` does today,
just without pointer hazards.

> **Execution-model note.** A flat IR walker is chosen over a pure AST
> tree-walker specifically because pause/resume needs a cheap, serialisable
> "where was I" cursor. An instruction index is that cursor. A tree-walker would
> need coroutines or an explicit continuation stack to resume mid-event;
> C++23 coroutines were considered and rejected as heavier than the problem
> needs and harder to save/restore. The IR is *typed C++ structs*, not
> bit-packed `UDWORD`s — so it keeps the resumability of bytecode without the
> x64 hazards.

### 4.5 Event scheduler

`ScriptEvents` is a direct re-expression of `Event.cpp` against the new types:
contexts own a `std::vector<ScriptValue>` of globals (replacing the
`VAL_CHUNK` linked list), active triggers live in a container keyed by
next-test-time, callbacks fire by `TriggerType` id. The scheduling *algorithm*
(init → code/timed triggers → callbacks, on a 100ms tick) is preserved exactly;
only the data structures are modernized. `eventProcessTriggers`,
`eventFireCallbackTrigger`, `eventAddPauseTrigger` keep equivalent entry points
on `ScriptEngine`.

---

## 5. The refreshed language

The current language is already C-like; the refresh is about consistency and
removing the parts that exist only because of lex/yacc, not about a new
paradigm. Goal: a script reads obviously to anyone who knows C/TypeScript.

### 5.1 `.slo` — proposed surface syntax

Old:

```
public  int       player;
public  STRUCTURE fact[4];
private int       n;

trigger factTrig(every, 100);

event factEvnt(factTrig)
{
    if (not (buildingDestroyed(factID[n], player)))
    {
        buildDroid(build[n], fact[n], player, 1);
    }
    n = n + 1;
}
```

Refreshed (illustrative — final grammar is a design deliverable of Phase 1):

```
// Player 0 factory script
var player   : int;          // 'var' = public/shared, the common case
var fact     : Structure[4];
local n      : int;          // 'local' replaces 'private'

trigger factTrig = every(100);

on factTrig {
    if !buildingDestroyed(factID[n], player) {
        buildDroid(build[n], fact[n], player, 1);
    }
    n += 1;
}

on init {
    setPowerLevel(power, player);
}
```

Refresh decisions to lock down in the Phase 1 grammar doc:

- One comment style decision (keep both `//` and `/* */` — cheap, familiar).
- `&&` / `||` / `!` as the canonical operators; keep `and`/`or`/`not` as
  accepted aliases during transition, then drop.
- Compound assignment (`+=`, `-=`) — small, high-value addition.
- `var` / `local` instead of `public` / `private` (the old names were
  storage-class jargon, not visibility).
- `on <trigger> { ... }` instead of `event name(trigger) { ... }` — events are
  rarely referenced by name; where they are (linking), allow `on name@trigger`.
- Type names normalized to `PascalCase` (`Structure`, `Droid`, `Template`).
- `true`/`false` lowercase canonical; `TRUE`/`FALSE` accepted then dropped.

The language stays statically typed against the game's type table; the type
checker (`ScriptSema`) is where `SCR_USER_TYPES` and `TYPE_EQUIV` equivalence
rules are enforced.

### 5.2 `.vlo` — proposed surface syntax

`.vlo` is pure data (bind a script + initial values). Refreshed sketch:

```
script "demo_p1.slo"
run                          // or: store "id"
{
    player  : int        = 1;
    power   : int        = 10000;
    fact[0] : Structure  = 36;
    build[0]: Template   = "NP-L-RocketPod-Wheels";
}
```

This stays in the same lexer/parser family as `.slo` (shared `Token`/`Lexer`),
so `ScriptValueFile` reuses `ScriptLexer` rather than carrying its own. JSON was
considered for `.vlo` since it is data, but rejected to keep one lexer, one
diagnostic format, and `[index]` array-element syntax that JSON lacks.

### 5.3 Transition strategy for the 202 asset files

To de-risk the asset conversion:

1. **Phase 1 — dual-accept.** The new parser accepts the *old* `.slo`/`.vlo`
   syntax first (it must, to validate the parser against real files before any
   conversion). The old lex/yacc output is deleted only once the new parser
   round-trips every asset.
2. **Phase 5 — one-time batch convert.** A `Tools/scriptconv` mode (the parser
   compiled as a CLI) reads each old-syntax file and emits the refreshed
   syntax. Run once over all 202 files; commit the converted assets.
3. **Phase 6 — drop old-syntax support** from the parser. The accepted-alias
   set (`and`/`TRUE`/`public`/…) is removed; the grammar is the refreshed one
   only.

This means at no single commit is the game un-runnable: old syntax works until
the converted assets land, then only new syntax is needed.

---

## 6. Game-side integration (`SCR_USER_TYPES` and the tables)

The game's vocabulary tables in `ScriptTabs.cpp` are **kept as data** — they are
not the legacy problem, the parser is. What changes is how the engine consumes
them.

Today: `scriptSetTypeTab(asTypeTable)` etc. hand the engine raw C arrays
terminated by sentinel rows, and the lexer reaches back into
`asScrTypeTab`/`asScrInstinctTab` globals via `scriptLookUp*`.

New: `ScriptEngine` exposes a typed registration API, and the *same* table data
feeds it:

```cpp
// ScriptEngine.h
class ScriptEngine {
public:
    void registerType(TypeId id, std::string_view name, AccessKind,
                       SaveFn, LoadFn);
    void registerFunction(std::string_view name, NativeFn,
                           TypeId returnType, std::span<const TypeId> params);
    void registerObjectVar(std::string_view name, /* type, get/set */ ...);
    void registerExternalVar(...);
    void registerConstant(std::string_view name, ScriptValue);
    void registerCallback(std::string_view name, TriggerType, /* params */);
    void registerTypeEquivalence(TypeId base, std::span<const TypeId> equiv);
};
```

`SCR_USER_TYPES` and `SCR_CALLBACK_TYPES` (the enums in `ScriptTabs.h`) stay —
they are the shared id space. `ScriptTabs.cpp` keeps `asTypeTable[]`,
`asFuncTable[]`, etc. as static data; `scrTabInitialize()` becomes a loop that
feeds each row to a `registerXxx` call instead of a single `scriptSetXxxTab`
pointer hand-off. This is a mechanical change to one function and keeps the
several-hundred-row tables exactly as authored.

The parser/`ScriptSema` query the engine's registries (by name) instead of the
old `scriptLookUpType`/`scriptLookUpVariable`/`scriptLookUpFunction` globals.
Name lookup moves from "lexer side-effect" to "explicit symbol-table query in
the parser" — which also fixes a real fragility: today the *lexer* classifies
identifiers, so the grammar depends on table state mid-parse.

`NativeFn` signature: the old `SCRIPT_FUNC = BOOL(*)()` reads parameters by
side-effect off the global stack (`stackPopParams`). The new `NativeFn` can keep
that contract initially (`bool(ScriptInterpreter&)`) so `ScriptFuncs.cpp`'s
~hundreds of functions need not change in this project — only `stackPopParams`/
`stackPushResult` are re-implemented against `ScriptValue` with pointer-correct
overloads. Modernizing the function *bodies* is explicitly out of scope.

---

## 7. x64 / C++23 correctness checklist

The rewrite is "done for x64" when all of these hold:

- [ ] No function pointer is ever stored in the IR; `Op::Call` uses a table
      index (`uint32_t`).
- [ ] `ScriptValue`'s object case is `void*`; no 32-bit truncation path exists.
- [ ] `stackPushResult` / `stackPopParams` have pointer-correct overloads and
      no `SDWORD`-carries-a-pointer signature remains.
- [ ] `eventSetContextVar` / `eventGetContextVal` exchange `ScriptValue`, not
      `UDWORD data`.
- [ ] `EvntSave.cpp` serialises indices and typed values, never raw pointers.
- [ ] No `INTERP_TYPE`/`OPCODE` bit-packing (`OPCODE_SHIFT`, `VAL_REF`,
      `ARRAY_DIMENSION_SHIFT`) survives — fields are separate struct members.
- [ ] Builds clean with `/std:c++latest` (already set per `modern.md` §0) for
      **both** x86 and x64 configurations of `Neuron.vcxproj` and
      `InterstellarOutpost.vcxproj`.
- [ ] No `BOOL`/`UDWORD`/`MALLOC` in any new `Script/` file (consistent with
      `modern.md` Phases A/B/D).

---

## 8. Extensibility — making future changes cheap

The rewrite should make these one-file changes:

- **New builtin function**: add a row to `asFuncTable[]` in `ScriptTabs.cpp`.
  No grammar, no engine change. (Already true in spirit; the rewrite keeps it.)
- **New operator**: add a `BinUnOp` enum value, a Pratt-table row in
  `ScriptParser`, a `case` in `ScriptInterpreter::binaryOp`. Three localized
  edits, no codegen tool.
- **New statement** (e.g. `for`): add an AST node, a parse function, a
  `compile` case. The recursive-descent parser makes this additive.
- **New user type**: add to `SCR_USER_TYPES` and `asTypeTable[]` — unchanged
  from today.
- **Diagnostics**: every stage already threads `ScriptDiag`; a new check is a
  new `std::expected` early-return.

A short `Neuron/Script/README.md` (or a section appended here) should document
"to add X, touch Y" once the code lands.

---

## 9. Phased execution plan

Each phase is independently reviewable. The game stays buildable and runnable at
every phase boundary.

| Phase | Work | Exit criterion |
| --- | --- | --- |
| **0. Grammar spec** | Write the refreshed `.slo`/`.vlo` grammar (EBNF) + the old→new mapping table. No code. | Team sign-off on the grammar doc. |
| **1. Lexer + parser, old syntax** | `ScriptLexer`, `ScriptAst`, `ScriptParser` accepting the **current** syntax. CLI harness. | Parses all 69 `.slo` + 133 `.vlo` with no errors; AST dumps look right. |
| **2. Sema + compiler + IR** | `ScriptSema`, `ScriptValue`, `ScriptProgram`, `ScriptCompiler`. | Every asset compiles to IR; `ScriptDump` output cross-checked against `CodePrint` for a sample set. |
| **3. Interpreter + events** | `ScriptInterpreter`, `ScriptEvents`, `ScriptEngine` facade; rewrite `EvntSave` against new structs. | New engine runs a script context start-to-finish, incl. pause/resume and a callback. |
| **4. Wire into the game** | `ScriptTabs.cpp` `scrTabInitialize` feeds `registerXxx`; `ScriptValueFile` replaces `ScriptVals_l/_y`; `Data.cpp` calls the new facade. Delete `Script_l/_y`, `ScriptVals_l/_y`, `Interp`, `Stack`, `Event`, `CodePrint`, `Parse.h`, `Script.h/.cpp`; update both `.vcxproj`. | Game boots, loads a campaign mission, AI scripts run, save/load works — **old-syntax assets still in place.** |
| **5. Convert assets** | Run `scriptconv` over all 202 files; commit refreshed-syntax assets. | Game runs identically on converted assets. |
| **6. Drop old syntax** | Remove transitional aliases from the parser; delete `LexYacc/script.*`, `Script_l.c`, `script_y.*`, `Script_y.output`. | Parser accepts only the refreshed grammar; `git grep` finds no lex/yacc in the script path. |

Suggested checkpoints at each boundary (mirroring `modern.md` §6): build x86 +
**x64** Debug/Release, boot to title, load a campaign mission (exercises
`.slo`+`.vlo`), trigger a scripted callback, save and reload.

> Per `modern.md` §0, phases 3–5 must be done in an environment that can
> compile and run the game; they cannot be validated from a build-less
> environment.

---

## 10. Files: added / changed / deleted

**Added** — `Neuron/Script/`: `ScriptDiag.h`, `ScriptLexer.{h,cpp}`,
`ScriptAst.h`, `ScriptParser.{h,cpp}`, `ScriptSema.{h,cpp}`, `ScriptValue.h`,
`ScriptProgram.h`, `ScriptCompiler.{h,cpp}`, `ScriptInterpreter.{h,cpp}`,
`ScriptEvents.{h,cpp}`, `ScriptEngine.{h,cpp}`, `ScriptDump.{h,cpp}`;
`InterstellarOutpost/ScriptValueFile.{h,cpp}`.

**Changed** — `InterstellarOutpost/ScriptTabs.cpp` (registration loop),
`ScriptTabs.h` (keeps `SCR_USER_TYPES`/`SCR_CALLBACK_TYPES`),
`ScriptVals.{h,cpp}` (uses `ScriptValueFile`), `Data.cpp` (new facade calls),
`Neuron/EvntSave.cpp` (new structs); both `.vcxproj` + `.filters`; the 202
asset files (Phase 5).

**Deleted** — `Neuron/Script.h`, `Script.cpp`, `Script_l.cpp`, `Script_y.cpp`,
`Script_y.h`, `Interp.h`, `Interp.cpp`, `Stack.h`, `Stack.cpp`, `Event.h`/`.cpp`
(folded into `ScriptEvents`), `CodePrint.h`, `CodePrint.cpp`, `Parse.h`;
`InterstellarOutpost/ScriptVals_l.cpp`, `ScriptVals_y.cpp`, `ScriptVals_y.h`;
`LexYacc/script.l`, `script.y`, `script_y.c`, `script_y.h`, `Script_l.c`,
`Script_y.output`.

Net: removes ~6k lines of generated/tracked parser output plus the legacy VM,
adds a smaller hand-written interpreter. Final line count is expected to be
lower, consistent with `modern.md`'s "delete, don't add" principle.

---

## 11. Risks

| Risk | Mitigation |
| --- | --- |
| Behaviour drift in obscure scripts (timing, trigger order). | Phase 4 keeps old-syntax assets unchanged so any drift is *engine*, not *syntax*. `ScriptDump` vs `CodePrint` diff in Phase 2. |
| Pause/resume regressions. | Resume cursor is an explicit `{event, instruction}` index pair; covered by a dedicated checkpoint. |
| Save/load incompatibility. | `EvntSave` rewrite lands in Phase 3 with the interpreter; old saves are not a constraint (campaign saves are not cross-version). Confirm with team — see §12. |
| `stackPopParams` contract subtly different for `ScriptFuncs.cpp`'s hundreds of callers. | Keep the side-effecting stack contract; only re-implement the stack itself. No `ScriptFuncs.cpp` body changes. |
| Asset conversion mistakes across 202 files. | `scriptconv` is the *same* parser; converted files are re-parsed in Phase 5 and the game is re-run. |
| x64 audio/other blockers (`modern.md` §11 notes 32-bit QMixer). | Out of scope here — this plan makes the *script* subsystem x64-clean; whole-game x64 is gated separately. |

---

## 12. Open questions for the team

1. **Save compatibility.** Must existing saved games keep loading after the
   `EvntSave` rewrite, or is a save-format break acceptable (new game required)?
   This plan assumes a break is acceptable.
2. **`.vlo` format.** Confirm the keep-it-in-the-script-lexer-family choice in
   §5.2, vs. a JSON `.vlo` consistent with the recent `.ani`→JSON migration.
3. **Transitional alias lifetime.** Keep `and`/`or`/`TRUE`/`public` accepted as
   aliases only through Phase 6, or keep them indefinitely as legal synonyms?
4. **`scriptconv` placement.** Ship the converter as a `Tools/` CLI, or a hidden
   command-line mode of the game executable? (It is the parser either way.)
5. **Resource/StrRes.** Out of scope now — but the new `ScriptLexer`/parser
   infrastructure could later absorb `Resource.l/.y` and `StrRes.l/.y` to fully
   delete `LexYacc/`. Worth a follow-up plan?
