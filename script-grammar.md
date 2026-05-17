# script-grammar.md — Unified Script Grammar Specification

**Phase 0 deliverable of `script.md`.** This document specifies the refreshed,
unified script language that replaces the `.slo`/`.vlo` lex/yacc pipeline. It is
a *specification*, not an implementation — Phase 1 (`ScriptLexer`,
`ScriptParser`) builds against it.

Status: **draft — awaiting team sign-off** (the Phase 0 exit criterion). The
genuine open decisions are collected in §10; everything else is a firm
proposal. The illustrative syntax in `script.md` §5.1 is superseded by this
document where the two differ.

Scope: this covers `script.l`/`script.y` (`.slo`) and `ScriptVals_l`/`_y`
(`.vlo`) only. `Resource.l/.y` and `StrRes.l/.y` are out of scope (`script.md`
§12.6).

---

## 1. File extension and file kinds

The unified format uses one extension: **`.script`** (`script.md` §12.1).
`.slo` and `.vlo` are retired.

A `.script` file is one of three *kinds*, distinguished purely by which
sections it contains — there is no kind keyword:

| Kind | Has program decls? | Has `instance` section? | Role |
| --- | --- | --- | --- |
| **Merged** | yes | yes | A self-contained runnable script (former single-reference `.slo`+`.vlo` pair, fully merged). |
| **Module** | yes | no | A shared program imported by others (former `.slo` referenced by ≥2 `.vlo`). Not runnable on its own. |
| **Instance** | no (only `import`) | yes | A thin runnable script: imports a module, supplies its values (former `.vlo` of a shared `.slo`). |

The data system already resolves script files by resource-type string
(`"SCRIPT"` / `"SCRIPTVAL"` in `Data.cpp`), not by extension, so the kind a
loader expects is decided by the `.wrf` asset list, not by the grammar.

---

## 2. Lexical grammar

### 2.1 Whitespace and comments

Whitespace (space, tab, CR, LF) separates tokens and is otherwise insignificant.

- Line comment: `//` to end of line.
- Block comment: `/* ... */`. Block comments **do not nest** (matches the
  current lexer). Reaching end-of-file inside a block comment is an error.

Both forms are kept — they are cheap and familiar (`script.md` §5.1).

### 2.2 Identifiers

```
identifier = letter , { letter | digit } ;
letter     = "A".."Z" | "a".."z" | "_" ;
digit      = "0".."9" ;
```

Identifiers are case-sensitive. Type names are **not** reserved words: they are
ordinary identifiers resolved against the engine's type registry by `ScriptSema`
(`script.md` §6). This removes the current fragility where the *lexer*
classifies an identifier by reaching into live table state mid-parse.

### 2.3 Literals

```
int_literal    = digit , { digit } ;                 (* 32-bit signed *)
string_literal = '"' , { any_char_except_quote } , '"' ;
bool_literal   = "true" | "false" ;
```

- Integers are decimal, 32-bit signed. A negative value is the unary `-`
  operator applied to an `int_literal` (there is no negative literal token).
- String literals have **no escape sequences** (matches the current lexer); a
  string literal cannot contain a `"`. Strings are used for asset names
  (stat/sound identifiers). Adding escapes is a possible future change (§10).
- Floating point is **not** part of the language (the current lexer's `float`
  rule is dead code).

### 2.4 Keywords

Canonical keywords of the refreshed grammar:

```
import   var      local    trigger  event    on       init
wait     every    code     inactive if       else     while
ref      instance run      store    true     false
```

Keywords are reserved and cannot be used as identifiers. `true`/`false` are
both keywords and the boolean literals.

Legacy keywords that **do not exist** in the refreshed grammar (see §7 and §8
for old→new and transitional handling): `function`, `public`, `private`,
`pause`, `exit`, `link`, `script` (the `.vlo` directive), and the
`and`/`or`/`not`, `TRUE`/`FALSE`, `INT`/`BOOL` spellings.

### 2.5 Operators and punctuation

```
arithmetic : +  -  *  /
comparison : ==  !=  <  <=  >  >=
logical    : &&  ||  !
assignment : =  +=  -=
punctuation: ( )  { }  [ ]  ;  ,  :  .
```

