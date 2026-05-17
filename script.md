# script.md — Modern Script Interpreter Plan

A plan to retire the lex/yacc scripting toolchain and replace the `.slo`/`.vlo`
script pipeline with a hand-written, C++23, x64-clean interpreter.

Scope decisions confirmed with the team:

- **Refreshed syntax** — the language gets a cleaner surface syntax, and the
  existing asset files are converted to it (not kept byte-identical).
- **Full rewrite** — new lexer, parser, typed AST, interpreter, and event
  scheduler. Nothing of the lex/yacc pipeline or the `UDWORD`-bytecode VM
  survives.
- **One unified script file** — the program (`.slo`) and its value/instance
  file (`.vlo`) are merged into a single common script format with a single
  parser. The two-format / two-parser split is gone.
- **No pause/resume** — the `pause`/mid-event-suspend feature is *removed*. The
  project is moving to an MMO model that does not support pausing; events run
  start-to-finish each time their trigger fires.
- **Save-format break is acceptable** — no need to keep old saved games
  loadable across the rewrite.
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
`InterstellarOutpost/Assets/Script/**` and `Assets/Multiplay/Script/**`. The
133 `.vlo` files reference only 69 distinct `.slo` programs — the `.vlo` is an
*instance* of a program: the same AI script run for several players with
different parameters. Some programs are shared widely (`genexp.slo` by 21
`.vlo` files, `genbet.slo` by 12, `vtols.slo` by 10, `skirmishai.slo` by 8).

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

### 1.3 Runtime semantics — kept vs dropped

**Kept** (the new design must reproduce these exactly):

- **Triggers**: `init` (fires once), `wait`/`every` (timed — `wait` fires once
  after a delay, `every` repeats), `code` (a boolean condition tested each
  tick), and callback triggers fired by game events.
- **Events** bound to triggers; an event runs when its trigger fires.
- **Tick scheduling**: `eventProcessTriggers(currTime)` runs on a fixed tick
  (`SCR_TICKRATE = 100`).
- **Save/load** of live contexts: variable values and which triggers are
  active. (`EvntSave.cpp` — rewritten, not deleted.)

**Dropped** (per the MMO direction — no pause support):

- The **`pause` statement** and mid-event suspension (`OP_PAUSE`,
  `eventAddPauseTrigger`, the `TR_PAUSE` trigger type). Events now always run
  from their first statement to their last within a single tick; there is no
  "resume an event partway through its code" path.
- This removes the single hardest constraint on the execution model — see
  §4.4. `wait`/`every` triggers are unaffected: they *start* an event afresh,
  they never suspend one.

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
- There are **two** parsers (`script.*` and `ScriptVals.*`) for what is
  conceptually one script system — double the surface for no benefit.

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
assumption is the architecture. A clean x64 build needs a value model that is
pointer-width-correct by construction. That is the rewrite.

### 2.3 C++23 opportunity

A hand-written interpreter in modern C++ lets the value type be a
`std::variant`, lets diagnostics use `std::format`/`std::expected`, and removes
the `BOOL`/`UDWORD`/`MALLOC` legacy idioms that `modern.md` is already retiring
elsewhere. With pause/resume gone, the runtime can be a direct AST tree-walker —
no bytecode, no IR, no disassembler — which is both simpler and more extensible.

> **No on-disk binary format is needed.** Scripts are parsed from source at load
> time; there is no serialized compiled-script file to keep
> backward-compatible. This is why the in-memory program can be a plain
> type-checked AST.

---

## 3. Goals and non-goals

**Goals**

1. Delete lex/yacc entirely from the script path: `script.l`, `script.y`, the
   generated `Script_l/_y`, `ScriptVals_l/_y`, and the `LexYacc/` script
   artifacts.
2. A hand-written lexer + recursive-descent parser, a typed AST, a name/type
   checker, and a pointer-width-correct tree-walking interpreter — all C++23,
   x64-clean, x86-clean.
3. Preserve the kept runtime semantics in §1.3; drop pause/resume.
4. Preserve the engine/game split in §1.2 — the game keeps registering its
   vocabulary; only the *mechanism* of registration is modernized.
