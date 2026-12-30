# The look back

Milestone 4E.2 gives the [nine townspeople and Haldane](2026-12-29-12-the-nine-faces.md) movable eyes, fitted eyelids and a small range of brow movement. The question for the playtest is whether you can tell who came back before reading a word.

## Six visits

Run `Scripts/play.sh -LFPerformances -LFPike -Seed=2`. Let the first scene play for six seconds. Watch the space between the two people before looking at their faces.

| Key | At the Pike window | At the telegraph office |
| --- | --- | --- |
| **1** Spared | Odell finds Hester’s hand with his eyes, lifts the cap and gives it to her. She looks up at him as she takes the weight. | Wick looks down toward the forms, blinks, drops his shoulders and asks Ines the rate. She watches him. |
| **2** Returned | He catches her eye, touches the brim and looks toward the road. The cap stays on. Her hand stays open for a moment before she lowers it. | Wick follows the caller and leaves the paper alone. During his answer he checks the gun hand once, looks up and holds the look. |
| **3** Forgotten | Hester sews and tends the lamp. There is no handoff. | Ines works alone. There is no glance toward an absent customer. |
| **4** Switch | Move to the counter with the same outcome. | Move back to the window with the same outcome. |

- Press a number again to replay the visit from the beginning.
- **E** steps to the speaker’s usual interaction point and opens their actual dialogue with a tighter camera. In the third version you speak to Hester or Ines. Give Wick’s answer four seconds to play, especially the line about never firing. Leave the text up longer to check that the glance does not loop.
- **E**, **Space** or **Enter** advances the text. Move to leave the framed scene and explore. While exploring, press **1** through **4** to stage another visit. Menus and conversations retain their usual bindings.
- The shortcut only runs during the first night of that session. It plays out the fight and phone decision through `FLFNightRecord`. The other three men back down. The cylinder has five rounds after a surrender, three after a return or four after one death. The two locations are separate trials, so switching locations rebuilds the record with the new visitor as the subject.

For a blind comparison, let one person select the outcome while another looks only at the people. Ask where Odell wants to go, who Wick is watching and how long Hester waits. Check the remembered photograph and the counter afterward. The player alone should feel the absence.

## In the regular game

`Scripts/play.sh` plays a normal night. Use `Scripts/play.sh -LFCast -LFLanding -Seed=2` for all nine conversations with everyone home, or `Scripts/play.sh -LFPortrait -LFLanding -Seed=2` to orbit Haldane. These starts keep their existing cameras.

Bray checks where her cloth will stop. Nat’s eyes seek his father only while he is there. Teague watches the door. Tobiah follows his own gesture toward the buckets. Jubal glances away when he remembers dying. Haldane looks to the side and settles in the landing portrait. His concentration tightens around a shot. The idle blink yields to Stillness. The faces do not change aim, damage, ammunition, dialogue, work sounds or the rules of forgetting. Speech stays in text. Mouth animation and lip sync remain for the voice pass.

## How the movement works

The [Blender kit](../../SourceArt/Performance/README.md) supplies one matched eye mesh per face. It rides the posed head. The two curved surfaces use the existing 2K portrait for iris detail. Upper and lower lids move on the fitted mesh. The skin and lid share the brow displacement and its previous value for the velocity pass. Each actor has a different blink cadence. The close-ups still use the ordinary bodies, including Wick’s jaw and Odell’s nose.

`Rules/LFPerformance` keeps visual timing separate from the night’s record. The eyes can anticipate the head. Talking and walking away are separate cues. The check of the gun hand is timed from the opening of the text, so a player who skips the line can miss it. The cap, shoulder, eyes, hand and chair follow one window clock. Repeating the visit resets that clock. A missing man never supplies a gaze target.

Each active pair adds **2,240 triangles**, **1,334 vertices**, one skinned section and a small joint hierarchy. The normal body keeps one section and three levels of detail. There is no extra face texture. Nearby characters keep the closest body mesh while the fitted surfaces are active. They engage at 4.18 m, release beyond 4.75 m and stay active while speaking. The player’s eye mesh and animated brow material are off in first person, in subject close-ups and when the camera is behind his head. The 32 packages in `Content/Performance` are included in the cook list.

## Verify

Run the scripts one at a time. The rehearsals use the local written call.

```bash
export LF_OPERATOR=none LF_NO_DOTENV=1
unset VENICE_API_KEY
Scripts/build.sh
Scripts/test.sh
Scripts/autoplay.sh performances -Seed=2
Scripts/autoplay.sh cast -Seed=2
Scripts/autoplay.sh portrait -Seed=2
```

`performances` exercises the keys, the six visits, the close-up dialogue, the direction of the glance in both moving joints, matching brow offsets and the exit to walking. `cast` and `portrait` check the texture, mesh budget, nearest detail level, moving head, previous pose and socket alignment. `portrait` also checks that the player’s eye rig sleeps again after the orbit. Review `Saved/AutoPlay/<script>/result.json` and the captures.

For a rendering comparison, add `-LFNoBrow` to leave the face at rest above the eyes, or `-LFNoGaze` for the original painted eyes and brows. Both switches keep the new body timing. Use `cast` for the latter check. Repeat `pike`, `wire`, `well`, `family`, `bell` with each camera and `night-kill` for the story, props and fight.
