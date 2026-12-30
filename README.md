# Five Rounds at Low Ferry

A small Unreal Engine 5.9 demo. You are Haldane, a gunslinger who walks into a ferry town stranded on a dry lakebed. Four men are robbing it. You have five rounds, and the town forgets whoever you kill.

One night takes about fifteen minutes: arrive, take the job, ask around, fight on the ferry's deck, see what the town remembers, answer a phone that should not be there, walk home. A last door starts the night again so you can try it another way.

The setting, the names and every line are original. The design is in [docs/specs/2026-12-27-low-ferry-demo.md](docs/specs/2026-12-27-low-ferry-demo.md).

## What you need

- A Mac with Unreal Engine 5.9 installed from the Epic launcher (the scripts look in `/Users/Shared/Epic Games/UE_5.9`; set `UE_ROOT` if yours is elsewhere) and Xcode.
- Haldane, his revolver and the motion data live in `Content/Gunslinger`. The ferry, town, laundromat and environmental sounds live in `Content/Ferry`. Bray, Nat, Teague, Ines, Wick, Tobiah, Jubal, Hester, Odell and both versions of each family photograph live in `Content/Family`. Missing character art falls back to grey figures. Missing ferry meshes restore the original deck.

## Build and play

```bash
Scripts/play.sh
```

Opens the game in a window. If the game has not been compiled yet, or the source has changed since, it builds first (a few minutes on a fresh clone) and only starts once the build prints `BUILD OK`.

For [the street and the last door](docs/specs/2026-12-30-14-the-last-door.md), start a regular night on the lakebed. Walk past the skiff and check the supper window, the ticket booth and the population sign with **E**. The wheelwright, feed store and dry goods shop are open to explore. For a shorter look after dark use `Scripts/play.sh -LFCast -LFOffice -Seed=2`. Enter the supplies closet in the telegraph office to visit the laundromat. In this rehearsal everyone survived and the phone is quiet.

For a quick look at the ferry use `Scripts/play.sh -LFLanding -Seed=2`. Walk up the gangway and through the saloon doors at dusk. To jump to the fight, use `Scripts/play.sh -LFDeck -Seed=2`. Append `-LFBlockout` for the original town, deck and lighting or `-nosound` for a quiet run. The [deck playtest](docs/specs/2026-12-28-07-ferry-deck.md) covers shot reactions, performance, comparisons and the [Blender sources](SourceArt/Ferry/README.md).

For a close look at [Haldane](SourceArt/Haldane/README.md), run `Scripts/play.sh -LFPortrait -LFLanding -Seed=2`. Move the mouse sideways to orbit and up or down to zoom. Press **E** to return to the shoulder camera and start the first night with all five rounds. The updated face is also in regular play.

For [the performance rehearsal](docs/specs/2026-12-30-13-the-look-back.md), run `Scripts/play.sh -LFPerformances -LFPike -Seed=2`. **1** spares the visitor, **2** brings him back and **3** leaves the town with no memory of him. **4** switches between the Pike window and the telegraph office. Press the same number to replay. Use **E** for a close-up with the current speaker, or walk away to explore. The [face rigs](SourceArt/Performance/README.md) also run during an ordinary night.

For [the nine faces](docs/specs/2026-12-29-12-the-nine-faces.md), run `Scripts/play.sh -LFCast -LFLanding -Seed=2`. This starts the first night on the walk home with all four men spared. Use **E** in the saloon, at the well, in the office and at the Pike house to see all nine dialogue close-ups. Leave off `-LFCast` for the regular story.

For [the family playtest](docs/specs/2026-12-28-08-the-family-at-the-bar.md), start at the landing. Walk to the low EXPRESS crate in the middle of the deck. Face its long side and press **X** to vault. Step inside and use **E** at the framed photograph, the open log, Nat and Bray. Come back after the fight and see what changed before you answer the phone.

For [the telegraph office](docs/specs/2026-12-28-09-the-wire.md), run `Scripts/play.sh -LFOffice -Seed=2`. This starts you across the street with the job still open. Listen for Ines at the key. Use **E** at the board on the right and try the supplies closet around the left end of the counter. Take Bray's job, then come back and ask Ines about the wire.

For [the public well](docs/specs/2026-12-29-10-the-well.md), run `Scripts/play.sh -LFWell -Seed=2`. Look at the padlock, inspect the buckets separately and listen. Speak to Tobiah after taking the job. Come back before answering the phone. With two people in reach, turn toward the one you want to talk to.

For [the two lamps](docs/specs/2026-12-29-11-the-two-lamps.md), run `Scripts/play.sh -LFPike -Seed=2`. Watch the window from the road, go inside on the right and inspect the photograph. Linger for a moment after closing it. Ask Hester about the railroad once you have taken the job. On the way back from the ferry, face the window and watch before you talk.

For a short character playtest, start `Scripts/play.sh -LFDeck` in third person. Let him draw and settle behind the crate. Hold Q to rise, fire at the lamp, then aim at a listening man on the next breath and press F. Watch the muzzle lift on a shot and drop when he speaks. V switches cameras. The hero and gun are hidden in first person.