5. **One unified script file format** with one parser, replacing the
   `.slo`+`.vlo` pair.
6. A refreshed, cleaner language surface, with all asset files converted.
7. Make adding a language feature (new operator, new statement, new builtin) a
   localized change, not a grammar-file regeneration.

**Non-goals**

- Replacing `Resource.l/.y` or `StrRes.l/.y` (separate future work).
- Changing what the gameplay functions in `ScriptFuncs.cpp` *do*.
- An on-disk compiled-script format.
- A new scripting *paradigm* (it stays an imperative, event-driven language).
- Keeping old saved games loadable (a save break is accepted).

---

## 4. Target architecture

### 4.1 Module layout

New code lives in a `Neuron/Script/` folder (engine side). Because the `.slo`
and `.vlo` formats are merged into one, there is now **one parser** — the
separate game-side value-file parser disappears entirely.

| New file | Replaces | Role |
| --- | --- | --- |
| `Neuron/Script/ScriptDiag.h` | `scr_error` machinery | `std::expected`-based diagnostics: source location, message, severity. |
| `Neuron/Script/ScriptLexer.{h,cpp}` | `script.l` / `Script_l.cpp` / `ScriptVals_l.cpp` | Source text → `std::vector<Token>`. |
| `Neuron/Script/ScriptAst.h` | (new) | AST node structs for declarations, statements, expressions, and the instance/value section. |
| `Neuron/Script/ScriptParser.{h,cpp}` | `script.y` / `Script_y.cpp` / `ScriptVals_y.cpp` | Tokens → AST. Recursive-descent + Pratt expression parser. One parser for the whole unified format. |
| `Neuron/Script/ScriptSema.{h,cpp}` | type-checking rules embedded in the grammars | Name resolution, type checking, type-equivalence; produces a `ScriptProgram`. |
| `Neuron/Script/ScriptValue.h` | `INTERP_VAL` | Pointer-width-correct tagged value. |
| `Neuron/Script/ScriptProgram.h` | `SCRIPT_CODE` | The type-checked program: AST root + global/trigger/event/array tables; the thing a context is created from. |
| `Neuron/Script/ScriptInterpreter.{h,cpp}` | `Interp.cpp` + `Stack.cpp` | Tree-walking evaluator + native-call argument buffer. |
| `Neuron/Script/ScriptEvents.{h,cpp}` | `Event.cpp` | Trigger/event scheduler and contexts. |
| `Neuron/Script/ScriptEngine.{h,cpp}` | `Script.h` / `Script.cpp` | Public facade + game-vocabulary registration API. |
| `Neuron/Script/ScriptDump.{h,cpp}` | `CodePrint.cpp` | Human-readable AST/program dump (debug only). |

Note there is **no `ScriptCompiler` and no IR**: with pause/resume gone the
interpreter walks the type-checked AST directly. `ScriptProgram` *is* the
"compiled" artifact.

`Neuron/Script.h`, `Script.cpp`, `Interp.h`, `Interp.cpp`, `Stack.h`,
`Stack.cpp`, `Event.h`, `Event.cpp`, `Parse.h`, `CodePrint.h`, `CodePrint.cpp`
are deleted once callers move to `ScriptEngine.h`. `EvntSave.cpp` is rewritten
against the new context/trigger structs (save/load stays). The game-side
`ScriptVals.cpp` keeps its runtime bookkeeping (context store, base-pointer
list, `ST_GROUP` helpers) rewritten against the new types, but loses its
parser-facing API (`scrv_parse`, `scrvSetInputBuffer`, `scrvLookUp*`).

### 4.2 Pipeline

