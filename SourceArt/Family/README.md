# Bray, Nat and Teague

The [family playtest](../../docs/specs/2026-12-28-08-the-family-at-the-bar.md) describes where to stand and what changes. The game loads 22 finished packages in `Content/Family`. No account, model generation or Blender process is needed at runtime.

## Editing

The local source kit includes `art/Bray.blend`, `art/Nat.blend` and `art/Teague.blend`. Each file opens on the full mesh. Enable overlays to see the stick rig. Enable one LOD collection at a time to inspect the smaller meshes. All three 2048 × 2048 maps are packed per character. The cloth and skin share a single material. The Unreal material flips the green channel of the OpenGL normal map and uses occlusion, roughness and metalness in the red, green and blue channels of the linear mask.

| Actor | Original triangles | Near | Middle | Far | Height in the room |
| --- | ---: | ---: | ---: | ---: | ---: |
| Captain Bray | 341,426 | 76,000 | 31,994 | 13,496 | 171 cm |
| Nat | 348,324 | 76,000 | 31,998 | 13,496 | 120 cm standing |
| Teague | 349,880 | 76,000 | 32,000 | 13,500 | 181 cm |

A shared 187 cm import frame allows the body tracks to use the same bone names. The armature has 88 bones and the root object gives Unreal its 89th node. Nat has adjusted rest proportions and is scaled at runtime. Each mesh has one section and up to four normalized influences per vertex. The two lower LODs switch at screen sizes 0.41 and 0.18. UV seams and hard normals split some vertices in Unreal. See [levels.json](levels.json) for imported counts. The game poses the bodies in `World/LFFamilyPose.cpp`. It keeps interaction, shot and movement collision separate.

The three GLBs are original Tripo H3.5 previews made from individual built-in ImageGen reference images. The complete photo and its companion were made separately with ImageGen. Use the chosen untouched three-person print in `art/T_Family.png` and the two-person print in `art/T_Pair.png`. The complete print has Bray's visible forearm leading to the hand on Nat's shoulder. The unedited input to that hand correction is only a reference. The editable source files in `art/` stay in the local kit and are ignored by Git.

## Dialogue detail

Use the existing 76,000-triangle LOD0 for these shots. In `reduce.py`, the closest level protects the surface around the eyes, nose and mouth before simplification. Flatter parts of the costume give up some triangles. The two smaller meshes keep their distance settings. At the current camera distance, 1080p footage and matching 4K stills with roughly 152,000 triangles per actor showed a slightly smoother hat brim and little difference in the eyes or mouth. The denser test meshes stay outside the game.

The skin under Bray's eyes had small, highly reflective patches. The Blender material and Unreal import both raise minimum roughness to 0.52 inside a feathered area of the face UVs. Check the placement in `fit.py` and `family.py` if you repack the atlas. The hat badge and clothing keep their own highlights.

On approach, the game requests the full texture maps for four seconds and renews the request while the player stays near the bar. The mesh uses LOD0 during a conversation and on the final approach in front of the actor. It returns to automatic selection outside that range. These distances and the pendant light settings live in `Rules/LFTuning.h`.

The town or fight director supplies one pose per frame. The mesh component ticks afterwards and retains the preceding pose for motion vectors. Calling `RefreshBoneTransforms` from the pose writer as well would overwrite that history. The camera marks the hard cuts into and out of the conversation or logbook and preserves history during the slow camera move.

## Rebuild and verify

Use a working copy of the offline kit. The scripts regenerate files, including Blender files, in that copy. The three GLBs, template and both photographs are already present. The template holds the rest skeleton alone. The Blender runs below start independent background sessions. The reduction step was tested with Python 3.12, NumPy and the meshoptimizer library supplied with Blender 5.2.2 LTS on this Mac. Set `MESHOPT_LIB` for another local library path.

```bash
cd SourceArt/Family
BLENDER=/Applications/Blender.app/Contents/MacOS/Blender
"$BLENDER" -b --factory-startup --python-exit-code 1 --python gather.py
python3 reduce.py
"$BLENDER" -b --factory-startup --python-exit-code 1 --python fit.py
"$BLENDER" -b --factory-startup --python-exit-code 1 --python verify.py
```

The last command also works by itself. It opens the actual saved files and checks the maps, armature attachment, number of LODs, triangles, edge pairing, winding, finite coordinates, weights and influence limits. The original GLBs supply the packed textures. The intermediate arrays, source scenes and `art/binding.json` are local build products.

## Reimport

In a separate, empty Unreal 5.9 project named `Wharf`, put this directory under `SourceArt/Family` beside `Wharf.uproject`. From that project's root run the following.

```bash
UE="/Users/Shared/Epic Games/UE_5.9/Engine/Binaries/Mac/UnrealEditor-Cmd"
"$UE" "$PWD/Wharf.uproject" -run=pythonscript -script="$PWD/SourceArt/Family/family.py" -EnablePlugins=PythonScriptPlugin,EditorScriptingUtilities -NullRHI -NoSound -Unattended -NoP4 -NoPythonPipInstall
```

Compare `Saved/family.json` with [levels.json](levels.json), inspect the three materials and two prints, then bring the resulting `Content/Family` folder back to the game. Run `Scripts/autoplay.sh family -Seed=2` and `Scripts/autoplay.sh night-kill` one at a time. A motion or weapon change also needs `Scripts/autoplay.sh traversal -Seed=2`. See the [deck kit](../Ferry/README.md) for the frame, ink, glass, cloth and stool.
