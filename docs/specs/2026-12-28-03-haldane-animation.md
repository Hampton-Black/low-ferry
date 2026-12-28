# Low Ferry · Haldane and the revolver

28 December 2026 · Proposed character pass after the [combat playtest](2026-12-28-02-combat-playtest.md)

Haldane has done this for years. His eyes find the next man before his shoulders turn. He clears the holster in one short movement. Spend the most animation time on the moment he lowers it. The player should feel the decision to speak as clearly as the kick of a shot.

## What we have

The ten-image reference pack establishes an original, weathered traveller. Use `01_Turnaround/01_Front.png` for proportions and costume, the right profile and gunbelt study for weapon clearance, and `03_Lighting/02_Third_Person.png` to check the silhouette from play distance. Keep the hat brim, short dark jacket, shoulder flap and single right-side holster recognisable from behind.

| Prior work, outside the Low Ferry repository | Evidence and limits |
| --- | --- |
| `Gunslinger_3D` | Tripo H3.5 Preview mesh cleaned in Blender. The earlier static version stands 194 cm including the hat. Use it for surface reference. |
| `Gunslinger_Rig/Gunslinger_Rigged.blend` | Manny fit at 187 cm including the hat. 88 bones beneath the root object, 89 Unreal nodes, 55 weighted bones. Normalised weights, one to four influences per vertex. Idle, walk and jog previews. |
| `Gunslinger_Rig/FBX` | Three detail levels at 95,996 / 44,000 / 20,000 triangles. One material with three 4K maps. The gun and leather are still part of the body mesh. |
| `GunslingerGASP` | Separate Unreal 5.9 Game Animation Sample. Automated headless and rendered runs covered acceleration, a jump and a landing. Travel was 9.31 m with 1.28 m of rise. The movement movie replays recorded poses in Blender. |

The tests establish locomotion in the separate sample. Weapon handling, frame cost on the actual deck and Low Ferry integration remain untested. The rig has no facial controls or simulated cloth. Inspect the shoulder flap, thigh strap, fingers against the coat and boots at floor level before adding detail.

## Motion sources to try

Keep the existing fitted rig. Reuse locomotion where it fits. Spend custom work in Blender or Control Rig on the right hand, the breath, the draw and the decision to lower. The links below record candidates from the earlier motion review. Only the locomotion sample has been tested with Haldane.