For the original block figure use `Scripts/play.sh -LFGrey`. Both versions use the same input, collision and combat rules. See the [character integration notes](docs/specs/2026-12-28-05-haldane-playtest.md) for the asset sources, motion setup and checks.

To build without playing:

```bash
Scripts/build.sh
```

## Combat playtest

Run `Scripts/play.sh -LFDeck` to start on the ferry with the job taken, all four secrets known and five rounds. The rest of the night plays normally. Crossing the last door in this mode starts another rehearsal. Run `Scripts/play.sh` for the full walk into town.

Press **P** or **Esc** and click a setting. Changes last for this session, including subsequent nights. Set the preset, ricochet assist and warning length before the fight. Stillness input and breath extension can also change during a fight.

| Shortcut | Setting | Default |
| - | - | - |
| F6 | Trial or Classic timing and opening | Trial |
| F7 | Hold or toggle Stillness | Hold |
| F8 | Extend a breath to 12 seconds | Off |
| F9 | Assist nearby ricochets in Trial | On |
| F10 | Warning length in Trial, 9 or 15 seconds | 15 seconds |

For comparisons at launch, add `-LFClassic`, `-LFNoAssist`, `-LFShortWarning`, `-LFOriginalOpening`, `-LFToggle` or `-LFExtended`. Classic restores the original unassisted fight with the six-second breath and simultaneous opening. The accessibility settings still apply. The improved HUD remains visible in both presets.

Trial slows enemy clocks to 2%. Letting go or moving costs 0.3 seconds to recover. Firing costs 1.5 seconds. Calling or running out of breath costs 2.5 seconds. The original 7° cone for a call or a bend widens to 12°. After three successful calls on one warning, the remaining man steadies. A disarm leaves all three calls available. The bell and chain reflect, the lamp breaks and the winch trips once. Both warning props on a single shot count as one warning.

### Compare Haldane's revolver animations

Haldane now uses **B (Cosindra + Rokoko)** by default. Add `-LFAnim=A` to start with the original performance.

Run `Scripts/play.sh -LFDeck -LFCompare -Seed=2` and stay in third person. **T** switches takes during play. **R** restarts the encounter with the selected take, the same seed and a fresh cylinder. These shortcuts only apply to the comparison rehearsal.

See [the animation comparison](docs/specs/2026-12-28-06-animation-comparison.md) for the movements to watch, source files and repeatable checks.

### Two things to try on deck

- As Teague draws, go still and look for the glint on the inner end of the winch by the gangway. Slide the reticle until the readout shows a disarm. If he stops drawing, move your aim again. The lost selection cannot spend a round.
- Shoot the lamp. Watch for the white listening marks. Take another breath, aim at a man whose secret you know and compare the dashed bend with the call prompt. The solid line is the shot. A bend is always lethal. F spends the breath and keeps the round. If your target changes just as you press F or fire, check the new line and press again.

## Keys

| Key | What it does |
| - | - |
| W A S D, mouse | Move and look. A new game starts at a walk. |
| Ctrl | Toggle between walk and jog |
| Hold Left Shift | Sprint. Release to return to the chosen pace. Right Shift works too. |
| C | Crouch or stand. You can move while crouched. Sprinting stands you up. |
| X | Jump. Face a nearby low load squarely to vault if the other side is clear. Space also works while exploring. |
| E | Talk, read, open |
| V | Switch between third person and first person |
| Enter or Space | Next line |
| 1 to 4 | Pick a choice |
| Esc or P | Pause. Esc closes the pause card again. Neither does anything while someone is speaking. |

During the fight Haldane crouches when you stop close to cargo and face it. **C** overrides this while you stay there. Hold your breath to rise over it and let go to tuck back in. **X** still jumps or vaults between breaths.

| Key | What it does |
| - | - |
| Hold Right Mouse or Q | Stop moving and hold your breath. The world crawls and you see where the round will go. Trial gives you ten seconds. In toggle mode, tap once to enter and again to cancel. |
| Left Mouse or Space | Fire along the line you see |
| Hold Shift | In Stillness, bend the round around cover if you know the man's secret. After running, release Shift and press it again to bend. |
| F | Call out a man who is rattled and whose secret you know. A call to a steady man uses the breath without changing his mind. |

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

Lets the game play a whole night by itself, off screen, and saves screenshots and a verdict in `Saved/AutoPlay/night-talk/`. The available checks include full nights and short rehearsals.

