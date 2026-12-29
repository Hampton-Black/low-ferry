# The family at the bar

Milestone 4A gives a player a reason to stop at the same bar twice. Look at the photograph, listen to Nat, then try to remember the room after the fight. The moment to watch is the player's first glance toward the stool or the wall on the way back.

## A short first visit

1. Run `Scripts/play.sh -LFLanding -Seed=2`. Walk up the gangway. Tap **Ctrl** to jog and hold **Left Shift** to sprint. The box marked EXPRESS is the easiest crossing. Approach the broad face and press **X** within a step of it. Try once from a stop and once on the run.
2. Go through the saloon doors. The first thing Bray is doing is work. Watch her hand and Nat's boots for a few seconds before speaking. **E** examines the photograph at the far right of the back bar and the open log to Bray's right as you face her. **E** also talks to the people. A closer view lasts for that exchange.
3. Take the job, speak to Nat, and decide how to handle Teague. Come back to the bar before picking up the phone. Look for the same things twice. Check again if a cartridge changes hands.
4. For a movement-only run use `Scripts/play.sh -LFDeck -Seed=2`. Let the draw finish. Hold **Q** or **Right Mouse**, then release without firing. Watch the rise, the gun shoulder and his return to the box. Tap **C** once to stay standing and again to tuck back in. **V** shows the same action through his eyes.

## Controls and boundaries

| Action | Input | What should happen |
| --- | --- | --- |
| Choose a pace | Ctrl | Switch between a walk and a jog. A new player starts walking. |
| Sprint | Hold Shift while moving | Leave a crouch. Releasing Shift restores the selected pace. After sprinting, release and press again to bend a shot. |
| Crouch | C | Toggle a low stance and crouch walk. At cover, override the automatic tuck until you leave or face away. |
| Jump or vault | X | Jump on open ground. Cross eligible deck freight when near a broad face, aimed across it with a safe landing. A running vault uses the right hand. With the gun out, plant the left. |
| Use Space | Exploring, in dialogue, or in a fight | Jump or vault while exploring, advance text in dialogue, fire in a fight. X remains available between breaths. |
| Take cover | Stop facing nearby cargo during a fight | Lower Haldane, his capsule and the point the men aim for. Cover still depends on where their shot travels. |
| Aim | Hold Q or Right Mouse | Rise from cover with a slight lean. Release or finish the shot to return low. Toggle mode uses the existing second tap. A moving or airborne player cannot enter Stillness. |

The gap, facing angle and landing space come from the oriented shapes in `LFDeckLayout`. The vault follows the captured motion with the approach and exit fitted to the selected load. A capsule sweep tests the crossing and a floor trace checks support. Only the chosen load is ignored during the crossing. A separate adjustment holds the support hand on the lid during contact. It moves the visible performance and its revolver together. The endpoint and shot solver stay fixed.

The low express box stays on the centerline so a first-time player can find shelter immediately. Other freight sits in staggered lots with slight yaw, different heights, tied bales and a cradled cask. The men move with their assigned stacks. The angles at the winch, chain and bell are still testable. The saloon's inner trim now ends clear of the door frame.

## Check the close views

Enter from the gangway and speak to Bray right away. Follow the edge of her cap and her eyes during the first second. Look for a second outline or a white patch below the eyes. Do the same with Nat's curls and Teague's hat. Walk to the end of the counter and look past the photograph. The shelf ends and the inside of the counter should show finished wood. Neither surface should allow the camera through.

Keep the closest mesh at 76,000 triangles per person. We compared 65 frames per actor at 1080p and a still per actor at 4K using the same poses, lights and textures. Doubling the triangles made a small difference at the hat brim. The larger gains came from preserving the facial features at the existing budget, loading the 2K maps before the cut and keeping the previous head position for each frame. Revisit the mesh budget if the camera moves much closer or a new face rig needs more geometry around the mouth and eyelids.

## What the bar remembers

The following table gives away the outcomes. The same night record drives the close views, words, print, ink and people.

| State | What to look for |
| --- | --- |
| Before the fight | Three people in the print. Two entries in the log. Bray wipes the counter and looks up when addressed. Nat sits at the end and moves his feet. |
| Teague backs down | Both hands on the counter. The print and log remain intact. |
| Teague is forgotten | His place is empty. Two people in the frame. The first log entry is gone. Nat is quieter and looks down. |
| A cartridge brings him back | The selected three-person photo and first entry return. Teague leaves a full glass untouched, with one hand off the counter and his gaze shifting away. |

On deck the same Teague takes cover, shows his drawing hand, aims, recoils, moves between loads and leaves or falls according to the fight. His hand must stay inside the target that the player sees. Drawing the trail from his visible barrel changes presentation only.

## Checks and open questions

- `Scripts/autoplay.sh traversal -Seed=2` exercises real input, the doorway in both directions, pace changes, crouching, jumps, three vaults, contact and collision restoration, shooting restrictions in the air, and both views from cover.
- `Scripts/autoplay.sh family -Seed=2` stages each outcome, checks head, wrist and foot placement, inspects the print and ledger, and measures the visible drawing hand against the disarm target. It also checks the closest mesh and texture residency on entry, follows ten frame changes per actor and tests the hidden collision at the counter and shelves.
- `Scripts/autoplay.sh night-kill` takes the continuous route through the fight, forgetting and return. `night-talk` and `night-bounce` check the other routes. `bell -Seed=2` and `deck -LFCompare -Seed=2` protect the assisted bank and the A/B choice.
- `Scripts/autoplay.sh ferry -LFBlockout -Seed=2` keeps the original set playable. `Scripts/test.sh` checks geometry, combat, every ending's written lines and the Operator rules.

Watch for a player tapping C just as the automatic crouch engages, trying to jump over the rail or missing the photograph from the front of the bar. Ask what they thought happened to the family before explaining the outcomes. The useful signal is what they noticed unprompted.

## Local frame times

These runs used the Mac's Unreal 5.9 editor in offscreen game mode at 1600 × 900, seed 2, with audio off. The runner omits the first 30 frames and frames with a pending screenshot. This is a local check. A packaged build and different hardware will have different costs.

| Route | Frames | Mean | 95th percentile |
| --- | ---: | ---: | ---: |
| Ferry before the close-up changes | 2,115 | 10.44 ms | 12.28 ms |
| Ferry through victory with the revised set | 2,002 | 11.08 ms | 14.35 ms |
| Bar before the close-up changes | 1,988 | 11.36 ms | 13.30 ms |
| Bar with the revised faces, woodwork and lights | 1,977 | 11.79 ms | 13.86 ms |
| Bar on the final verification run | 1,962 | 11.88 ms | 13.92 ms |

```bash
LF_RESX=1600 LF_RESY=900 Scripts/autoplay.sh ferry -Seed=2 -LFProfile
LF_RESX=1600 LF_RESY=900 Scripts/autoplay.sh family -Seed=2 -LFProfile
```

The other townspeople are still grey figures. The three new actors use body motion, hand placement and head turns. There is no facial capture, dialogue recording or lip sync. See the [character kit](../../SourceArt/Family/README.md), [motion notes](../../SourceArt/Motion/README.md) and [deck kit](../../SourceArt/Ferry/README.md).
