# Five Rounds at Low Ferry

A small Unreal Engine 5.9 demo. You are Haldane, a gunslinger who walks into a ferry town stranded on a dry lakebed. Four men are robbing it. You have five rounds, and the town forgets whoever you kill.

One night takes about fifteen minutes: arrive, take the job, ask around, fight on the ferry's deck, see what the town remembers, answer a phone that should not be there, walk home. A last door starts the night again so you can try it another way.

The setting, the names and every line are original. The design is in [docs/specs/2026-12-27-low-ferry-demo.md](docs/specs/2026-12-27-low-ferry-demo.md).

## What you need

- A Mac with Unreal Engine 5.9 installed from the Epic launcher (the scripts look in `/Users/Shared/Epic Games/UE_5.9`; set `UE_ROOT` if yours is elsewhere) and Xcode.
- Nothing else. The game has no art assets: the town is built from engine shapes when the level loads.

## Build and play

```bash
Scripts/play.sh
```

Opens the game in a window. If the game has not been compiled yet, or the source has changed since, it builds first (a few minutes on a fresh clone) and only starts once the build prints `BUILD OK`.

To build without playing:

```bash
Scripts/build.sh
```

## Keys

| Key | What it does |
| - | - |
| W A S D, mouse | Walk and look |
| E | Talk, read, open |
| V | Switch between third person and first person |
| Enter or Space | Next line |
| 1 to 4 | Pick a choice |
| Esc or P | Pause. Esc closes the pause card again. Neither does anything while someone is speaking. |

On the deck, once the fight starts:

| Key | What it does |
| - | - |
| Hold Right Mouse or Q | Stand still and hold your breath. The world crawls and you see where the round will go. You get six seconds. |
| Left Mouse or Space | Fire along the line you see |
| Hold Shift | Bend the round around cover, if you know the man's secret |
| F | Call out a man who is rattled and whose secret you know. He may walk away. |

Everything in the fight can be done from the keyboard (Q and Space), so a trackpad is enough.

On the phone: type and press Enter. Esc puts it down, and it rings again a few seconds later. Once the call is decided, her last line stays up until you press Esc.

## The Operator

The voice on the phone is written by an AI model through [Venice AI](https://venice.ai). The game decides what she is allowed to do each turn and checks every line she says; she cannot bring anyone back by being talked into it.

To hear her live, copy `.env.example` to `.env` and put your Venice key in it, or set `VENICE_API_KEY` in your environment. Without a key the call still works, on written lines. The key is only ever sent over https (or to a stand-in on this machine); any other `VENICE_BASE_URL` is refused and the call runs on written lines.

Before judging her, check that the key, the endpoint and the model work:

```bash
Scripts/check_operator.sh
```

It sends one small request shaped like the game's and prints `OPERATOR OK`, or `OPERATOR FAILED` with the HTTP status and what Venice said. It never prints the key.

When an answer cannot be used (the request was refused, came late, or the line failed the game's check), that turn falls back to a written line, and after two such turns the rest of the call is written. Where to see which one you heard:

- The call panel's heading says `AI` or `written`.
- The night card at the ticket hut says how many of her lines were her own words.
- In the play log, each `call_turn` has `from_ai`, and `turned_down` with the reason when an answer was not used; `call_end` has `ai_lines`.
- `Saved/Logs/game.log` has a warning line starting `Operator:` for every request that got no usable answer, with the HTTP status and Venice's error message, and one more if a whole call ended with none of her answers used.

## Check that it works

```bash
Scripts/test.sh
```

Runs the unit tests with no window and prints `TESTS OK: N passed, 0 failed`.

```bash
Scripts/autoplay.sh night-talk
```

Lets the game play a whole night by itself, off screen, and saves screenshots and a verdict in `Saved/AutoPlay/night-talk/`. There are three whole nights and two shorter scripts:

| Script | The night it plays |
| - | - |
| `night-talk` | Learns every secret, kills nobody, trades a round for the other line |
| `night-kill` | Kills Teague with a bent round, sees him forgotten, buys him back |
| `night-bounce` | Skips the town, wins on bounces alone, lets the phone ring once, then answers and keeps the rounds |
| `night-shot` | Stands in the open and is shot three times, then empties the gun: both ways the fight starts over |
| `keys` | Presses the real keys and moves the real mouse: walking, looking, V, P and Escape, E, Enter, Space, Right Mouse, Q, Left Mouse, Shift and F |

These runs talk to a stand-in for the Operator (`Scripts/standin_operator.py`), so they cost nothing and repeat exactly. `LF_OPERATOR` picks another: `bad` (a stand-in that misbehaves; the default for `night-kill`), `fault/1` to `fault/6` (one chosen fault every time), `slow` (never answers in time), `none` (no key at all, written lines only) or `live` (the real one, with your key). The script stops with `AUTOPLAY FAILED` if the stand-in cannot start.

A scripted run calls the game's code directly and presses no real keys. The one exception is `keys`, which hands real key and mouse events to the game to prove the bindings; leave the keyboard and mouse alone while it runs with `LF_VISIBLE=1`. It does not type on the phone.

## The play log

Every night you play is written to `Saved/PlayLog/<date-time>.jsonl`, one event per line: each breath, each shot and what it touched, each call, the whole phone conversation, and a summary of the night. It is there so two play-throughs can be compared. Scripted runs and test runs write theirs to `Saved/PlayLog/auto/`, out of the way.

## Known limits

- The people and the town are blocky placeholder figures made of engine shapes. There is no art.
- There is no sound at all: no gunshots, no bell, no ringing phone. Everything is told on screen.
- The live Operator has not been exercised. Every recorded night used the stand-in or the written lines, and no request has yet been sent to Venice. Treat her as unproven until `Scripts/check_operator.sh` prints `OPERATOR OK` with your key.
- Only the `keys` script presses real keys, and it stops in the fight. Typing on the phone is proven only by playing.

## How it is put together

The rules of the night are plain C++ with no game world in them, under `Source/LowFerry/Rules` and `Source/LowFerry/Story`: the record of the night, where a round goes, the whole gunfight, what the Operator may say, and every written word. They are unit-tested. Everything else only draws what the rules say. [AGENTS.md](AGENTS.md) has the map and the house rules.
