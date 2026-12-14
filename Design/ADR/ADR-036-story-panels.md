# ADR-036 — The story's panels are worked out by a client-side teller from the server's step, and their text is a C++ table

**Status:** accepted, 2026-12-13, on the owner's choice that day of "Panels and text" as the next piece. Builds items 4 and 5 of [`Story.md`](../Story.md) §7: the objectives and comms panels, the skip offer's buttons, and the lines of §4 in one table. Item 5 departs from §7's wording, which asked for a table the owner can edit "without touching code"; see decision 1.

## Context

[ADR-035](ADR-035-story-state-on-the-server.md) put the story's step on the server and sends it to the client as `StoryStatus` beside the stockpile. The server sends nothing else: no lines, no timing, no events. `Story.md` §2 asks for two panels on the left: objectives with one goal at a time, ticked and fading when met, with a hint after a delay; and comms with the Steward's lines, each on screen long enough to read, then fading, the last four kept. §4 also has lines for things that are not steps: the shield going down, the Frigate coming back, a Miner lost, a drone first sensed, a Miner first selected. §5 says a goal already met when it comes up has its lines cut to the last.

The HUD ([`HUD.md`](../HUD.md), [ADR-021](ADR-021-hud-and-directwrite-text.md)) was display-only apart from the Miners panel's rows, and laid every text out on one line.

## Decision

**1. The text is a C++ table, `GameApp/StoryText.cpp`, and nothing else holds a word of the story.** It has each step's chapter, goal, hint, the lines when the step comes up and when its goal is met, SendMiner's goal and hint before a Miner is selected, and the Steward's lines for events (`StewardCue`). It is `constexpr` data with no logic beside it, so editing a line is editing a string and rebuilding. A data file read at run time was the alternative §7 named. It would let the owner change a line without a build, but it brings a file format, a parser, a deployment step, and a failure mode at start-up (a missing or malformed file), for text that changes rarely and ships with the executable anyway. The table also lets a test check every line is ASCII the fonts hold and of a readable length. If the lines are ever translated or edited by someone who doesn't build, the table becomes the file's schema, and this decision is revisited.

**2. A client-side `StoryTeller` works out what the panels show; the server says only the step.** `GameApp/StoryTeller` is plain state with no drawing and no clock of its own: it is told the step whenever the client hears one (`Hear`), and the events the scene sees (`NoteShieldsDown`, `NoteFrigateBack`, `NoteMinerLost`, `NoteDroneSensed`, `NoteMinerSelection`), each with the client tick. `Panels(tick)` answers what is on screen at that tick. That keeps the server's protocol at one byte and keeps every presentation rule testable without a renderer. The rules:

- **The first step heard** starts the panels. On `Contact` the Steward says its three lines and then the skip offer, and the buttons show once the offer's line is on screen. On any other step it says only that step's last line, because a returning player has heard the rest. On `Done` it says nothing.
- **A step further on** plays the met lines of the step left, the last line of each step passed straight through (§5), then the new step's lines. A `Contact` left by *Skip* plays one line, `StewardCue::Skipped`, instead.
- **The goal just met** stays `GOAL_MET_TICKS` (2 s), shown as met and fading over its last second, then the next goal appears. Its hint appears `HINT_DELAY_TICKS` (8 s) after that, or at once on *Destroy a sentry* when a drone is first sensed.
- **Lines** appear at most one every `COMMS_REVEAL_TICKS` (2 s), so a burst can be read. Each stays `COMMS_BASE_TICKS` (3 s) plus `COMMS_TICKS_PER_WORD` (0.4 s) a word, then fades over `COMMS_FADE_TICKS` (1 s). The panel holds the last `COMMS_LINES_SHOWN` (4). The offer's line does not fade while its buttons show.
- **Events** speak only where §4 puts them: the shield going down once, and the Frigate's return, during the tutorial only; a Miner lost at any time; the first drone only while the goal is to destroy one; the first Miner selected only on `SendMiner`. On `SendMiner` the goal follows the selection: *Select a Miner* until one is, met when one is, and back if every Miner is let go.
- **The skip offer** is answered once: `Choose` returns the request only while the buttons show. Flying off before answering is going on (ADR-035), and the buttons go as soon as the server's step moves past `Contact`.

**3. The scene reads the events off the snapshots it already applies.** In `FlightScene::ApplySnapshot`: the own ship's shield from above zero to zero, on the same ship; a new own ship after one before it (the first arrival is not a return); a Miners-panel row turning `Destroyed`; any sensed ship of `ENEMY_FACTION`. The selection is read each frame in `Render`. None of this reaches the server.

**4. The panels are HUD panels like the others.** `Hud::BuildStoryPanels` draws them from a `StoryPanels` in `HudFrame`. The objectives panel hangs `HUD_MARGIN_ART_PIXELS` under the top bar's left end and the comms panel under it, both 180 art pixels wide and as tall as their text, on the same `Panel` nine-slice. The chapter is in the heading font; goal, hint and lines in the body font. A goal is bright, a met goal green (#55ff55), a hint muted, a line soft. **A met goal is shown by colour, not a tick**: the fonts hold printable ASCII and ± only ([ADR-021](ADR-021-hud-and-directwrite-text.md)). Fading multiplies the text's alpha, which the overlay shader already applies to every texel. The skip offer's two buttons are the `Well` nine-slice with a centred label, *Skip* and *Go on*.

**5. Story text wraps.** HUD.md lays text out on one line; Steward lines run past what one line of the panel holds. `WrapWords` breaks a line at spaces to the panel's inner width, measured by the body font, and gives a word wider than the width a line of its own rather than cutting it. Each Steward line starts `STORY_PARAGRAPH_GAP_ART` below the one before, so a wrapped line reads as one.

**6. The HUD takes the buttons' clicks.** The panels join `Hud::HitTest`, so a click on them never reaches the world. `Hud::StoryChoiceAt` names the button under the cursor. `FlightScene::HudClaimsClick` hands it to the teller and keeps the request, and `Main.cpp` takes it with `FlightScene::TakeStoryRequest` after the clicks and sends it with `FlightClient::SendStoryRequest`.

## What it forecloses

Changing a line needs a build. The server cannot script the Steward: what is said, and when, is decided on the client from the step and from what the client saw, so two clients of one player would agree on the step but could disagree on which event lines played. A line the client said cannot be said again by reconnecting, except a returning player's last line. The panels' layout is fixed in art pixels: a much longer goal or hint wraps, but the panels are not resizable or movable.

## Verified

`StoryTellerTests` (11) and the new `HudLayoutTests` case for the panels, run on Linux with clang against stub Windows headers, with the rest of `HudTests`: 37 pass. The scene and `Main.cpp` are checked by the Windows build in CI. The panels have not been run and looked at on the owner's machine.