`+=` and `-=` are new (`script.md` §5.1). There is no `%`, no `*=`/`/=`, no
increment/decrement — none are used by any asset and they are not proposed
here (§10 notes them as trivial future additions).

### 2.6 Expression precedence

Expressions are parsed by a Pratt parser (`script.md` §4.4, §8). Precedence,
loosest first; all binary operators are left-associative:

| Level | Operators | Kind |
| --- | --- | --- |
| 1 | `\|\|` | binary |
| 2 | `&&` | binary |
| 3 | `==` `!=` | binary |
| 4 | `<` `<=` `>` `>=` | binary |
| 5 | `+` `-` | binary |
| 6 | `*` `/` | binary |
| 7 | `-` `!` | prefix unary |
| 8 | `[ ]` `.` `( )` | postfix (index, member, call) |

Assignment is **not** an expression operator — it appears only in
`assign_stmt` and `init_assign` (§3). This matches the current grammar and
keeps `if (a = b)` from being legal.

---

## 3. The unified grammar (EBNF)

Notation: `=` defines, `,` concatenation, `|` alternation, `{ }` zero-or-more,
`[ ]` optional, `( )` grouping, `"..."` terminal, `(* *)` comment.

```ebnf
script_file   = { import_decl } , { declaration } , [ instance_section ] ;

(* ---- imports -------------------------------------------------------- *)
import_decl   = "import" , string_literal , ";" ;

(* ---- program declarations ------------------------------------------ *)
declaration   = var_decl | trigger_decl | event_decl ;

var_decl      = ( "var" | "local" ) , ident_list , ":" , type_ref , ";" ;
ident_list    = identifier , { "," , identifier } ;
type_ref      = type_name , { "[" , int_literal , "]" } ;   (* 0+ dims *)
type_name     = identifier ;        (* resolved against the type registry *)

trigger_decl  = "trigger" , identifier , "=" , trigger_spec , ";" ;
trigger_spec  = "wait"  , "(" , int_literal , ")"
              | "every" , "(" , int_literal , ")"
              | "code"  , "(" , expression , [ "," , int_literal ] , ")"
              | "inactive"
              | callback_ref ;
callback_ref  = identifier ;        (* a CALL_* name in the callback registry *)

event_decl    = "event" , identifier , "on" , event_source , block ;
event_source  = identifier                              (* a declared trigger *)
              | "init"
              | "inactive"
              | "wait"  , "(" , int_literal , ")"        (* inline triggers *)
              | "every" , "(" , int_literal , ")"
              | "code"  , "(" , expression , [ "," , int_literal ] , ")"
              | callback_ref , [ "(" , [ cb_param_list ] , ")" ] ;
cb_param_list = cb_param , { "," , cb_param } ;
cb_param      = [ "ref" ] , expression ;   (* a "ref" param must be an lvalue *)

(* ---- statements ----------------------------------------------------- *)
block         = "{" , { statement } , "}" ;
statement     = block
              | if_stmt
              | while_stmt
              | assign_stmt
              | call_stmt ;
if_stmt       = "if" , "(" , expression , ")" , statement ,
                [ "else" , statement ] ;
while_stmt    = "while" , "(" , expression , ")" , statement ;
assign_stmt   = lvalue , ( "=" | "+=" | "-=" ) , expression , ";" ;
call_stmt     = call_expr , ";" ;

(* ---- expressions ---------------------------------------------------- *)
expression    = (* binary operators by §2.6 precedence *)
                unary_expr , { binary_op , unary_expr } ;
unary_expr    = [ "-" | "!" ] , postfix_expr ;
postfix_expr  = primary , { postfix } ;
postfix       = "[" , expression , "]"
              | "." , identifier
              | "(" , [ arg_list ] , ")" ;
arg_list      = expression , { "," , expression } ;
primary       = int_literal | string_literal | bool_literal
              | identifier
              | "(" , expression , ")" ;
call_expr     = identifier , "(" , [ arg_list ] , ")" ;   (* postfix_expr
                                                             ending in a call *)
lvalue        = identifier , { "[" , expression , "]" | "." , identifier } ;

(* ---- instance section ---------------------------------------------- *)
instance_section = "instance" , run_directive ,
                   "{" , { init_assign } , "}" ;
run_directive    = "run" | "store" , string_literal ;
init_assign      = lvalue , "=" , const_expr , ";" ;
const_expr       = [ "-" ] , int_literal | string_literal | bool_literal ;
```

