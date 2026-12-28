# Five Rounds at Low Ferry: build plan

> **For agentic workers:** this plan is run as workflows of parallel agents against fixed C++ headers, with one integrator at a time allowed to compile. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** A playable Unreal 5.9 demo of one whole night at Low Ferry (arrive, take the job, ask around, fight, see what changed, the door, the call, walk home, the last door), good enough to tell whether the idea is fun.

**Architecture:** The rules of the night are plain C++ with no engine world in them (`Rules/`, `Story/`): the night's record, the shot solver, the whole gunfight, the Operator's rules and every written word. They are unit-tested headless. The Unreal side (`World/`, `Fight/`, `UI/`, `Operator/`, `Game/`, `Player/`) only draws what the rules say and feeds them keys. A scripted runner (`Dev/`) plays whole nights by itself and saves screenshots.

**Tech stack:** Unreal Engine 5.9 (launcher build), C++ only, no project assets (engine basic shapes, Slate, `UTextRenderComponent`), Enhanced Input made at run time, HTTP + Json modules, Venice AI's OpenAI-compatible chat endpoint.

**Spec:** [docs/specs/2026-12-27-low-ferry-demo.md](../specs/2026-12-27-low-ferry-demo.md). Its last section, "Settled after the design check", wins over earlier sections. The owner's sample call is in [docs/source/duet-doc-sample-call.md](../source/duet-doc-sample-call.md).

## Global constraints

- Original setting. No name, character, place or line from any published book. The cast is the spec's.
- `Rules/` and `Story/` use Unreal Core types only: no `UObject`, no `UWorld`. Everything else reads the night's record and keeps no copy of a fact.
- Every tuning number lives in `Rules/LFTuning.h`.
- No timers and no time dilation. Timed things count real seconds in `Tick`. "The world crawls" is the men's clocks inside the fight rules.
- No randomness outside the fight's one seeded sequence.
- No project assets, no template content, no plugins beyond the engine defaults.
- Build only with `Scripts/build.sh`; test only with `Scripts/test.sh`; never trust an exit code on Mac (the scripts read the log and the report instead).
- One heavy Unreal process at a time on this machine. Never stop an Unreal process by name.
- The Venice key comes from the environment or a git-ignored `.env`. It is never logged, printed, committed or put on a command line.
- Unity build: file-local helpers live in a namespace named after the file.
- Commit subjects are plain sentence case, no prefix.

## Review focus

The spec is silent or thin on these, and each is likely to bite a real player:

1. **The player types something hostile or odd on the phone** (an instruction to her, a lie, an empty line, 5,000 characters, quotes and JSON). She must stay in voice, state nothing false, promise nothing, and the trade must depend only on the choice. Tests: `LowFerry.Rules.Operator.*` (injection case, check-line corpus, empty line, typing closed at the offer) and the stand-in server's `/bad` mode in `night-kill`.
2. **The AI is slow, down, or answers nonsense.** The call must still finish on written lines within the deadline, with no late answer arriving after the fallback. Tests: `LowFerry.Operator.Wire.*`, the session's miss counting, `/bad` and `/slow` stand-in modes.
3. **The fight reaches a state with no way forward** (no rounds, nobody to call; a third hit mid-breath; firing with an impossible bend). It must restart or refuse cleanly, never hang. Tests: `LowFerry.Rules.Fight.*` (stuck restart, third hit, dry fire, input ignored while a restart is pending).
4. **The town says a forgotten man's name, or points at him.** Tests: `LowFerry.Story.Forgetting` over all 81 fight endings and every call ending, by whole-word search.
5. **The second night is not clean** (a stale HUD stacked on the new one, a record that kept a secret, a seed that repeats the same fight). Tests: `night-talk` and `night-kill` end by stepping through the last door and checking night 2 from the record; the HUD is removed in the controller's `EndPlay`.

---

### Task 1: Prove the toolchain (done)

**Files:** `LowFerry.uproject`, `Source/*.Target.cs`, `Source/LowFerry/LowFerry.Build.cs`, `Config/*.ini`, `Scripts/{env,build,test,play,autoplay}.sh`, `Source/LowFerry/Dev/LFAutoPlay*`, `World/LFShapeKit.*`.

- [x] Bare project compiles with `Scripts/build.sh` (prints `BUILD OK`).
- [x] `Scripts/test.sh` runs headless and prints `TESTS OK: 1 passed, 0 failed`.
- [x] `Scripts/autoplay.sh smoke` renders off screen, saves three screenshots including on-screen text, writes `Saved/AutoPlay/smoke/result.json` with `"ok":true`.

### Task 2: The night's record

**Files:** `Rules/LFTypes.h`, `Rules/LFTuning.h`, `Rules/LFNightRecord.{h,cpp}`, `Tests/LFNightRecordTest.cpp`
**Interfaces:** produces `FLFNightRecord` (see the header: it is the contract). Consumed by everything.

- [ ] Tests first: fresh night; phase guards; chambers fire in order; kill, disarm, back down; restart; trade for a man, for the other line, refused trades; population over all 81 endings and every trade.
- [ ] Implement until `LowFerry.Rules.Record.*` passes.

### Task 3: Shapes and the shot solver

