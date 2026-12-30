# Haldane at the landing

Milestone 4E.1 extends [the town portrait pass](../../docs/specs/2026-12-29-12-the-nine-faces.md) to the playable gunslinger. The game uses the updated character in every third-person view. His draw, locomotion, collision, gun and story stay as they were.

## Look in the game

Launch `Scripts/play.sh -LFPortrait -LFLanding -Seed=2`. Move the mouse sideways to orbit Haldane and up or down to zoom. Look at the eyes in the shade of the brim, the turn from the cheek to the beard and the underside of the chin. Press **E** to start the regular first night. You still have five rounds. The player and the aiming direction stay put while the camera moves. Movement or switching to first person also leaves the close-up. The deck and cast rehearsals keep their own cameras.

## What changed

The original 4K colour, masks and DirectX normal map still cover the body. A separate Haldane portrait was drawn with ImageGen against an orthographic guide made from the original rest mesh and the character design. The source is 1,254 pixels square. Unreal builds the same 2,048 × 2,048 streaming sRGB BC7 texture as for each of the nine townspeople. The build enlarges the source. Most of the visible gain comes from giving his face its own painted detail.

The shared [material builder](../Family/portraits.py) projects colour before skinning and tapers it through the temples and beard. A separate depth check keeps it off the throat. Local roughness, specular, metallic and normal adjustments soften skin highlights while preserving lid contrast and the leather and metal outside the face. The eyes and lips are still painted. There is no new facial animation.

Blender corrections carry the lower lip and chin with the skull, blending the jaw hinge into the neck. A separate contour adjustment of at most 1.6 mm tidies pointed spots along the beard. The changes leave triangle indices, rest skeleton, UVs and body textures intact. A deformation check replayed 2,135 sampled poses from the landing, movement, traversal and combat through each edited area, including the medium mesh through a vault. No affected triangle reversed its orientation relative to the weighted rest normal. This check covers those poses and those areas only.

| Mesh | Triangles | Unreal render vertices | Points reweighted | Points reshaped |
| --- | ---: | ---: | ---: | ---: |
| Near | 95,444 | 60,974 | 1,241 | 1,059 |
| Middle | 44,028 | 30,582 | 604 | 483 |
| Far | 20,096 | 15,270 | 244 | 165 |

Some points have both corrections. Each mesh has one material section, up to four bone influences per vertex and the original 89-node Unreal skeleton. One more texture sample and the mask calculations run in that material. The 12 face mips together use 5,592,432 bytes on the test Mac, about 5.33 MiB when fully resident. Ten fully resident faces would add about 53.33 MiB. Streaming and view distance affect residency. This is a texture estimate, separate from frame time.

## Check in Blender

The local source kit includes the ignored `art/` folder. Open `art/Haldane_Lookdev.blend` and render the active camera with **F12**. The original full-length camera is still named `Portrait`. Four packed maps travel with the file. This preview interpolates mask values from mesh points under studio lights. Use the Unreal captures to evaluate the final per-pixel masks and lighting.

`art/Haldane.blend` is the clean rig for export. Its body material has the three original maps so FBX keeps its existing UV and slot layout. The Unreal build adds the face to that slot. `art/Haldane_Base.blend` is the unmodified input. The local `jaw.npz` stores sparse edits, expected starting positions and weights, bone names and bind matrices for this exact mesh. The scripts validate the input, save, reopen and check the result. Work on a copy of the kit to keep any hand edits safe.

From this directory with Blender 5.2.2 LTS on the test Mac, run

```bash
BLENDER=/Applications/Blender.app/Contents/MacOS/Blender
"$BLENDER" -b --factory-startup --python-exit-code 1 --python fit.py
"$BLENDER" -b --factory-startup --python-exit-code 1 --python preview.py
```

## Rebuild the packages

Use an empty Unreal 5.9 scratch project named `Wharf`. Put this folder at `SourceArt/Haldane` next to `SourceArt/Family/bindpose.py` and `SourceArt/Family/portraits.py`. Copy the existing `SK_Haldane_Skeleton`, `T_Gunslinger_BaseColor`, `T_Gunslinger_Masks` and `T_Gunslinger_Normal_DX` packages into `Content/Gunslinger`. Leave the material, mesh and face packages out so the import starts clean. From the scratch project root, run

```bash
UE="/Users/Shared/Epic Games/UE_5.9/Engine/Binaries/Mac/UnrealEditor-Cmd"
"$UE" "$PWD/Wharf.uproject" -run=pythonscript -script="$PWD/SourceArt/Haldane/hero.py" -EnablePlugins=PythonScriptPlugin,EditorScriptingUtilities -NullRHI -NoSound -Unattended -NoP4 -NoPythonPipInstall
```

Check for `HALDANE OK` and `Saved/haldane.json`. Only the three packages `SK_Haldane`, `M_Gunslinger` and `T_Haldane_Face` come back to the game. Keep the original skeleton and body maps.

## Repeat the game checks

From the game root, run one Unreal process at a time.

```bash
export LF_NO_DOTENV=1 LF_OPERATOR=none
unset VENICE_API_KEY
Scripts/build.sh
Scripts/test.sh
Scripts/autoplay.sh portrait -Seed=2
Scripts/autoplay.sh haldane -Seed=2
Scripts/autoplay.sh traversal -Seed=2
Scripts/autoplay.sh cast -Seed=2
Scripts/autoplay.sh bell -Seed=2
Scripts/autoplay.sh bell -Seed=2 -LFEyes
```

The portrait test checks the live character, all three mesh budgets, the active material and its fully resident textures, consecutive moving head poses, both camera directions and the transition into an untouched first night. The four views and report are in `Saved/AutoPlay/portrait`.
