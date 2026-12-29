# The two lamps

Milestone 4D follows Hester and Odell Pike. The question for a first playtest is what you can learn by watching someone come home.

## First visit

Start with `Scripts/play.sh -LFPike -Seed=2`. The shortcut puts Haldane on the road facing the house opposite the telegraph office. It leaves the job and the five rounds alone. The usual start on the lakebed still works. For the written Operator, run `env -u VENICE_API_KEY LF_NO_DOTENV=1 LF_OPERATOR=none Scripts/play.sh -LFPike -Seed=2`.

1. From the road, watch Hester at work for a few stitches. Walk up to the left of the open window. Turn towards the lamp, then towards Hester. Press **E** to look or talk.
2. Take the doorway on the right. Look back at the framed photograph. Inspect it, close the text and linger for a couple of seconds before moving.
3. Accept Captain Bray’s job in the saloon. Ask Hester about her son. Talk to the other families, then return to Bray. On deck, look for the blue work cap with pale stitches across the peak.
4. When the shooting stops, return to the road. Approach the lit window facing it. Give them six seconds before pressing **E**. Come back again after the phone call.

For a blind playtest, stop reading here. Ask what happened to the man in the portrait. What does Hester know? Who else knows? Which part did you notice first?

## The shot

In the assisted fight, leave the deck lamp intact. Watch the bell as Odell gets to his last cover. As he draws, hold **Q** or **Right Mouse** for Stillness. Put the sight on the bell. When the preview runs through the glass to his hand, fire with **Left Mouse** or **Space**. Listen for bronze, glass and his gun on the planks. **V** changes cameras. An edge marker points to the hand if it lies outside the picture.

The lens opens by up to 12 degrees ahead of his first draw at the rail, only while the bell is in view. Starting a breath freezes the lens through the shot. The view never steers the reticle, the muzzle or the solver. A player who aims early can still get the marker. Without the family story the cue says “Gun hand”. When two men draw together, loose aim at the bell favours a verified hand shot through the lit lamp. Precise aim can still select the other hand. The existing direct disarm, warning and call, and lethal bend all still work. To spare a listening man, aim on the next breath and press **F** once you know his story.

## The same window

| Visit | Hester and Odell | Portrait | Second machine |
| --- | --- | --- | --- |
| Dusk | Hester mends a seam and straightens the lamp. | He holds his cap. | The office closet still holds supplies. |
| Spared | He takes off the cap and passes it to her. She holds it over the worktop. | Both | Empty, turning |
| Forgotten | She goes on sewing. The chair is empty. | Hester alone, centred | Patched cap, turning |
| Returned | He touches the brim. Her hand comes back empty. He sits facing the road with his cap on. | Both | Empty, stopped |

The window lamp stays lit even if the one on the ferry breaks. The gesture plays once on approach. The last pose remains readable if you miss the beginning or interrupt it to talk. The son has no gun in the house. The optional line after the photograph plays once at most each night and grants no secret. Hester’s railroad story is still what unlocks the call and the bend.

## One cartridge, two nines

For a second route, learn all four secrets. Hold **Left Shift** while aiming and check the bend to Odell before firing. Leave the others alive. Use the deck lamp and winch as warnings, call the others down and spend any surplus shot safely overhead while the fight is still on. Check the cylinder. Walk past the house before going to the closet in the telegraph office. Look into the second washer and pick up the phone.

With just one live cartridge, keeping it leaves eight people. Spending it on Odell brings the count to nine. Spending it on the other line also gives nine. Compare the two windows, the portrait, the drum and the empty chamber. Only the other line puts somebody behind the glass by the laid table. That door stays shut.

## Making and checking the scene

- The [cast kit](../../SourceArt/Family/README.md) supplies two rigged bodies with three detail levels apiece. The [set kit](../../SourceArt/Ferry/README.md) supplies the house and a separate stitched cap. The same cap mesh appears on deck, in the window and in the drum. The framed print and the **E** view take their image from the same choice.
- `FLFNightRecord` owns the outcome. `FLFPikeHouse` samples one shared motion for both hands and the cap. It also runs the flame and the sewing cycle. `FLFFamilyPose` places the hands and follows the head and seat. Conversation moves the camera with the sitter. The bodies use procedural gestures. Facial acting and lip sync are still open for the cast pass.
- `Rules/LFTuning.h` sets approach distance, pause, lamp light and lens timing. `LowFerry.Pike.CapIndoors` samples the gesture from 12 to 120 Hz. `LowFerry.Pike.TwoNines` checks the three last-round choices. The ferry contact tests check the order of impacts. `LowFerry.Rules.Assist.TwoDrawsAtTheBell` checks centre aim, precise aim and an extinguished lamp in both views.
- Listen near the sash for brass and glass. At homecoming Odell touches the brim the same way on either route. On one visit the cloth comes to rest on the table. On the other there is the creak of a chair. These sounds follow the poses and use existing local recordings and filtered noise.

Run one Unreal process at a time. For local written dialogue, run the following from the project root.

```bash
export LF_OPERATOR=none LF_NO_DOTENV=1
unset VENICE_API_KEY
Scripts/test.sh
LF_AUDIO=1 Scripts/autoplay.sh bell -Seed=2
LF_AUDIO=1 Scripts/autoplay.sh bell -Seed=2 -LFEyes
LF_AUDIO=1 Scripts/autoplay.sh pike -LFPike -Seed=2 -LFProfile
Scripts/autoplay.sh pike -LFPike -Seed=2 -LFOtherLine
```

Each run replaces its own folder in `Saved/AutoPlay`. Save the first set of views or audio before running the variant. The default Pike rehearsal uses the normal prompts and fight, moves Haldane to marks between scenes and goes through the night card for a second fight. The other-line rehearsal follows the same opening through the last cartridge, then checks the other house. Neither route needs a live service.