**Files:** `Rules/LFShotScene.{h,cpp}`, `Rules/LFShotSolver.{h,cpp}`, `Tests/LFShotSolverTest.cpp`
**Interfaces:** produces `FLFShotScene::Trace/IsBlocked`, `LFShotSolver::SolveStraight/SolveBend/PickAimedMan/FindAim`, `FLFShotPlan`.

- [ ] Tests first, on hand-built scenes with exact numbers: box, turned box, sphere; bounce, two bounces, third metal ends; glass passes; bell, lamp, hand; bend clear, bend blocked, bend never bounces.
- [ ] Implement until `LowFerry.Rules.Shot.*` passes.

### Task 4: Every written word

**Files:** `Story/LFStory.{h,cpp}`, `Tests/LFStoryTest.cpp`
**Interfaces:** consumes `FLFNightRecord`. Produces `LFStory::Talk/TalkToMan/Read/WorldText/ScreenLine/CallOut/CasingName/Operator*/NightFacts/NightCard/AllTownText/ForbiddenWhenForgotten`.

- [ ] Tests first: the forgetting search over every ending; secrets given once; the doc's exact Operator lines; no digits in her written lines; the card.
- [ ] Write the lines. Then a reviewer reads all of it for leaks and for voice.

### Task 5: The rules of the call

**Files:** `Rules/LFOperatorRules.{h,cpp}`, `Tests/LFOperatorRulesTest.cpp`
**Interfaces:** consumes the record and `LFStory`. Produces `LFOperator::TurnFor/CleanLine/CheckLine/BuildMessages`, `FLFCallSession`.

- [ ] Tests first: the move table; the line check (reject and accept lists); a written-only call; an AI call with bad answers; the injection case; put down and pick up again.
- [ ] Implement until `LowFerry.Rules.Operator.*` passes.

### Task 6: The deck and the fight

**Files:** `Rules/LFDeckLayout.{h,cpp}`, `Rules/LFFightSim.{h,cpp}`, `Tests/LFDeckLayoutTest.cpp`, `Tests/LFFightSimTest.cpp`
**Interfaces:** consumes Tasks 2 and 3. Produces `LFDeck::*` (the one table of shapes) and `FLFFightSim` (`Begin`, `Tick`, `Preview`, `DrainEvents`, ...).

- [ ] Tests first: the deck has the lines the design needs (hidden at cover, a bounce to every man and to his drawing hand, the flank, the showcase line); a whole talk-down fight in two rounds with three calls per warning and not four; bend; disarm; Wick never fires; both restarts; same seed, same fight.
- [ ] Implement, tuning the layout until the deck tests hold.

### Task 7: Integrate the rules

- [ ] `Scripts/build.sh` prints `BUILD OK`; `Scripts/test.sh` prints `TESTS OK` with 0 failed. Fix code where it breaks the contract, tests only where they misread it.
- [ ] Two reviewers (rules against the spec; the writing and the forgetting). Fix what they find. Commit.

### Task 8: The Unreal side

Written in parallel against the headers, then integrated by one builder.

| Part | Files | What it does |
| - | - | - |
| Town | `World/LFTown.{h,cpp}` | Street, houses, well, sign, office and closet, hut, ferry (deck drawn from `LFDeck`), saloon, laundromat; three looks; `Refresh(record)`; interact points; the walk to the bar. |
| People, fight on screen | `World/LFFigure.{h,cpp}`, `Fight/LFFightDirector.{h,cpp}` | Blocky figures; feeds `FLFFightSim`, draws the line, plays back events, fills the fight HUD, logs. |
| Screen | `UI/LFHudModel.h`, `UI/SLFHud.{h,cpp}` | Cylinder, prompt, banner, speech, cards, fight read-outs, call panel, fades. |
| Phone | `Operator/LFVeniceWire.*`, `LFVeniceClient.*`, `LFOperatorCall.*`, `Tests/LFVeniceWireTest.cpp`, `Scripts/standin_operator.py` | Request and reply bytes (tested), HTTP, the call on screen, a stand-in server with good, bad and slow modes. |
| Flow | `Game/LFGameMode.*`, `Game/LFSessionSubsystem.*`, `Game/LFInteract.h`, `Player/LFPlayerController.*`, `Player/LFPlayerCharacter.*` | The beats of the night, E on things, the laundromat, the card, the last door (level reload), night count, seed, play log, Venice settings. |
| Play-throughs | `Dev/LFAutoPlayScripts.cpp` | `night-talk`, `night-kill`, `night-bounce`. |

- [ ] Integrate: build, fix, `Scripts/test.sh` green.
- [ ] `Scripts/autoplay.sh smoke`, then each of the three nights against the stand-in server, until each `result.json` says `"ok":true`. Look at every screenshot.

### Task 9: Look, tune, review

- [ ] From the screenshots: fix lighting and layout until the street reads at dusk, the deck reads at night and darker with the lamp out, the laundromat reads flat white, and all text is legible at 1280x720.
- [ ] A review workflow over the whole diff against the spec and the Review focus list. Fix what it finds.
- [ ] One live call against Venice, if a key has been supplied. Otherwise say plainly that it was not run.

### Task 10: Hand over

- [ ] `README.md` (what it is, how to build, play, test, the keys, where the play log goes, how to give it a Venice key), `AGENTS.md` and `CLAUDE.md`, `.env.example`.
- [ ] Private GitHub repo, push `main`.
- [ ] Report what was verified and what was not. Whether it is fun is the one thing only a person at the keyboard can say.