### 3.1 Notes on the grammar

- **Declaration order is free.** `import`s come first and the `instance`
  section (if any) comes last, but `var`/`local`/`trigger`/`event`
  declarations may appear in any order. `ScriptSema` resolves names in a
  separate pass, so forward references within a file are legal. (The current
  lexer-classifies-identifiers design forces declare-before-use; the rewrite
  drops that constraint.)
- **`event_source`** is either a *named* trigger (the `identifier` case), the
  intrinsic `init` trigger, or an *inline anonymous* trigger
  (`wait`/`every`/`code`/`inactive`/callback). Inline triggers cannot be
  rebound by `setEventTrigger`, since they have no name (see §10, O1).
- **`init`** is an intrinsic trigger that fires exactly once when a context
  starts. It is only an `event_source`; it cannot appear in a `trigger_decl`.
- **`code(expr)` / `code(expr, interval)`** is the boolean-condition trigger
  (`script.md` §1.3 "`code` trigger"). The optional second argument is the
  check interval in ticks; when omitted it defaults to every tick.
- **`ref` callback parameters** bind a callback's output value back into a
  variable; a `ref` argument must be an lvalue. Non-`ref` callback arguments
  are filter/in values (e.g. a player id). The callback's registered signature
  fixes which positions are `ref`; `ScriptSema` checks the call against it.
- **`store "id"`** registers the program under an id without running it (for
  later lookup). No current asset uses it; it is kept for parity with the old
  `.vlo` `store` directive.
- Statements terminate with `;` only for `assign_stmt` and `call_stmt`;
  `if`/`while` bodies are statements (typically a `block`).

---

## 4. Type system

The language is statically typed. `ScriptSema` enforces typing against the
game's type registry (`script.md` §6); type-equivalence rules (`TYPE_EQUIV`)
are enforced there.

### 4.1 Built-in types

| Name | Notes |
| --- | --- |
| `int` | 32-bit signed integer. |
| `bool` | `true` / `false`. |

A `String` value exists for string literals (asset-name arguments and
`instance` values) but **string-typed variables are not part of the
language** — consistent with the current lexer (`string type isn't
implemented yet`). `Trigger` and `Event` are value types only in the sense of
`ScriptValue` (`script.md` §4.3); scripts refer to triggers/events by name,
they do not declare variables of those types.

### 4.2 Game (user) types — name normalization

User type names are normalized to `PascalCase` (`script.md` §5.1). The
registry id space (`SCR_USER_TYPES` in `ScriptTabs.h`) is unchanged; only the
*spelling* used in scripts changes. Full mapping (from `asTypeTable[]` in
`ScriptTabs.cpp`):

| Old (`.slo`/`.vlo`) | New (`.script`) |
| --- | --- |
| `INTMESSAGE` | `IntMessage` |
| `BASEOBJ` | `BaseObject` |
| `DROID` | `Droid` |
| `STRUCTURE` | `Structure` |
| `FEATURE` | `Feature` |
| `BASESTATS` | `BaseStats` |
| `COMPONENT` | `Component` |
| `BODY` | `Body` |
| `PROPULSION` | `Propulsion` |
| `ECM` | `Ecm` |
| `SENSOR` | `Sensor` |
| `CONSTRUCT` | `Construct` |
| `WEAPON` | `Weapon` |
| `REPAIR` | `Repair` |
| `BRAIN` | `Brain` |
| `TEMPLATE` | `Template` |
| `STRUCTUREID` | `StructureId` |
| `STRUCTURESTAT` | `StructureStat` |
| `FEATURESTAT` | `FeatureStat` |
| `DROIDID` | `DroidId` |
| `TEXTSTRING` | `TextString` |
| `SOUND` | `Sound` |
| `LEVEL` | `Level` |
| `GROUP` | `Group` |
| `RESEARCHSTAT` | `ResearchStat` |

The exact casing of acronyms/abbreviations (`Ecm` vs `ECM`, `BaseObject` vs
`BaseObj`, `IntMessage` vs `IntMsg`) is a sign-off item (§10, O3).

### 4.3 Arrays