| Source | First use or audition |
| --- | --- |
| [Epic Game Animation Sample](https://www.fab.com/listings/880e319a-a59e-4ed2-b268-b32dac7fa016) | Compare motion-matched starts, stops, reversals and turns against a small retargeted set on the same walking route. |
| [Epic Lyra](https://www.fab.com/listings/93faede1-4434-47c0-85f1-bf27c0820ad0) | Study upper-body layering, aim offsets, strafing and turning in place. Keep Haldane's one-handed stance. |
| [Cosindra Cowboy Quick Draw](https://cosindra.ai/motionsmith/motions/pistol-quick-draw) | First draw candidate. Trim the long anticipation, remove any turn that competes with player yaw and fit the grip to our holster. |
| [MoCap Online Free Pistol](https://mocaponline.itch.io/free-pistol-animation-starter-pack) and [Rokoko gun motions](https://www.rokoko.com/resources/rokoko-mocap-11-free-gun-animations) | Compare elbow, wrist, recoil and settling. Discard modern two-handed poses and magazine actions. |
| [Mixamo](https://www.mixamo.com/), [Quaternius](https://quaternius.itch.io/universal-animation-library) and [Mesh2Motion](https://mesh2motion.org/) | Fallback references for unarmed movement, flinches and walking away. [Rigify](https://docs.blender.org/manual/en/latest/addons/rigify/index.html) is an optional authoring aid. |

Free access and open-source licensing are separate questions. Before importing any candidate, record the exact clip and version, creator, terms, attribution, game use and source redistribution rights. Keep third-party source assets out of the text-only project until the owner decides on an asset workflow.

## Performance sheet

These are real-time animation targets. Gameplay never waits for a clip to finish.

| Beat | Length | Acting and transition |
| --- | --- | --- |
| Walk, stop, turn | Responsive | Measured stride, boots planted on stops. Lead with head and shoulders. Test sidesteps and backing up. |
| Hand near holster | Loop | Rest the hand beside the grip. Slight weight shift. Keep the fingers clear. |
| Draw | 0.50 s | One economical pull from the right hip as the deck fight opens. Clear leather before rotating the muzzle forward. |
| Enter Stillness | 0.30 s | Plant, inhale, lift from low ready and settle. Subsequent breaths begin with the gun already out. |
| Hold aim | 6 s loop | Blend seamlessly through a 10–12 s trial. Add a slight tremor near actual expiry without moving the reticle. |
| Fire and recoil | 0.25 s | Flash at commitment. Wrist lifts, elbow absorbs the kick, shoulders stay quiet. A bend uses the same trigger motion. |
| Recover and recock | 0.50 s | Bring the muzzle down under control. Thumb the hammer when another round is available. Keep the cases. |
| Lower to speak | 0.80 s | Exhale, lower the barrel out of the man's face, keep eye contact. Let him release his grip and walk off if he listens. |
| Cancel | Interruptible | Return to low ready. Movement wins immediately, including a quick re-entry after a cancelled breath. |
| Reholster | 1.20 s | Once the deck is clear, guide the gun home. Avoid an extra flourish after either outcome. |
| Inspect cylinder | 2.00 s | Optional close study of remaining brass. Never expose an unexplained name in ordinary town dialogue. |
| Empty response | 1.00 s | A dry click and a glance. Leave the player free to speak while a known man will listen. |

A man about to shoot presents his hand only for the legal draw interval. Show a different glance and weight shift before a run. Wick can aim but never fires. A disarm knocks the gun free. A surrender lets it fall. Both men leave unarmed, with distinct body language.

## Bringing the character onto the deck

1. **Separate the gun in Blender.** Rebuild the empty holster interior and any body surface hidden by the baked weapon. Preserve the bind pose and all three detail levels. Give the gun a grip, muzzle, hammer, cylinder and six chamber positions. Recheck weights at full reach, on the draw and during a fast turn.
2. **Keep Low Ferry in control.** Retain `ALFPlayerCharacter`, controller, game mode, collision capsule, movement and camera bindings. The sample's `BP_Gunslinger` is a visual override. Its hidden UEFN mesh drives `SK_Gunslinger` through `ABP_GenericRetarget` and `RTG_UEFN_to_UE5_Mannequin`. Audit the mannequin, animation and plugin dependencies before choosing what to migrate. Leave sample sprint, jump and appearance controls behind. Shift and Space already have jobs.
3. **Layer the performance.** Match the feet to the existing movement, then blend spine and right-arm aim over locomotion. Use a grip target and hand IK. Transfer one visible gun between holster and hand sockets at contact. Interruptions, restarts and exits must reconcile to `SetGunDrawn`. Never show two guns or an empty hand firing.
4. **Respect the solver.** `FLFFightSim` owns input, time, rounds and outcomes. A notify may move a prop or play a sound. It cannot fire, debit a round or delay a call. Align the wrist with the first segment of the committed path. In `LFFightDirector` the visible tracer start and flash may follow a muzzle socket. Preserve the rules muzzle, all contacts and a first-person fallback. Keep character mesh collision out of shot queries.
5. **Read the cylinder from the night record.** Start with five live rounds and an empty sixth chamber. A fired round leaves a case. A killing case bears the man's name. A trade removes the offered live round entirely. Returning a man clears the name from his spent case. Chamber six stays empty. No reload or ejection sequence.

## Acceptance on the real pawn

Play the same route with the grey figure and Haldane. Compare walk, stop, reverse, turn, backpedal and entry into Stillness. Check feet and weapon contact in close-up and across detail changes. Interrupt the draw, switch cameras during aim, back into a wall, let a breath expire, surrender, restart and walk through the last door.

Hide the hat, body and attached gun in first person. In third person keep the existing close-camera thresholds, hiding below 205 cm and restoring at 240 cm. After a camera switch, revalidate the line from the new view before accepting a shot. Check the performance with the sound muted. Profile frame time and animation cost on the same hardware and route before committing to the larger movement setup. Repeat the [gameplay checks](2026-12-28-02-combat-playtest.md#regression-checks-for-implementation) with both appearances.