```
unified .script text
   └─► Lexer ──► tokens ──► Parser ──► AST ──► Sema ──► ScriptProgram
                                                             │
                                          ScriptEngine::createContext()
                                                             ▼
                              ScriptEvents (scheduler) ─► ScriptInterpreter (AST walker)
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
become a distinct variant alternative (a pointer to a `ScriptValue`) rather than
a flag bit smuggled into the type enum.

This replaces `INTERP_VAL` and its 32/64-bit union aliasing. The per-user-type
`SCR_VAL_SAVE`/`SCR_VAL_LOAD` hooks survive in spirit — re-expressed against
`ScriptValue`.

### 4.4 Execution model — tree-walking interpreter

With the `pause` feature removed, an event always runs to completion in one
call. The interpreter is therefore a straightforward recursive AST walker:

- Expressions evaluate by recursion, each returning a `ScriptValue`.
- Statements (`if`, `while`, assignment, call) execute by recursion over the
  AST; no instruction pointer, no operand stack for control flow.
- The infinite-loop guard is kept as a per-run statement/step counter
  (equivalent to today's `INTERP_MAXINSTRUCTIONS`).
- **Native function calls** keep the existing contract: `asFuncTable` functions
  read their parameters off a stack via `stackPopParams` and push results via
  `stackPushResult`. So the interpreter keeps a small `ScriptValue` *argument
  buffer* — pointer-correct — that those calls use. This is the only "stack"
  that remains, and it exists purely so the hundreds of functions in
  `ScriptFuncs.cpp` need **zero changes**.

This is simpler than the old bytecode VM and the previously-considered IR: no
`OPCODE` enum, no `aOpSize`, no bit-packing (`OPCODE_SHIFT`, `VAL_REF`,
`ARRAY_DIMENSION_SHIFT`), no disassembler. Adding a statement type is "add an
AST node + a parse function + an `eval`/`exec` case" — see §8.

> Why a tree-walker is now the right call: the only reason the old design
> needed a flat instruction stream with a saveable instruction pointer was
> pause/resume — an event could suspend mid-code and had to remember "where was
> I." Without that feature there is nothing to resume, so the IR layer earns
> nothing and is dropped.

### 4.5 Event scheduler

`ScriptEvents` is a re-expression of `Event.cpp` against the new types:
contexts own a `std::vector<ScriptValue>` of globals (replacing the `VAL_CHUNK`
linked list), active triggers live in a container keyed by next-test-time,
callbacks fire by trigger id. The scheduling *algorithm* (init → code/timed
triggers → callbacks, on a 100ms tick) is preserved — minus the `TR_PAUSE`
case, which is deleted outright. `eventProcessTriggers`,
`eventFireCallbackTrigger`, `eventNewContext` keep equivalent entry points on
`ScriptEngine`.

---

## 5. The unified script format

### 5.1 One file, two sections

Today a runnable unit is a `.vlo` + the `.slo` it names. The unified format
puts both in one file. A script file has an optional **program section**
(declarations, triggers, events, code) and an optional **instance section**
(initial values + run/store directive). The file extension is `.script`
(decided — see §12.1). No C++ source hard-codes the old extensions: the data
system resolves script files by resource-type string (`"SCRIPT"` /
`"SCRIPTVAL"` in `Data.cpp`), so the change touches only asset filenames and
the `.wrf` lists that name them.

The current language is already C-like; the refresh is about consistency and
removing the parts that exist only because of lex/yacc, not a new paradigm.
Goal: a script reads obviously to anyone who knows C/TypeScript.

Old `.slo`:

```
public  int       player;
public  STRUCTURE fact[4];
private int       n;

trigger factTrig(every, 100);

event factEvnt(factTrig)
{
    if (not (buildingDestroyed(factID[n], player)))
        buildDroid(build[n], fact[n], player, 1);
    n = n + 1;
}
```

Old `.vlo` (separate file):

```
script "demo_p1.slo"
run
{
    player   INT       1
    fact[0]  STRUCTURE 36
    build[0] TEMPLATE  "NP-L-RocketPod-Wheels"
}
```

Refreshed, unified (illustrative — final grammar is a Phase 0 deliverable):

```
// demo_p1.script  — Player 1 factory script

var player : int;          // 'var' = shared/public, the common case
var fact   : Structure[4];
local n    : int;          // 'local' replaces 'private'

trigger factTrig = every(100);

on factTrig {
    if !buildingDestroyed(factID[n], player) {
        buildDroid(build[n], fact[n], player, 1);
    }
    n += 1;
}