Arrays are fixed-size, declared by appending `[ size ]` to the type. Multiple
dimensions are supported and **are used** (e.g. `targetX[2][5]`,
`startTech[2][10]` in `fastdemo.slo`):

```
local board : int[2][5];      (* old: private int board[2][5]; *)
```

Indices are expressions; element access chains postfix `[ ]`: `board[i][j]`.

---

## 5. `import` semantics

A `.script` file may import shared modules:

```
import "skirmishai.script";
```

Rules:

1. **Top of file only.** All `import_decl`s precede the first `declaration`.
2. **Path / name.** The string is a script-file name resolved by the data
   system, the same namespace the old `.vlo` `script "..."` directive used
   (typically a bare filename, no directory).
3. **The target must be a Module** — program declarations only, no `instance`
   section. Importing a Merged or Instance file is an error.
4. **Visibility.** An import brings the module's `var` (shared) declarations,
   `trigger`s, and `event`s into the importing file's namespace. A module's
   `local` declarations stay private to the module.
5. **The importing file's `instance` section** supplies initial values for the
   imported module's `var` variables (see §6).
6. **Transitive imports** are allowed (a module may import another module).
   Importing the same module by more than one path resolves it **once**
   (diamond imports are deduplicated). Import **cycles are an error**.
7. **No redefinition.** A name brought in by an import must not collide with a
   name declared in the importing file, nor with a name from another import;
   `ScriptSema` reports a redefinition diagnostic.

`import` is also a general extensibility primitive — shared libraries of
helper events/triggers — not only a conversion artifact (`script.md` §8).

### 5.1 How `import` is applied during asset conversion (`script.md` §5.2)

The 129 instances reference 66 distinct programs; 10 programs are shared by ≥2
instances (`script.md` §12.2). Conversion applies:

- A program referenced by **exactly one** instance → the program and that
  instance are **fully merged** into one **Merged** `.script` file.
- A program referenced by **two or more** instances → the program becomes a
  **Module** `.script`; each former instance becomes a thin **Instance**
  `.script` that does `import "<module>.script";` then carries only its
  `instance` section.

Net result: zero program-text duplication, one file format throughout.

---

## 6. The instance section

The `instance` section replaces the `.vlo` value file. It supplies initial
values for the `var` (shared) variables of the program — either the program
declared in the same file (Merged kind) or the imported module (Instance
kind).

```
instance run {
    player   = 1;
    fact[0]  = 36;
    build[0] = "NP-L-RocketPod-Wheels";
}
```

- `run` runs the script immediately on load; `store "id"` stores it under an
  id without running. (All current assets use `run`.)
- Each `init_assign` targets a `var` of the program by name; array elements
  are addressed with literal indices (`fact[0]`, `board[1][3]`).
- The value is a constant: an integer (optionally negated), a string literal,
  or a boolean. The **type is taken from the variable's declaration** — the
  redundant per-line type token of the old `.vlo` (`player INT 1`) is dropped.
- Only `var` variables may be initialized here; `local` variables may not.
  Assigning an unknown name, a `local`, or a wrong-typed value is a
  `ScriptSema` error.

---

## 7. Old → new mapping

This is the reference table for `scriptconv` (the dual-accept parser +
`ScriptDump` pretty-printer, `script.md` §12.4) and for manual review.

### 7.1 `.slo` program constructs

