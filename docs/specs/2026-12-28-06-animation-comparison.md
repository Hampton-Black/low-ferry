# Comparing the revolver performances

28 December 2026 · Milestone 2.5 · Follows [Haldane in the grey box](2026-12-28-05-haldane-playtest.md).

## Play the same moment twice

Run `Scripts/play.sh -LFDeck -LFCompare -Seed=2` to open on B. Add `-LFAnim=A` to open on A. Both open on the ferry with all four secrets known. Stay in third person. First person hides the body and revolver.

Haldane walks by default. Hold either Shift key to run. Release it and press it again in Stillness to bend a shot.

1. Watch Haldane draw without aiming. Tap **T** to switch the take in place. Tap **R** to see that take draw from the start. The small label at upper left names the active take.
2. Hold **Q** to aim at the lamp. Release Q without firing, switch with **T** and raise the gun again. Compare the point where the sights come level with the point where the arm stops moving.
3. Shoot the lamp with **Space** or left mouse. On the next breath, aim at a listening man and press **F**. Compare the recovery after the shot with the way Haldane lowers the gun when he speaks.
4. Switch takes, replay and repeat at your normal speed. If you finish the encounter, watch the barrel find the holster as Haldane lets go.

Which draw would you keep? Does either shot feel late? Does the gun have weight when it stops moving? Which gesture reads most clearly from over the shoulder? Choose separately for the draw, the shot and the call.

**T** blends over 120 ms. It leaves everyone, the cylinder and the breath in their current state. **R** discards that rehearsal and starts a fresh deck with the selected animation, same combat settings and same seed. The seed repeats the opening conditions. Enemies still react to your timing and aim. The extra controls and label require both `-LFDeck` and `-LFCompare`.

## What changes

| Moment | A · Original | B · Cosindra + Rokoko |
| --- | --- | --- |
| Reach and draw | Milestone 2 procedural grip, lift and presentation | [Cosindra Cowboy Quick Draw](https://cosindra.ai/motionsmith/motions/pistol-quick-draw) fitted to the right hip, with the turn removed from the root |
| Lift and ready | Procedural arc into aim | Lower resting gun, captured extension, wrist pitch and shoulder movement |
| Shot | Procedural kick and recovery | [Rokoko free gun animations](https://www.rokoko.com/resources/rokoko-mocap-11-free-gun-animations) for a one-handed recoil, elbow and follow-through |
| Speak | Procedural drop | A Rokoko lowering gesture fitted to the pose at the moment F lands, including a partially raised hand |
| Holster | Original path back to the belt | Reverse of the fitted draw at the slower holster timing |

B is the default for both a full night and deck rehearsals. `-LFAnim=A` selects the original for either. If Cosindra is missing, the label reads “B / Rokoko” and the original lift out of the leather is available. Without Rokoko the switch is disabled. The scripted B test requires both files.

Both takes keep Epic locomotion, the two-bone arm solve, the same grip and revolver, cartridge state, hammer, trigger, thumb and empty check. The shot solver commits to the preview on the input tick even during the draw. A shot can interrupt a gesture. There is no extra fire delay, root motion, or change to the men's clocks. The draw lasts 0.50 s, aim comes up in 0.30 s, recoil lasts 0.25 s and returning to the belt takes 1.20 s.

## Rebuilding the tracks

The runtime samples short curves derived in Blender from the following source files. Keep the original downloads outside the game. Only the small fitted tracks belong under `Content/Gunslinger/Motion`. No Blender or provider connection is used during play.

| Asset | Source selection, zero-based and inclusive |
| --- | --- |
| `Cosindra.lfarm` | `Cosindra_pistol_quick_draw_take1.fbx`, 47 samples at 30 Hz on Manny. Contact at 5, extension at 38. Trim the held ending. |
| `Rokoko.lfarm` | `Pistol_Heavy_mixamo.fbx` 1196–1218 for lift and 535–556 for lowering. `PistolFight_mixamo.fbx` 328–337 for recoil and recovery. Sources at 24 Hz. |

```bash
BLENDER="/Applications/Blender.app/Contents/MacOS/Blender"
"$BLENDER" -b --factory-startup --python-exit-code 1 -P Scripts/arm_motion.py -- --cosindra "$HOME/Downloads/Cosindra_pistol_quick_draw_take1.fbx"
"$BLENDER" -b --factory-startup --python-exit-code 1 -P Scripts/arm_motion.py -- --rokoko "/path/to/Guns"
```

The exporter removes travel, scales to Haldane's upper arm and measures the wrist relative to the shoulder. It stores extension, lateral travel, height, palm pitch, elbow displacement, shoulder yaw, lean and index flex. The pre-grip motion leaves the gun seated. Absolute hand placement, leather clearance and sight direction are fitted in `ULFHaldane`. These are retimed upper-body movements, with no full-body source clips or second prop in the game.

## Repeatable checks

```bash
Scripts/build.sh
Scripts/test.sh
Scripts/autoplay.sh animation -LFAnim=A -Seed=2
Scripts/autoplay.sh animation -Seed=2
Scripts/autoplay.sh deck -LFCompare -LFAnim=A -Seed=2
Scripts/autoplay.sh deck -LFCompare -Seed=2
Scripts/autoplay.sh haldane
Scripts/autoplay.sh keys
```

Copy `Saved/AutoPlay/animation` between runs. Each invocation replaces the previous one. The two takes must give the same ending with two warning shots, three live rounds, four surrenders and nobody dead. For B the verdict must include `animation_b=1` and `cosindra_draw=1`. Sixteen images include a walking reference followed by profile views. The notes give elapsed milliseconds from each gameplay cue and muzzle and elbow heights in millimetres above the feet. Different frames can land a few milliseconds apart.

Add `-LFReel` to the animation run for raw BGRA frames stamped in microseconds since each cue, in place of the profile PNGs. Use `LF_RESX=960 LF_RESY=540` for about 400 MB per take. Events 1–5 are draw, raise, fire, speak and holster. This opt-in recording reads back the viewport. Leave it off for performance measurements.