on init { setPowerLevel(power, player); }

// instance section: initial values for this script's run
instance run {
    player   = 1;
    fact[0]  = 36;
    build[0] = "NP-L-RocketPod-Wheels";
}
```

Refresh decisions to lock down in the Phase 0 grammar doc:

- Keep both `//` and `/* */` comments (cheap, familiar).
- `&&` / `||` / `!` canonical; `and`/`or`/`not` accepted as aliases during
  transition, then dropped.
- Compound assignment (`+=`, `-=`) — small, high-value addition.
- `var` / `local` instead of `public` / `private` (storage-class jargon → plain
  visibility words).
- `on <trigger> { ... }` instead of `event name(trigger) { ... }`.
- Type names normalized to `PascalCase` (`Structure`, `Droid`, `Template`).
- `true`/`false` lowercase canonical; `TRUE`/`FALSE` accepted then dropped.
- `instance run { ... }` / `instance store "id" { ... }` for the value section,
  replacing the `.vlo`'s `run` / `store` directives.

> The complete Phase 0 grammar specification — full EBNF, lexical grammar,
> `import` semantics, type-name normalization, and the old→new mapping — is in
> **`script-grammar.md`**.

The language stays statically typed against the game's type table; `ScriptSema`
is where `SCR_USER_TYPES` and `TYPE_EQUIV` equivalence rules are enforced.

### 5.2 Merging the files — the `import` rule

133 `.vlo` reference only 69 `.slo`; some `.slo` are shared by up to 21 `.vlo`.
Inlining a shared program into every instance would duplicate it 21×. So the
unified format supports a one-line **`import`** of a shared program module, and
the conversion (§5.3) applies this rule:

- A `.slo` referenced by **exactly one** `.vlo` → the two are **fully merged**
  into a single self-contained `.script` file (program + `instance` section).
  This is the majority of the long tail.
- A `.slo` referenced by **several** `.vlo` → the program becomes a shared
  module `foo.script` (program section only); each former `.vlo` becomes a thin
  `.script` that does `import "foo.script";` then carries only its `instance`
  section.

Net result: roughly 59 fully-merged files + ~10 shared module files + ~74 thin
instance files (~143 files), with **zero program-text duplication** and one
file format throughout. `import` is a small, well-understood feature and is
itself a useful extensibility primitive (shared libraries of helper events).

### 5.3 Conversion of existing assets

To de-risk the change:

1. **Phase 1 — dual-accept.** The new parser first accepts the *old*
   `.slo`+`.vlo` syntax (both forms — it is one parser now). The old lex/yacc
   output is deleted only once the new parser round-trips every asset.
2. **Phase 5 — one-time batch convert + merge.** `scriptconv` is not a
   compiler — it is the dual-accept parser plus the `ScriptDump` pretty-printer,
   invoked as a hidden command-line mode of the game executable (see §12.4). It
   reads each old `.slo`/`.vlo` pair and emits the refreshed unified syntax,
   applying the §5.2 import/inline rule. Run once; commit the converted
   `.script` assets and delete the old `.slo`/`.vlo`.
   *Caveat — `pause`:* syntax conversion is mechanical, but `pause` removal is
   not. The 24 `.slo` files / 77 call sites that use `pause` (see §12.5) must be
   **manually restructured** — `scriptconv` cannot rewrite a `pause`, because
   dropping it collapses a paced sequence into a single tick. Treat the
   pause-bearing files as a separate, tracked restructuring task within Phase 5.
3. **Phase 6 — drop old-syntax support** from the parser; remove the accepted
   aliases (`and`/`TRUE`/`public`/…). The grammar is the refreshed unified one
   only.

At no single commit is the game un-runnable: old syntax works until the
converted assets land, then only the new syntax is needed.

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

`ScriptSema` queries the engine's registries (by name) instead of the old
`scriptLookUpType`/`scriptLookUpVariable`/`scriptLookUpFunction` globals. Name
lookup moves from "lexer side-effect" to "explicit symbol-table query in the
parser/sema" — which also fixes a real fragility: today the *lexer* classifies
identifiers, so the grammar depends on table state mid-parse.