| Old `.slo` | New `.script` |
| --- | --- |
| `public  int x;` | `var x : int;` |
| `private int x;` | `local x : int;` |
| `public  int a, b;` | `var a, b : int;` |
| `public  STRUCTURE fact[4];` | `var fact : Structure[4];` |
| `private int grid[2][5];` | `local grid : int[2][5];` |
| `private int uplinkX[3], tempX;` | `local uplinkX : int[3];` + `local tempX : int;` *(mixed array/scalar decls are split)* |
| `int` / `INT` | `int` |
| `bool` / `BOOL` | `bool` |
| `TRUE` / `FALSE` | `true` / `false` |
| `and` / `or` / `not` | `&&` / `\|\|` / `!` |
| user type `STRUCTURE`, `DROID`, … | `Structure`, `Droid`, … (§4.2) |
| `trigger t(every, 100);` | `trigger t = every(100);` |
| `trigger t(wait, 50);` | `trigger t = wait(50);` |
| `trigger t(inactive);` | `trigger t = inactive;` |
| `trigger t(expr, 20);` | `trigger t = code(expr, 20);` |
| `trigger t(CALL_X);` | `trigger t = CALL_X;` |
| `event e(t) { … }` | `event e on t { … }` |
| `event e(init) { … }` | `event e on init { … }` |
| `event e(inactive) { … }` | `event e on inactive { … }` |
| `event e(every, 50) { … }` | `event e on every(50) { … }` |
| `event e(CALL_X) { … }` | `event e on CALL_X { … }` |
| `event e(CALL_X, p, ref q) { … }` | `event e on CALL_X(p, ref q) { … }` |
| `x = x + 1;` | `x += 1;` *(`scriptconv` may also leave it verbatim — §10, O4)* |
| `if (c) { … } else { … }` | unchanged |
| `while (c) { … }` | unchanged |
| `obj.member`, `arr[i]` | unchanged |
| `foo(a, b);` (call statement) | unchanged |
| `// …`, `/* … */` | unchanged |
| `pause(20);` | **removed** — event must be manually restructured (`script.md` §12.5) |

### 7.2 `.vlo` value-file constructs

| Old `.vlo` | New `.script` |
| --- | --- |
| `script "demo.slo"` | merged away (single-ref) **or** `import "demo.script";` (shared) |
| `run` | `instance run { … }` |
| `store "id"` | `instance store "id" { … }` |
| `player INT 1` | `player = 1;` |
| `fact[0] STRUCTURE 36` | `fact[0] = 36;` |
| `build[0] TEMPLATE "NP-…"` | `build[0] = "NP-…";` |
| `// …` comments | unchanged |

### 7.3 Constructs removed entirely

| Old construct | Disposition |
| --- | --- |
| `pause` statement | Removed — MMO has no pause (`script.md` §1.3, §12.5). Not mechanical: pause-bearing events are hand-restructured into timed `wait`/`every`/`code` triggers in Phase 5. |
| `function` keyword / user-defined script functions | Dropped — **no asset declares one** (every `function` occurrence in the assets is in a comment). See §10, O2. |
| `exit` statement | Dropped — **no asset uses it**. Could be re-added cheaply as an early-return from an event if wanted (§10, O2). |
| `link` keyword | Dropped — **no asset uses it**. |

---

## 8. Transitional aliases (dual-accept parser)

`script.md` §5.3 phases the migration: the new parser is **dual-accept** from
Phase 1 (it parses the current `.slo`+`.vlo` syntax so the lex/yacc output can
be deleted before assets are converted), assets are converted in Phase 5, and
old-syntax support is removed in Phase 6.

During Phases 1–5 the parser additionally accepts these legacy spellings; all
are removed in Phase 6 (`script.md` §12.3), after which each construct has
exactly one canonical spelling:

| Legacy spelling | Canonical |
| --- | --- |
| `public` / `private` | `var` / `local` |
| `and` / `or` / `not` | `&&` / `\|\|` / `!` |
| `TRUE` / `FALSE` | `true` / `false` |
| `INT` / `BOOL` | `int` / `bool` |
| old `event name(trigger) { … }` form | `event name on trigger { … }` |
| old `trigger name(spec);` form | `trigger name = spec;` |
| `.vlo` `script`/`run`/`store` file form | unified `import` + `instance` |
| UPPERCASE user type names | `PascalCase` (§4.2) |

The dual-accept parser is one parser with two surface syntaxes feeding one
AST; it is not a separate codebase. The transitional aliases are a migration
convenience only — they are **not** permanent synonyms.

---

## 9. Worked examples

### 9.1 A single-reference script → one Merged file

Old `cam2BX.slo`:

```
public  int   player, power;
public  SOUND powTransSnd;

event start(wait, 40)
{
    addPower(power, player);
    playSound(powTransSnd, player);
}
```

Old `cam2BX.vlo`:

```
script "cam2BX.slo"
run
{
    player       INT   0
    power        INT   1500
    powTransSnd  SOUND "power-transfer"
}
```

New unified `cam2bx.script` (Merged):

```
// cam2bx.script — power boost

var player, power : int;
var powTransSnd   : Sound;

event start on wait(40) {
    addPower(power, player);
    playSound(powTransSnd, player);
}

instance run {
    player      = 0;
    power       = 1500;
    powTransSnd = "power-transfer";
}
```

