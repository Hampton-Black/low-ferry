# The nine faces

Milestone 4E.1 gives each of the nine townspeople a dedicated face texture and softer skin shading. It also brings Wick’s corrected jaw and Odell’s reshaped nose into every distance mesh. The [Haldane follow-up](../../SourceArt/Haldane/README.md) gives the gunslinger the same treatment and a close-up at the landing. The photographs, revolver and story outcomes are unchanged.

## A walk with everyone home

Run `Scripts/play.sh -LFCast -LFLanding -Seed=2` from the project root. This starts Haldane at the foot of the gangway on the walk home. In this rehearsal all four men backed down, Haldane kept the five rounds and the phone is quiet. The game records a `cast_rehearsal` event. The shortcut applies to the first night of this session only. Use **E** to speak and advance the lines.

| Stop | Who to look for | What to try |
| --- | --- | --- |
| Saloon | Captain Bray, Nat, Teague | Come in from the landing. Look at the skin below Bray’s cap. Check Nat’s seated eyeline and Teague’s eyes in the shadow of his hat. |
| Well | Tobiah, Jubal Reese | Watch the beard as Tobiah turns away from the water. Look at Jubal in the shadow and on the lit side of the wheel. |
| Telegraph office | Ines Calder, Wick Marrow | Stand to one side of the counter. Look at Ines’s cheek and the line from Wick’s lower lip to his chin as he turns toward you. |
| Pike house | Hester Pike, Odell Pike | Pause by the window for the cap exchange. Talk to Hester beside the lamp and check Odell’s nose in profile and straight on. |

For a shorter walk, replace `-LFLanding` with `-LFWell`, `-LFOffice` or `-LFPike`. For an ordinary night use `Scripts/play.sh`. The rehearsal skips combat. To see the men on deck, run `Scripts/play.sh -LFDeck -Seed=2` in a new session.

Look at the first moment of each cut and let the idle play. Step to either side before talking again. Watch for sudden sharpening, highlights that hide the eyes, a second edge behind a moving face or a chin that slides toward a collar. A useful report includes the character, what happened to them on deck, the angle of approach and whether the artifact stays after the camera settles.

## What changed

A streamable 2048 × 2048 BC7 map supplies the new facial colour for each actor. Unreal resizes a 1254 × 1254 source during the texture build, as in the Wick and Odell study. The new detail comes from separate face artwork. Resampling by itself adds no detail. Each source was made from a frontal view of that actor’s own rest mesh. The game projects the colour in rest space so it follows the skin. Nat has his own framing.

In the same material, a feathered skin mask reduces the strength of the normal map and changes roughness, specular reflection and metallic response. The eyes keep more contrast, and the clothing and metalwork keep their body maps. This is a material adjustment. The pass adds no separate eye meshes, facial animation, lip sync or subsurface profile.

Wick’s jaw follows his head down to the chin and blends into the upper neck. Odell’s nose has a corrected bridge, tip, nostril placement and local surface shading. On the other seven, the rest geometry stays intact. Local weight changes keep the lower face, including Tobiah’s beard, attached through a head turn. All three meshes share the corrections.

## Cost

Each new face requires one additional texture sample plus the projection and shading math. All nine still have one material section per body, three detail levels, at most four bone influences per vertex and the same triangle counts. On this Mac, the 12 levels of a fully resident face occupy 5,592,432 bytes, about 5.33 MiB. Two nearby faces add about 10.67 MiB at full resolution. All nine together would add about 48 MiB at full resolution. This measures texture allocation. Frame time and total game memory need separate profiling. The body textures still stream separately.

## Repeat the check

From the project root, run one Unreal process at a time.

```bash
export LF_OPERATOR=none LF_NO_DOTENV=1
unset VENICE_API_KEY
Scripts/build.sh
Scripts/test.sh
Scripts/autoplay.sh cast -Seed=2
```

The cast rehearsal uses the controller’s regular interaction prompt, saves nine views to `Saved/AutoPlay/cast` and records a result in `result.json`. It gives the streamer time after each teleport because the player normally crosses the approach radius on foot. At the cut, it checks the active material, all four textures, the 2K face’s mip chain and the nearest body mesh. It checks the current and preceding head poses over the next ten frames.

Run the `family`, `wire`, `well` and `pike` scripts with `-Seed=2` to follow the ordinary branches. They check the built meshes and repeat the portrait checks through those interactions. Run `bell` with and without `-LFEyes` for the two combat cameras and `night-kill` for the full story regression. The [cast source kit](../../SourceArt/Family/README.md) covers the Blender rebuild and Unreal import.
