# Five Rounds at Low Ferry

A small Unreal Engine 5.9 demo. You are Haldane, a gunslinger who walks into a ferry town stranded on a dry lakebed. Four men are robbing it. You have five rounds, and the town forgets whoever you kill.

One night takes about fifteen minutes: arrive, take the job, ask around, fight on the ferry's deck, see what the town remembers, answer a phone that should not be there, walk home. A last door starts the night again so you can try it another way.

The setting, the names and every line are original. The design is in [docs/specs/2026-12-27-low-ferry-demo.md](docs/specs/2026-12-27-low-ferry-demo.md).

## What you need

- A Mac with Unreal Engine 5.9 installed from the Epic launcher (the scripts look in `/Users/Shared/Epic Games/UE_5.9`; set `UE_ROOT` if yours is elsewhere) and Xcode.
- Nothing else. The game has no art assets: the town is built from engine shapes when the level loads.

## Build and play

```bash
Scripts/build.sh
```

```bash
Scripts/play.sh
```

The first prints `BUILD OK`. The second opens the game in a window.

## Keys

| Key | What it does |
| - | - |
| W A S D, mouse | Walk and look |
| E | Talk, read, open |
| V | Switch between third person and first person |
| Enter or Space | Next line |
| 1 to 4 | Pick a choice |
| Esc or P | Pause |

On the deck, once the fight starts:

| Key | What it does |
| - | - |
| Hold right mouse | Stand still and hold your breath. The world crawls and you see where the round will go. You get six seconds. |
| Left mouse | Fire along the line you see |
| Hold Shift | Bend the round around cover, if you know the man's secret |
| F | Call out a man who is rattled and whose secret you know. He may walk away. |

On the phone: type and press Enter. Esc puts it down.

## The Operator

The voice on the phone is written by an AI model through [Venice AI](https://venice.ai). The game decides what she is allowed to do each turn and checks every line she says; she cannot bring anyone back by being talked into it.

To hear her live, copy `.env.example` to `.env` and put your Venice key in it, or set `VENICE_API_KEY` in your environment. Without a key the call still works, on written lines.

## Check that it works

```bash
Scripts/test.sh
```

Runs the unit tests with no window and prints `TESTS OK: N passed, 0 failed`.

```bash
Scripts/autoplay.sh night-talk
```

Lets the game play a whole night by itself, off screen, and saves screenshots and a verdict in `Saved/AutoPlay/night-talk/`. There are three nights:

| Script | The night it plays |
| - | - |
| `night-talk` | Learns every secret, kills nobody, trades a round for the other line |
| `night-kill` | Kills Teague with a bent round, sees him forgotten, buys him back |
| `night-bounce` | Skips the town, wins on bounces alone, never answers the phone |

These runs talk to a stand-in for the Operator (`Scripts/standin_operator.py`), so they cost nothing and repeat exactly. `LF_OPERATOR=live Scripts/autoplay.sh night-talk` uses the real one.

## The play log

Every night you play is written to `Saved/PlayLog/<date-time>.jsonl`, one event per line: each breath, each shot and what it touched, each call, the whole phone conversation, and a summary of the night. It is there so two play-throughs can be compared.

## How it is put together

The rules of the night are plain C++ with no game world in them, under `Source/LowFerry/Rules` and `Source/LowFerry/Story`: the record of the night, where a round goes, the whole gunfight, what the Operator may say, and every written word. They are unit-tested. Everything else only draws what the rules say. [AGENTS.md](AGENTS.md) has the map and the house rules.