### 9.2 A shared program → one Module + thin Instances

A program shared by several instances (e.g. `skirmishAI.slo`, shared by 8
`.vlo`) becomes a **Module** — program section only:

```
// skirmishai.script — Module (shared AI program)

var player : int;
var numScouts, numDefenders, numAttackers : int;
trigger tick = every(20);

event aiTick on tick {
    // ... AI logic ...
}
```

Each former `.vlo` becomes a thin **Instance** file:

```
// skirmishai1.script — Instance for computer player 1

import "skirmishai.script";

instance run {
    player       = 1;
    numScouts    = 3;
    numDefenders = 3;
    numAttackers = 6;
}
```

### 9.3 A callback event with `ref` parameters

Old:

```
event droidbuilt(CALL_NEWDROID, enemy1, ref newDroid, ref structure)
{
    if (myResponsibility(enemy1)) {
        groupAddDroid(attackGroup, newDroid);
    }
}
```

New:

```
event droidbuilt on CALL_NEWDROID(enemy1, ref newDroid, ref structure) {
    if (myResponsibility(enemy1)) {
        groupAddDroid(attackGroup, newDroid);
    }
}
```

---

## 10. Open questions for team sign-off

These are the points a reviewer must decide before Phase 1 begins. Each has a
recommendation.

**O1 — Event identity / `on` form.** `script.md` §5.1 sketched anonymous
events (`on factTrig { … }`). But events are referenced **by name** —
`setEventTrigger(eventName, inactive)` is used throughout the assets, and
inline `every`/callback triggers have no name to key on. This document
therefore **keeps a required event name**: `event <name> on <source> { }`.
*Recommendation: adopt the named form (specified in §3).* Alternative: make
events anonymous and rebind triggers instead of events — rejected because it
breaks per-event `setEventTrigger` and inline-trigger events.

**O2 — Drop `function`, `exit`, `link`?** No asset uses any of them.
*Recommendation: drop all three* (specified in §7.3). If the team wants
user-defined script functions or an event early-return as a *new* feature,
that is an additive change for a later phase (`script.md` §8 "new statement"),
not part of this migration.

**O3 — Type-name casing.** §4.2 normalizes user types to `PascalCase`. Confirm
the casing of acronyms/abbreviations: `Ecm` vs `ECM`, `BaseObject` vs
`BaseObj`, `IntMessage` vs `IntMsg`, `StructureId` vs `StructureID`.
*Recommendation: the §4.2 table as written* (acronyms title-cased, common
words spelled out).

**O4 — Does `scriptconv` introduce `+=`?** `+=`/`-=` are new operators. The
converter could mechanically rewrite `x = x + e;` → `x += e;`, or leave
assignments verbatim and let authors adopt `+=` over time.
*Recommendation: leave verbatim* — keep conversion minimal and diff-reviewable;
`+=` is then an opt-in authoring convenience.

**O5 — `code` trigger spelling.** The boolean-condition trigger is `code(...)`
here, matching `script.md` §1.3's "`code` trigger" terminology. `when(...)`
reads more naturally. *Recommendation: `code(...)`* for terminology
continuity; flagged in case the team prefers `when`.

**O6 — Future, non-blocking.** `%` (modulo), `*=`/`/=`, string escape
sequences, and string-typed variables are all absent today and not proposed.
Each is a localized future addition under `script.md` §8 and need not gate
Phase 0.

---

## 11. Sign-off checklist

Phase 0 is complete when the team confirms:

- [ ] File extension `.script` and the three file kinds (§1).
- [ ] Lexical grammar: comments, identifiers, literals, keyword set,
      operator set, precedence (§2).
- [ ] The unified EBNF grammar (§3).
- [ ] Type set and the user-type name-normalization table (§4).
- [ ] `import` semantics and the conversion import/merge rule (§5).
- [ ] `instance` section semantics (§6).
- [ ] The old→new mapping tables (§7).
- [ ] The transitional-alias set and its Phase 6 removal (§8).
- [ ] Resolutions to the open questions O1–O5 (§10).

On sign-off, Phase 1 (`ScriptLexer`, `ScriptAst`, `ScriptParser`) builds
against this document.
```
