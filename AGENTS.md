# Working on Low Ferry

A small Unreal Engine 5.9 demo: one night in a stranded ferry town, five rounds, and a town that forgets whoever you kill. C++ gameplay with a rigged hero and revolver in `Content/Gunslinger` and a dressed deck in `Content/Ferry`. The design is [docs/specs/2026-12-27-low-ferry-demo.md](docs/specs/2026-12-27-low-ferry-demo.md); its last section, "Settled after the design check", wins over earlier ones.

## Commands

Run these from the project root. They need Unreal 5.9 at `/Users/Shared/Epic Games/UE_5.9` (or set `UE_ROOT`).

| To | Run | It prints |
| - | - | - |
| Build | `Scripts/build.sh` | `BUILD OK` or the first errors |
| Run the unit tests (no window) | `Scripts/test.sh` | `TESTS OK: N passed, 0 failed` or the failures |
| Let the game play a whole night by itself | `Scripts/autoplay.sh night-talk` (also `family -Seed=2`, `traversal -Seed=2`, `ferry`, `bell -Seed=2`, `animation`, `haldane`, `deck`, `night-kill`, `night-bounce`, `night-shot`, `keys`, `showdown`, `smoke`) | `{"ok":true,...}` and the screenshots it saved in `Saved/AutoPlay/<script>/` |
| Play it yourself | `Scripts/play.sh` (builds first if the source is newer than the compiled game) | a game window |
| Play the real-time showdown (two guns, Ka-Focus) | `Scripts/play.sh -LFShowdown` | a game window |
| Check the live Operator (the owner runs this, with his key) | `Scripts/check_operator.sh` | `OPERATOR OK` or `OPERATOR FAILED` with the status and Venice's error |

Read the printed verdict, not the exit code: on Mac, Unreal exits 0 whatever happened.

## Where things live

| Folder | What is in it | May it touch the game world? |
| - | - | - |
| `Source/LowFerry/Rules` | The night's record, the shot solver, the deck as a table of shapes, the whole gunfight, the rules of the phone call | No. Unreal Core types only. |
| `Source/LowFerry/Story` | Every written word, as functions of the night's record | No. |
| `Source/LowFerry/World` | Town, ferry set and deck audio. `LFDeckLayout` supplies the collision shapes | Yes |
| `Source/LowFerry/Fight` | Puts the fight rules on screen | Yes |
| `Source/LowFerry/UI` | The screen, in Slate | Yes |
| `Source/LowFerry/Operator` | Venice AI over HTTP, and the call on screen | Yes |
| `Source/LowFerry/Game`, `Player` | The beats of the night, the controller, Haldane | Yes |
| `Source/LowFerry/Dev` | The runner that plays the game by itself | Yes |
| `Source/LowFerry/Tests` | Unit tests for `Rules`, `Story`, ferry impact timing and the Venice bytes | No |

## Rules of the house

- **One record.** `FLFNightRecord` is the only place a fact about the night lives. Everything else reads it. If the town and the phone could ever disagree, that is a bug in this rule, not in the town.
- **Rules own the facts; the AI only speaks from them.** The Operator's move is checked, her line is checked, and nothing she or the player says can bring anyone back. Only a cartridge does.
- **The town never names a forgotten man.** `LowFerry.Story.Forgetting` searches every line for every ending. Keep it passing when you touch any text.
- **Original setting.** No name, place or line from any published book.
- **Numbers live in `Rules/LFTuning.h`,** and the showdown's in `Rules/LFShowdownTuning.h`. Nowhere else.
- **No timers.** Count seconds in `Tick`. The old fight's slow-motion is the men's clocks inside `FLFFightSim`. The showdown (`-LFShowdown`) slows the whole world with global time dilation instead: aiming, cameras, guns and the screen must read `DeltaRealTimeSeconds`, and the men and the deck the ordinary `DeltaSeconds`. See [docs/specs/2026-12-29-showdown.md](docs/specs/2026-12-29-showdown.md).
- **Project assets.** Milestone 2 adds Haldane, his motions and his revolver. Milestone 3 adds the [ferry, surroundings and deck audio](SourceArt/Ferry/README.md). Milestone 4A adds the [family at the bar](SourceArt/Family/README.md), [traversal](SourceArt/Motion/README.md) and the saloon props. Use `-LFBlockout` for the original set and grey townspeople. Keep the rest in engine basic shapes, Slate and world text. Further changes are a decision for the owner.
- **The Venice key** comes from the environment or `.env`. Never log it, print it, commit it or put it on a command line. It is sent only over https, or to the stand-in on this machine.

## Traps on this Mac

- Build with the script. It passes `-NoHotReload` (another Unreal editor is often open; without the flag the game loads a stale module) and throttles the compile.
- Never stop Unreal with `pkill` or `killall`: the owner's own editor may be running. Stop only a process you started, by its id.
- One heavy Unreal process at a time. The machine has 18 GB.
- The build merges `.cpp` files, so two files' private helpers can collide. Put file-local helpers in a namespace named after the file.
- The game starts on the engine's own empty map, `/Engine/Maps/Entry`. Never save that map from the editor.
- Logs go where `-abslog` says (the scripts put them in `Saved/Logs`), not where Unreal's documentation says.
- A scripted run talks to a stand-in Operator that `autoplay.sh` starts on port 8765 and stops again. `LF_OPERATOR` picks its behaviour (`good`, `bad`, `fault/1` to `fault/6`, `slow`), or `none` for no key, or `live` for Venice.

## Writing

Commit subjects are plain sentence case with no prefix. Comments say what a thing is for. Specs go in `docs/specs/YYYY-MM-DD-name.md`.