`NativeFn` keeps the old `SCRIPT_FUNC` contract — parameters read by
side-effect off the argument buffer (`stackPopParams`), result pushed
(`stackPushResult`) — so `ScriptFuncs.cpp`'s functions need no changes. Only
`stackPopParams`/`stackPushResult` are re-implemented against `ScriptValue`
with pointer-correct overloads. Modernizing the function *bodies* is out of
scope.

---

## 7. x64 / C++23 correctness checklist

The rewrite is "done for x64" when all of these hold:

- [ ] No function pointer is ever stored in script data; native functions are
      resolved through `ScriptEngine`'s registry / a registered `NativeFn`.
- [ ] `ScriptValue`'s object case is `void*`; no 32-bit truncation path exists.
- [ ] `stackPushResult` / `stackPopParams` have pointer-correct overloads and
      no `SDWORD`-carries-a-pointer signature remains.
- [ ] Context variable get/set exchange `ScriptValue`, not `UDWORD data`.
- [ ] `EvntSave.cpp` serialises indices and typed values, never raw pointers.
- [ ] No `INTERP_TYPE`/`OPCODE` bit-packing survives — AST/program fields are
      separate, properly-typed struct members.
- [ ] Builds clean with `/std:c++latest` (already set per `modern.md` §0) for
      **both** x86 and x64 configurations of `Neuron.vcxproj` and
      `InterstellarOutpost.vcxproj`.
- [ ] No `BOOL`/`UDWORD`/`MALLOC` in any new `Script/` file (consistent with
      `modern.md` Phases A/B/D).

---

## 8. Extensibility — making future changes cheap

The rewrite should make these one-file changes:

- **New builtin function**: add a row to `asFuncTable[]` in `ScriptTabs.cpp`.
  No grammar, no engine change.
- **New operator**: add an enum value, a Pratt-table row in `ScriptParser`, and
  an `eval` case in `ScriptInterpreter`. Three localized edits, no codegen tool.
- **New statement** (e.g. `for`): add an AST node, a parse function, an `exec`
  case. The recursive-descent parser makes this additive.
- **New user type**: add to `SCR_USER_TYPES` and `asTypeTable[]` — unchanged
  from today.
- **Shared script libraries**: `import` (added in §5.2) lets common events live
  in one module instead of being copy-pasted.
- **Diagnostics**: every stage threads `ScriptDiag`; a new check is a new
  `std::expected` early-return.

A short `Neuron/Script/README.md` should document "to add X, touch Y" once the
code lands.

---

## 9. Phased execution plan

Each phase is independently reviewable. The game stays buildable and runnable at
every phase boundary.

| Phase | Work | Exit criterion |
| --- | --- | --- |
| **0. Grammar spec** | Write the refreshed unified grammar (EBNF), the file extension, the `import` semantics, and the old→new mapping. No code. | Team sign-off on the grammar doc. |
| **1. Lexer + parser** | `ScriptLexer`, `ScriptAst`, `ScriptParser` accepting the **current** `.slo` and `.vlo` syntax. CLI harness. | Parses all 69 `.slo` + 133 `.vlo` with no errors; AST dumps look right. |
| **2. Sema + program** | `ScriptSema`, `ScriptValue`, `ScriptProgram`. Name resolution and type checking against the game tables. | Every asset type-checks to a `ScriptProgram`. |
| **3. Interpreter + events** | `ScriptInterpreter` (tree-walker + arg buffer), `ScriptEvents`, `ScriptEngine` facade; rewrite `EvntSave` against new structs. | New engine runs a context start-to-finish, incl. timed triggers and a callback. |
| **4. Wire into the game** | `ScriptTabs.cpp` `scrTabInitialize` feeds `registerXxx`; `Data.cpp` calls the new facade; `ScriptVals.cpp` bookkeeping ported. Delete `Script_l/_y`, `ScriptVals_l/_y`, `Interp`, `Stack`, `Event`, `CodePrint`, `Parse.h`, `Script.h/.cpp`; update both `.vcxproj`. | Game boots, loads a campaign mission, AI scripts run, save/load works — **old-syntax assets still in place.** |
| **5. Convert + merge assets** | Run `scriptconv` over all 202 files; emit unified `.script` files per the §5.2 rule; commit them; delete old `.slo`/`.vlo`. | Game runs identically on the converted unified assets. |
| **6. Drop old syntax** | Remove transitional aliases from the parser; delete `LexYacc/script.*`, `Script_l.c`, `script_y.*`, `Script_y.output`. | Parser accepts only the refreshed unified grammar; `git grep` finds no lex/yacc in the script path. |

