# Eyes, lids and brow

The [performance rehearsal](../../docs/specs/2026-12-30-13-the-look-back.md) compares the two visits. Unreal loads the assets in `Content/Performance` alongside the [nine bodies](../Family/README.md) and [Haldane](../Haldane/README.md). The original body meshes, skeletons, face maps and motions are shared.

## Inspect a rig in Blender

Open `art/Wick_Performance.blend`, select **Eye controls** and use **Object Properties → Custom Properties**. The scene opens with the controller selected. Use material preview or render a frame to see the irises. The solid viewport is useful for the fitted mesh. All ten studies have the same eight controls.

| Property on each side | Effect |
| --- | --- |
| Horizontal | Slide the iris across the curved surface. Positive goes right on the frontal camera. |
| Vertical | Look down with a positive value. |
| Blink | Close this upper and lower lid from zero to one. |
| Brow | Raise the skin in centimetres or draw the brow in with a negative value. |

Scrub the marked 96 frames at 30 fps. Compare frame 1 with 26 for the asymmetric brow, 35 and 36 for closure and 60 for a downward look. Frame 96 returns to rest. The example keys are editable. The game uses live, character-specific cues. Blender approximates the ocular material with a node preview. Check the final lash shading, iris movement and highlights in Unreal.

Each pair uses a separate armature with an anchor and five joints per side. Four channels carry the two fitted lid curves vertically and in depth. A fifth moves the centre of the curved ocular surface under the lids. The paired vertices at the lash line share a position and quantized weights. The iris detail comes from the actor’s existing 2K portrait, with its own direction parameter per eye. This is a shallow fitted rig for the visible eye, with a limited range of gaze. It has no mouth controls or synthetic speech.

In Blender the brow uses shape keys on both surfaces. Unreal uses the same masks in pre-skinned space, applied as world position offset on the near material and fitted mesh. The previous offset is supplied separately. If you change the underlying portrait material, rebuild its `M_Act_*` copy as well.

## Rebuild

Use Blender 5.2 in background mode with the 4E.1 source kits present in `SourceArt/Family/art` and `SourceArt/Haldane/art`. The scripts read the clean rigged bodies and the corresponding `T_*_Face.png` files. They write to `SourceArt/Performance/art`, which is local and ignored by Git. Save any hand edits elsewhere first. Both commands start from the source bodies, so changes to the separate demonstration keys do not change the exported mesh.

```bash
BLENDER=/Applications/Blender.app/Contents/MacOS/Blender
"$BLENDER" --background --factory-startup --python-exit-code 1 --python SourceArt/Performance/fit.py
"$BLENDER" --background --factory-startup --python-exit-code 1 --python SourceArt/Performance/controls.py
```

`eyes.json` uses portrait pixels from the top left, on the 1254-pixel source. Each row starts with a crop origin. For each eye it gives the iris centre and radius, horizontal extent and samples of the two lid margins. Side R means the actor’s right. `fit.py` projects the samples onto the actual rest mesh, computes depth clearance, verifies the paired margins and checks winding through a blink at the limiting gaze and brow values. The full run exports ten FBXs and `profiles.json`. `controls.py` builds, packs and reopens all ten Blender studies and checks the evaluated movements. `brows.py` supplies the fitted arcs. Keep the lid stroke in sync with `LFTuning::LidTravel`.

Use a separate Unreal 5.9 project named `Wharf` for import. Copy `SourceArt/Performance`, `SourceArt/Family/portraits.py` and the existing `Content/Family` and `Content/Gunslinger` into matching locations. Start with no `Content/Performance` in the scratch project. Run this from the scratch project root.

```bash
UE="/Users/Shared/Epic Games/UE_5.9/Engine/Binaries/Mac/UnrealEditor-Cmd"
"$UE" "$PWD/Wharf.uproject" -run=pythonscript -script="$PWD/SourceArt/Performance/import_gaze.py" -EnablePlugins=PythonScriptPlugin,EditorScriptingUtilities -NullRHI -NoSound -Unattended -NoP4 -NoPythonPipInstall
```

Check `Saved/gaze.json`. Expect one shared skeleton with the FBX root, the anchor and ten driven joints. Each mesh has 1,334 imported vertices, 2,240 triangles and one section. There should be 32 packages in `Content/Performance`, comprising ten skinned meshes, ten material instances, ten near body materials, one shared ocular material and one shared skeleton. Promote just this directory. Run the scripted checks in the rehearsal notes. The game needs neither authoring tool nor any external service for these features.