| Script | The night it plays |
| - | - |
| `street -Seed=2` | Walks through all three shops and plays a full night. Checks for visible prototype meshes at arrival, during the fight, in the laundromat and on return. Use `-LFBlockout` for the control. |
| `street -LFLastWash -Seed=2` | Stages the painted population counts from nine to five and checks all four occupied drums together. |
| `night-talk` | Learns every secret, kills nobody, trades a round for the other line |
| `night-kill` | Kills Teague with a bent round, sees him forgotten, buys him back |
| `night-bounce` | Skips the town, wins on bounces alone, lets the phone ring once, then answers and keeps the rounds |
| `night-shot` | Stands in the open and is shot three times, then empties the gun: both ways the fight starts over |
| `ferry` | Checks both gates, the lamp and the winch from arrival through victory. Saves twenty views. Add `-LFBlockout` for the old set or `-LFProfile` for frame times. |
| `bell -Seed=2` | Waits for Pike at his last cover. Checks the lens, hand cue, one reflection, broken glass, falling gun and four rounds left with no deaths. Add `-LFEyes` for the first-person view. |
| `traversal -Seed=2` | Walks through the door, switches speeds, crouches, jumps, crosses cargo with and without the gun, tests collision on return and rises in both views. |
| `pike -Seed=2` | Checks the lamp, portrait, cap, two homecomings, second drum and last round. Add `-LFPike` for the road start or `-LFOtherLine` for the other trade. |
| `well -Seed=2` | Plays two nights. Checks both speakers, the disarm target, water, lock, fourth drum and the trade. Use `-LFWell` for the short approach. |
| `wire -Seed=2` | Plays two nights. Checks the board, the key, the cupboard, Wick's held shot, the cartridge trade and the way he turns at the counter. Saves matching views before and after each choice. |
| `portrait -Seed=2` | Checks Haldane’s three meshes and 2K face, orbits to both sides with real mouse input and starts the night with E. |
| `cast -Seed=2` | Visits all nine speakers in the same rehearsal. Saves their dialogue views and checks the active maps, 2K face mips and moving head poses. |
| `family -Seed=2` | Checks the seated boy, hands on the bar, both photographs, the ledger, the glass and Teague's drawing hand. Stages the three outcomes. For a continuous playthrough use `night-kill`. |
| `haldane` | Checks the rig and footsteps, one visible gun, both cameras, chamber counts, two warning shots, four surrenders and reholstering. Includes side views with the HUD hidden. |
| `animation` | Checks both source clips, plays five gestures in profile and saves sixteen frames. Use `-LFAnim=A` for the original. |
| `deck -LFCompare` | Fires, switches with T and verifies that R restarts with the same seed and selected take |
| `deck` | Starts a rehearsal, checks the assisted winch disarm in both cameras and fires via Space |
| `smoke` | Checks startup |
| `keys` | Checks settings F6–F10, then presses the real keys and moves the real mouse: walking, running, looking, V, P and Escape, E, Enter, Space, Right Mouse, Q, Left Mouse, Shift and F |

Set `LF_AUDIO=1` before an autoplay command to save the game mix to `mix.wav` in the same output folder. This uses the offline mixer with a 30 fps cap. Leave audio off for frame timing. A new run replaces the previous output for that script.

These runs talk to a stand-in for the Operator (`Scripts/standin_operator.py`), so they cost nothing and repeat exactly. `LF_OPERATOR` picks another: `bad` (a stand-in that misbehaves; the default for `night-kill`), `fault/1` to `fault/6` (one chosen fault every time), `slow` (never answers in time), `none` (no key at all, written lines only) or `live` (the real one, with your key). The script stops with `AUTOPLAY FAILED` if the stand-in cannot start.

The `keys` and `deck` scripts inject key and mouse input. Leave the controls alone while running either with `LF_VISIBLE=1`. Other runs use scripted actions.

## The play log

Every night you play is written to `Saved/PlayLog/<date-time>.jsonl`, one event per line: each breath, each shot and what it touched, each call, the whole phone conversation, and a summary of the night. It is there so two play-throughs can be compared. Scripted runs and test runs write theirs to `Saved/PlayLog/auto/`, out of the way.

A `deck_rehearsal` marks the shortcut. `fight_begin` records settings. `still` includes the number of known listeners, and `breath_end` distinguishes a bend offered from a bend selected, a lost aim from an ordinary release and a manual release on a live lethal preview from expiry or movement. `shot` records the actual contacts and assistance. These facts can suggest what to ask the player. They cannot establish intent.

## Known limits

- The three shop interiors are scenery. They have no vendors or new interactions. The figure in the supper window is an anonymous silhouette. Simple collision shapes remain hidden in the dressed town. Characters move their eyes, blink and raise their brows alongside head turns and body gestures. Dialogue is written. Mouth animation and lip sync are still to come. Vaulting is limited to eligible deck cargo.
- The gangway, deck and saloon have environmental sound. The key clicks while Ines is sending. The well has creaks, drips and running water. The lamp, cap and chair have quiet sounds at the window. The fight has gun, prop and Stillness cues. Dialogue, the phone and the rest of town are still silent. There is no score.
- The live Operator has not been exercised. Every recorded night used the stand-in or the written lines, and no request has yet been sent to Venice. Treat her as unproven until `Scripts/check_operator.sh` prints `OPERATOR OK` with your key.
- The input tests stop in the fight. Typing on the phone is proven only by playing.

## How it is put together

The rules of the night are plain C++ with no game world in them, under `Source/LowFerry/Rules` and `Source/LowFerry/Story`: the record of the night, where a round goes, the whole gunfight, what the Operator may say, and every written word. They are unit-tested. Everything else only draws what the rules say. [AGENTS.md](AGENTS.md) has the map and the house rules.