Suggested checkpoints at each boundary (mirroring `modern.md` §6): build x86 +
**x64** Debug/Release, boot to title, load a campaign mission (exercises a
program + its instance values), trigger a scripted callback, save and reload.

> Per `modern.md` §0, phases 3–5 must be done in an environment that can
> compile and run the game; they cannot be validated from a build-less
> environment.

---

## 10. Files: added / changed / deleted

**Added** — `Neuron/Script/`: `ScriptDiag.h`, `ScriptLexer.{h,cpp}`,
`ScriptAst.h`, `ScriptParser.{h,cpp}`, `ScriptSema.{h,cpp}`, `ScriptValue.h`,
`ScriptProgram.h`, `ScriptInterpreter.{h,cpp}`, `ScriptEvents.{h,cpp}`,
`ScriptEngine.{h,cpp}`, `ScriptDump.{h,cpp}`, `Neuron/Script/README.md`.

**Changed** — `InterstellarOutpost/ScriptTabs.cpp` (registration loop),
`ScriptTabs.h` (keeps `SCR_USER_TYPES`/`SCR_CALLBACK_TYPES`),
`ScriptVals.{h,cpp}` (runtime bookkeeping ported, parser API removed),
`Data.cpp` (new facade calls), `Neuron/EvntSave.cpp` (new structs); both
`.vcxproj` + `.filters`; the asset files become unified `.script` files
(Phase 5).

**Deleted** — `Neuron/Script.h`, `Script.cpp`, `Script_l.cpp`, `Script_y.cpp`,
`Script_y.h`, `Interp.h`, `Interp.cpp`, `Stack.h`, `Stack.cpp`, `Event.h`/`.cpp`
(folded into `ScriptEvents`), `CodePrint.h`, `CodePrint.cpp`, `Parse.h`;
`InterstellarOutpost/ScriptVals_l.cpp`, `ScriptVals_y.cpp`, `ScriptVals_y.h`;
`LexYacc/script.l`, `script.y`, `script_y.c`, `script_y.h`, `Script_l.c`,
`Script_y.output`; the old `.slo`/`.vlo` assets (replaced by `.script`).

Net: removes ~6k lines of generated/tracked parser output plus the legacy VM,
the IR, and a whole second parser, and adds a smaller hand-written tree-walking
interpreter. Final line count is expected to be substantially lower, consistent
with `modern.md`'s "delete, don't add" principle.

---

## 11. Risks

| Risk | Mitigation |
| --- | --- |
| Behaviour drift in obscure scripts (timing, trigger order). | Phase 4 keeps old-syntax assets unchanged so any drift is *engine*, not *syntax*. The dual-accept parser lets old and new be diff-tested. |
| Asset conversion mistakes across 202 files / the import-merge rule. | `scriptconv` is the *same* parser; converted files are re-parsed in Phase 5 and the game is re-run. Each converted file is type-checked before commit. |
| `stackPopParams` contract subtly different for `ScriptFuncs.cpp`'s hundreds of callers. | Keep the side-effecting argument-buffer contract; only re-implement the buffer itself. No `ScriptFuncs.cpp` body changes. |
| Dropping `pause` changes behaviour of any script that used it. | Audit done (§12.5): `pause` is used in **24 `.slo` files / 77 active call sites**, mostly campaign `Text/` scripts pacing audio and messages. Removal is accepted per the MMO direction, but conversion is **not** mechanical — each pause-bearing event is manually restructured into timed `wait`/`every` triggers (or a message/audio queue) as a tracked Phase 5 task. |
| Save/load regressions from the `EvntSave` rewrite. | Save break is accepted; `EvntSave` is simpler without `TR_PAUSE`. Covered by the save/reload checkpoint. |
| x64 blockers elsewhere (`modern.md` §11 notes 32-bit QMixer). | Out of scope — this plan makes the *script* subsystem x64-clean; whole-game x64 is gated separately. |

