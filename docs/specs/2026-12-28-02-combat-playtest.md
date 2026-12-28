# Low Ferry · Can the player use the shot they imagined?

28 December 2026 · Proposed playtest for [The Stillness](2026-12-28-01-the-stillness.md) · Grey box

## Evidence from the first night

One player, one complete night, about 12 minutes 52 seconds. The baseline is the grey box at commit `3282c42`. The figures below come from the 28 December play log. Counts across retries describe the experience of learning the fight. Only the successful attempt determines what happened in town.

| Across all three attempts | Observed |
| --- | --- |
| Secrets learned before the fight | 4 of 4 |
| Attempts | First ran out of options with an empty gun. Second took a third hit. Third cleared the deck. |
| Breaths | 26 total. 12 shots, 6 calls, 5 releases, 3 expiries. |
| Shots | 2 included a reflection. Neither disarmed anyone. No bent round fired. |
| Calls on deck | 6 spoken, 0 surrenders |
| Successful attempt alone | All four dead. No live rounds. Population 9 → 5. No trade. |

After the first lamp shot, all four men lost their nerve. They steadied **0.16 seconds before the next breath**. The gaps after the winch and the later lamp shot were about 0.88 and 1.43 seconds. All three chances had passed by the time the player went still again.

Only three breaths expired. More time to aim may help, but a longer breath alone cannot explain how to follow a warning. Zero bent rounds tells us nothing about whether the player saw a curve, tried to select one or chose against it.

## First change to try

Keep the [settled demo](2026-12-27-low-ferry-demo.md#settled-after-the-design-check) as a comparison. First show the effect of the warning through recovery, including who will listen and when the player can act. Test this at the original timing. Then add assisted metal aiming and the bend preview, one at a time. Compare identical starting positions and enemy states. Record which changes were active.

An earlier idea was a repeatable minute with two men, a bell, a lamp, a winch and five rounds. Reuse the built deck for that exercise if quick retries help. Give the player one secret to compare a lethal bend with a call. Give both secrets for a two-surrender run. Keep the full four-man encounter for every test of the night's economy.

### Try these values separately

| Setting | Current grey box | Trial |
| --- | --- | --- |
| Enemy clocks and tracer while still | 5% | 2% |
| Breath in real time | 6 s | 10 s, then 12 s if needed |
| Recovery after a shot | 2.5 s | 1.5 s |
| Recovery after releasing or moving | 2.5 s | 0.3 s |
| Recovery after a call or expiry | 2.5 s | Keep 2.5 s in the first trial |
| Rattled time on the men's clocks | 9 s | 15 s in a separate run |
| Bend and call half-angle | 7° | 12°, then 15° if targets stay distinct |
| Maximum reflections | 2 | Keep 2 |

These are starting guesses. The aim cone selects a man for speaking or bending. Tune ricochet assistance separately and keep the physical hand target unchanged. Keep values in `Rules/LFTuning.h` and count elapsed seconds in the simulation. No global time dilation or timers. Check that tapping cancel cannot keep the men effectively frozen for an entire fight.

**The opening matters.** All four men initially hide for 4.5 seconds on their clocks. An immediate six-second breath advances them 0.30 seconds. Even twelve seconds at 2% advances them only 0.24 seconds. In a separate trial, let Teague draw early with his hand reachable off the winch and stagger the others. Compare it with the unchanged opening. A longer look at four hidden men may feel worse.

### Decide what a warning buys

Today four surrenders require two separate warnings, leaving three live rounds. Each call ends a breath. At the earliest, four calls need four 2.5-second recoveries, or ten seconds before aiming time. The nine-second window closes first.

A fifteen-second window allows all four calls. Shortening only the post-shot wait puts the earliest fourth call at the nine-second boundary. Shortening every recovery to 1.5 seconds would bring it down to six. Never rely on one frame of timing to protect the choice.

**Recommendation for the next comparison.** Preserve the two-warning route while testing readability. If the longer trial feels better, compare two explicit versions before changing the rule.

- **Time alone.** Allow four calls on one warning. Record how often players reach the phone with four live rounds and how they value the second warning prop.
- **Three calls per warning.** After the third surrender the remaining man visibly steadies. A fresh warning resets the count, even when the men were already rattled. Breaking the lamp and tripping the winch on one round still counts once. This cap would be a new rule.

Keep a clever exception in both versions. The existing fight tests show a winch shot disarming Teague and rattling the other three. Calling those three down already permits a one-round victory without killing anyone. Count disarms separately from surrenders.

Reserve an immediate follow-up call within the warning breath for a later experiment if the cue still fails. It changes the one-action rhythm. Compare it separately from forgiving an attempted call to a steady man, which currently costs a breath.

## How to run the next session

1. Give five new players the same candidate build. Tell them only how to move, interact and find the controls. Let each play a full night uninterrupted. Avoid naming the forgetting, the offer or an ideal ending.
2. Note what each player notices before the phone. After the night, ask “What happened to the town?”, “Was there a shot you decided against?” and “What did you want to do with the last round?” Record their words before explaining anything.
3. On replay, compare the baseline and trial in alternating order. Ask the player to predict the endpoint before firing off metal, show how a learned secret affects aim, then try to send a man away by speaking. Record which tasks needed a hint. Include mouse and trackpad play and both cameras.
4. Separate the spontaneous choices from the directed tasks. A player who can demonstrate a bend and still prefers a straight shot has understood the choice.

| Question | Proposed threshold for the next build |
| --- | --- |
| Can people direct a ricochet? | 4 of 5 predict and deliberately produce a reflected outcome on replay without coaching. |
| Can they use information? | 3 of 5 can show a valid bend and 3 of 5 can secure a surrender without instructions on the sequence. |
| Can they trust the preview? | Zero mismatches of target, contact order or outcome. Zero accidental kills from a lost disarm. |
| Is the original tension intact? | Keep the original tests. At least 3 of 5 consciously hold fire on a clear shot, 3 notice an absence before the phone, and 3 can explain their return choice. No Operator contradictions. Record separately when no trade was possible. |

### Evidence to collect

Extend the existing play log with trial settings, input mode, warning time, first eligible breath, target and readiness when F is pressed, and why a call failed. For each breath distinguish a bend available, selected and fired. Record assisted surface, intended endpoint, lost selection, actual contacts and result. Capture only changes of state.

`breaths_held_with_kill_line` can include expiry, movement or a curve the player never selected. A manual release with a visible lethal endpoint is a candidate for a follow-up question. Only the player can confirm deliberate restraint.

### Regression checks for implementation

- Run `Scripts/test.sh`. Keep `LowFerry.Rules.Fight.FiredLineIsDrawnLine` and `LowFerry.Story.Forgetting` green. Exercise a blocked bend, stale hand, intervening cover, two reflections, both warning props on one round, and the last cartridge.
- Check `TalkThemAllDown` and `RattledFallBack` against each timing preset. In `night-talk`, verify the last man's actual willingness to surrender before the second warning. `CanCall()` alone checks knowledge and aim. Verify the one-disarm, three-call route independently.
- Use `Scripts/autoplay.sh` with `night-talk`, `night-kill`, `night-bounce`, `night-shot`, `keys` and `smoke` in turn. Read each printed verdict. Check first and third person by hand. Scripted aim can prove a route exists. Only human play can tell us whether it feels possible.
- Verify that a third hit resets the fight with learned secrets intact. An empty cylinder still allows a call when a known man is rattled. With no remaining option, the existing restart must still work.
