# Haldane in the grey box

28 December 2026 · Implementation notes for [Haldane and the revolver](2026-12-28-03-haldane-animation.md)

The [Milestone 2.5 comparison](2026-12-28-06-animation-comparison.md) promoted take B to the default. Use `-LFAnim=A` for the original performance described here.

## Try the performance

Walk into town with W. Hold either Shift key to run and release it to walk again. Stop and look over one shoulder. Small turns should leave the boots planted. A larger turn should lift a foot and let the hips catch up.

Run `Scripts/play.sh -LFDeck` for the fight. All four secrets are known. Stay in third person for the draw. Hold Q, sight the lamp, and fire. On the next breath, look at a listening man and press F. The shot kicks upward. When he speaks, Haldane lets his arm fall and keeps his gaze up. Finish the encounter and watch him guide the gun back into the leather. Switch with V during any of those beats. The first-person view deliberately hides his body, hat and weapon.

## What the pawn owns

- The existing capsule, movement, input, game mode and cameras still run the game. The default walk is 165 cm/s, including diagonals. Holding Shift raises the speed to 420 cm/s. A Shift press used to run cannot select a bend until released and pressed again.
- `ULFHaldane` poses a single 89-node mesh. A relaxed idle, two stationary turns and eight directions each of walking and running come from Epic's Game Animation Sample. Each travelling loop has four strides. The distance travelled drives phase. A head and spine layer leads turns. These are sampled clips, with no running sample pawn, motion matching database or hidden mannequin.
- A two-bone arm solve closes the right hand around one articulated prop. The holster and stowed gun share the right thigh's motion. Once the hand closes, the muzzle clears the opening before the wrist rotates forward. The thumb, hammer, trigger and cylinder move during recovery. A click on empty tips the wrist for a glance. There is no reload.
- `FLFFightSim` owns every shot. The first segment of its committed plan sets the wrist angle immediately, including on a quick shot during the draw. The tracer and flash can start at the visible barrel. The solver's origin, contacts, recovery and consequences are unchanged. Character and weapon components have no collision.
- The night record supplies the visible brass. The first five positions can be live, spent or empty. The sixth starts and stays empty. A spent casing does not sprout a replacement bullet after a return. Names stay in the existing record and interface, with no text engraved on the prop.
- All presentation timings are in `Rules/LFTuning.h`. The pause card holds the performance. Restarts discard the last pose, restore the cylinder from the record and replay the draw once the fade clears.

## Assets and provenance

The project asset exception for this milestone is `Content/Gunslinger`. The level and townspeople remain engine shapes. The local asset folder is about 57 MiB. The packaging settings include the dynamically loaded assets and stage the motion file as UFS. The tested target is the Unreal 5.9 Mac editor game.

| Asset | Source and preparation |
| --- | --- |
| `SK_Haldane`, its skeleton and material | The project's fitted Tripo H3.5 Preview hero, cleaned in Blender 5.2. The fused gun was removed and the leather opening rebuilt at all three detail levels. 95,444 / 44,028 / 20,096 triangles, one section each, one to four normalized influences. The original fit and 187 cm height are preserved. |
| `Revolver/` | Original Blender prop with separate frame, cylinder, hammer, trigger, cartridge and case meshes. Distances in cm from grip to muzzle are 25.6 forward and 5.88 up. The chamber meshes show the visible ends of the brass. |
| `Motion/Haldane.lfm` | Epic Games, [Game Animation Sample](https://www.fab.com/listings/880e319a-a59e-4ed2-b268-b32dac7fa016), local UE 5.9 copy. Retargeted from UEFN to Manny using `RTG_UEFN_to_UE5_Mannequin`. One hand pose from Epic's UE 5.9 mannequin sample `MF_Pistol_Idle_ADS` supplies the finger curl and twist. |

The motion sources are licensed Epic assets. Keep the source project and derived tracks with the licensed development team. Check the applicable Fab and Unreal terms before sharing editable assets or publishing. No external weapon animation pack, service, or additional plugin is needed at runtime.

### Motion file layout

The little-endian `LFM1` file contains signed 32-bit bone and clip counts, then a zero-padded 32-byte ASCII name per bone. Each clip stores a signed 32-bit frame count, float stride length in cm, one float XYZ pelvis translation per frame, then normalized float XYZW rotations in frame and bone order. All transforms are relative to the parent. The loader checks names, counts and rotations. A missing or incompatible set falls back to the grey figure.

Clip order at 30 Hz is `M_Relaxed_Stand_Idle_Loop`, `M_Neutral_Walk_Loop_*`, `M_Neutral_Run_Loop_*`, the grip frame and the first 31 samples of `M_Relaxed_Stand_Turn_090_L` and `_R`. Both directional sets use F, FR, RR, BR, B, BL, LL, FL. The pose of the root stays fixed.

## Repeatable checks

- `Scripts/autoplay.sh haldane -LFProfile` checks the mesh, boot movement, wrist reach, one visible gun, first person, live and spent brass, warning shots, surrenders and holstering. The inspection cameras omit the HUD. The shoulder and first-person shots keep it.
- `Scripts/autoplay.sh keys -LFProfile` drives the actual controls. Repeat with `-LFGrey` for the original model. The profiler skips startup and screenshot waits. Its frame intervals include engine and frame pacing. The separate Haldane log measures CPU work for pose and component updates, excluding GPU rendering.
- `Scripts/autoplay.sh deck` checks the assisted bank in both cameras. `night-shot` covers death and an empty cylinder. `night-kill` covers the return and the trip through the last door. The scripts use the local stand-in Operator.

Watch the shoulder flap on fast reversals, the boots on uneven ground and the holster lining from close up. The rig has no simulated cloth, terrain foot placement or facial animation. The character pass does not add sound or a separate cylinder inspection mode.