---

## 12. Resolved decisions

The §12 open questions have been answered by the team. Each decision and its
supporting evidence is recorded below.

### 12.1 File extension — **`.script`**

The unified format uses the new `.script` extension; `.slo`/`.vlo` are retired.
Impact is small: no C++ source hard-codes the old extensions — `Data.cpp` keys
its loader table on the resource-type strings `"SCRIPT"` / `"SCRIPTVAL"`, and
the `.slo`/`.vlo` names appear only in `.wrf` asset lists. The change is
confined to asset filenames and the `.wrf` files that reference them.

### 12.2 Import vs full inline — **`import`**

The §5.2 import/inline rule stands. Confirmed by the asset survey: **10 `.slo`
programs are shared by two or more `.vlo` files** —

| Program | `.vlo` references |
| --- | --- |
| `genexp.slo` | 21 |
| `genbet.slo` | 12 |
| `vtols.slo` | 10 |
| `skirmishai.slo` | 8 |
| `vtols2.slo` | 6 |
| `cam3daynight.slo` | 5 |
| `tech.slo` | 4 |
| `cam1daynight.slo` | 4 |
| `setdisk.slo` | 2 |
| `reinforcement.slo` | 2 |

Full inlining would duplicate `genexp` 21×. Shared programs become `import`-ed
modules; the remaining ~59 single-reference programs are fully merged with
their instance.

### 12.3 Transitional alias lifetime — **dropped after Phase 6**

`and`/`or`/`not`, `TRUE`/`FALSE`, `public`/`private` are accepted only as a
migration convenience. Once the assets are converted (Phase 5) the aliases are
removed (Phase 6); the refreshed grammar then has exactly one spelling per
construct — no permanent synonyms.

### 12.4 `scriptconv` placement — **no compiler; a mode of the game exe**

The runtime is a pure tree-walking interpreter over the in-memory AST: there is
no compile step and no on-disk compiled artifact (§4.4). The text script stays
resident, so parsing-at-load is not a performance concern. Consequently the
one-time asset converter is not a separate tool or project — it is the
dual-accept parser plus the `ScriptDump` pretty-printer, invoked as a hidden
command-line mode of the existing game executable. No `Tools/` project is
added; the mode is removed in Phase 6 with the old-syntax parser code.

### 12.5 `pause` usage — **removed; scripts manually restructured**

The MMO direction does not support pausing, so the `pause` statement,
`OP_PAUSE`, and `TR_PAUSE` are removed (§1.3, §4.4). The audit shows `pause` is
*not* rare: it is used in **24 `.slo` files across 77 active call sites**
(plus ~40 commented-out occurrences), almost all in campaign `Text/` scripts
where it paces audio and on-screen messages inside a single event
(e.g. `pause(20); //increased to allow all audio before won`).

This is **not** a mechanical conversion. `scriptconv` rewrites syntax but
cannot rewrite a `pause`: without it the paced segments of an event all run on
one tick. Each pause-bearing event must be hand-restructured — split the paced
segments into separate timed `wait`/`every` triggers, or move message/audio
pacing into a queue. Phase 5 carries this as a dedicated restructuring task for
the 24 files, tracked separately from the bulk syntax conversion. The
behaviour change is accepted per the MMO direction.

### 12.6 Resource/StrRes — **out of scope, no follow-up committed**

`Resource.l/.y` and `StrRes.l/.y` (and their generated `Resource_l/_y.c`,
`StrRes_l/_y.c`) stay as-is. `LexYacc/` is **not** fully deleted by this plan,
and the flex/bison build dependency remains for those two parsers. Absorbing
them into the new `ScriptLexer` infrastructure later is technically possible
but is not committed work.
