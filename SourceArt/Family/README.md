# The nine townspeople

The [family playtest](../../docs/specs/2026-12-28-08-the-family-at-the-bar.md), [the wire](../../docs/specs/2026-12-28-09-the-wire.md), [the well](../../docs/specs/2026-12-29-10-the-well.md) and [the two lamps](../../docs/specs/2026-12-29-11-the-two-lamps.md) describe where to stand and what changes. The game loads 71 finished packages in `Content/Family`. No account, model generation or Blender process is needed at runtime.

## Editing

The local source kit includes `art/Bray.blend`, `art/Nat.blend`, `art/Teague.blend`, `art/Ines.blend`, `art/Wick.blend`, `art/Tobiah.blend`, `art/Jubal.blend`, `art/Hester.blend` and `art/Odell.blend`. Each file opens on the full mesh. Enable overlays to see the stick rig. Enable one LOD collection at a time to inspect the smaller meshes. Each Blender scene packs three 2048 × 2048 body maps. The Unreal face layer uses a separate image beside the scene. The cloth and skin share a single material. The Unreal material flips the green channel of the OpenGL normal map and uses occlusion, roughness and metalness in the red, green and blue channels of the linear mask.

| Actor | Original triangles | Near | Middle | Far | Height in game |
| --- | ---: | ---: | ---: | ---: | ---: |
| Captain Bray | 341,426 | 76,000 | 31,994 | 13,496 | 171 cm |
| Nat | 348,324 | 76,000 | 31,998 | 13,496 | 120 cm standing |
| Teague | 349,880 | 76,000 | 32,000 | 13,500 | 181 cm |
| Ines | 343,096 | 76,000 | 31,998 | 13,498 | 165 cm |
| Wick | 341,558 | 76,000 | 32,000 | 13,500 | 179 cm |
| Tobiah | 349,404 | 76,000 | 32,000 | 13,496 | 170 cm |
| Jubal | 349,892 | 76,000 | 32,000 | 13,500 | 189 cm |
| Hester | 346,142 | 76,000 | 31,998 | 13,500 | 162 cm |
| Odell | 349,904 | 76,000 | 32,000 | 13,498 | 181 cm |

A shared 187 cm import frame allows the body tracks to use the same bone names. The armature has 88 bones and the root object gives Unreal its 89th node. Nat has adjusted rest proportions and is scaled at runtime. Each mesh has one section and up to four normalized influences per vertex. The two lower LODs switch at screen sizes 0.41 and 0.18. UV seams and hard normals split some vertices in Unreal. See [levels.json](levels.json), [office_levels.json](office_levels.json), [well_levels.json](well_levels.json) and [pike_levels.json](pike_levels.json) for imported counts. The game poses the bodies in `World/LFFamilyPose.cpp`. It keeps interaction, shot and movement collision separate.

The nine GLBs are original Tripo H3.5 previews made from individual built-in ImageGen reference images. Jubal wears button-on suspenders. His reference was revised to remove the belt before generation. Both pairs of photographs were made separately with ImageGen. Use the chosen untouched three-person print in `art/T_Family.png` and the two-person print in `art/T_Pair.png`. The complete print has Bray's visible forearm leading to the hand on Nat's shoulder. The unedited input to that hand correction is only a reference. The Pike house uses `art/T_Pikes.png` and `art/T_Solo.png`. The framed print uses the same image as the inspection. Odell was modelled bareheaded so he can pass the work cap to Hester. The stitched cap comes from the [set kit](../Ferry/README.md). Keep its origin and peak aligned to the grips in `World/LFFamilyPose.cpp` if you change either rig.

The editable source files in `art/` stay in the local kit and are ignored by Git.

## Dialogue detail

[The nine faces](../../docs/specs/2026-12-29-12-the-nine-faces.md) describes the cast walk and the memory budget. Each `art/T_<name>_Face.png` is a separate 1254 × 1254 sRGB portrait made with ImageGen from that character’s frontal Blender albedo guide. Unreal builds it at 2048 × 2048 in BC7 with 12 streaming mip levels. The 2K build size is independent of the source resolution. The existing three body maps are unchanged.

`portraits.py` projects the face from pre-skinned position. The guides look from negative Blender Y, with Z up. They cover a 25.6 cm square centred at Z = 169 cm. Nat’s guide covers 30.72 cm at Z = 164.5 cm. All fits use a 1024-unit image grid. Tune the named profile for each face and check the front, both turns and the dialogue camera. The depth fade helps keep the extra colour off the hair, hat and back of the head. A separate mask softens the skin normal, sets the surface response and preserves contrast at the lids. The cloth and face still share one material section.

`art/closeups.npz` contains sparse corrective edits per LOD, including Wick’s jaw, Odell’s nose and the lower-face weights. `fit.py` checks the vertex coordinates and bone order before applying the edits. Refit them if a new reduction or bind pose changes the correspondence. `bindpose.py` restores the evaluated double-precision FBX link matrices for the adult and child templates. `verify.py` reads the edits back from the saved meshes. The source kit uses the same face fit at every distance.

Use the existing 76,000-triangle LOD0 for these shots. In `reduce.py`, the closest level protects the surface around the eyes, nose and mouth before simplification. Flatter parts of the costume give up some triangles. The two smaller meshes keep their distance settings. At the current camera distance, 1080p footage and matching 4K stills with roughly 152,000 triangles per actor showed a slightly smoother hat brim and little difference in the eyes or mouth. The denser test meshes stay outside the game.

The skin under Bray's eyes had small, highly reflective patches. The Blender material and Unreal import both raise minimum roughness to 0.52 inside a feathered area of the face UVs. Check the placement in `fit.py` and `family.py` if you repack the atlas. The hat badge and clothing keep their own highlights.

On approach, the game requests the full texture maps for four seconds and renews the request while the player stays near the speaker. The mesh uses LOD0 during a conversation and on the final approach in front of the actor. It returns to automatic selection outside that range. These distances and the pendant light settings live in `Rules/LFTuning.h`.

The town or fight director supplies one pose per frame. The mesh component ticks afterwards and retains the preceding pose for motion vectors. Calling `RefreshBoneTransforms` from the pose writer as well would overwrite that history. The camera marks the hard cuts into and out of the conversation or inspection and preserves history during the slow camera move.

## Rebuild and verify

Use a working copy of the offline kit. The scripts regenerate files, including Blender files, in that copy. The nine GLBs, template, four photographs, nine portrait sources and `art/closeups.npz` are in the offline kit. The template holds the rest skeleton alone. The Blender runs below start independent background sessions. The reduction step was tested with Python 3.12, NumPy and the meshoptimizer library supplied with Blender 5.2.2 LTS on this Mac. Set `MESHOPT_LIB` for another local library path.

```bash
cd SourceArt/Family
export LF_CAST=pike  # Groups are bar, office, well and pike.
BLENDER=/Applications/Blender.app/Contents/MacOS/Blender
"$BLENDER" -b --factory-startup --python-exit-code 1 --python gather.py
python3 reduce.py
"$BLENDER" -b --factory-startup --python-exit-code 1 --python fit.py
"$BLENDER" -b --factory-startup --python-exit-code 1 --python verify.py
```

The default group is `bar`. Repeat the sequence for each group you change. The last command also works by itself. It opens the actual saved files and checks the maps, armature attachment, number of LODs, triangles, edge pairing, winding, finite coordinates, weights and influence limits. The original GLBs supply the packed textures. The intermediate arrays, source scenes and the four binding reports under `art/` are local build products.

## Reimport

In a separate, empty Unreal 5.9 project named `Wharf`, put this directory under `SourceArt/Family` beside `Wharf.uproject`. Use a fresh scratch project for each group. Keep `portraits.py` beside `family.py`. The importer checks that `/Game/Family` is empty. From that project's root run the following.

```bash
UE="/Users/Shared/Epic Games/UE_5.9/Engine/Binaries/Mac/UnrealEditor-Cmd"
LF_CAST=pike "$UE" "$PWD/Wharf.uproject" -run=pythonscript -script="$PWD/SourceArt/Family/family.py" -EnablePlugins=PythonScriptPlugin,EditorScriptingUtilities -NullRHI -NoSound -Unattended -NoP4 -NoPythonPipInstall
```

For Hester and Odell, compare `Saved/family.json` with [pike_levels.json](pike_levels.json). Check both actor materials and the two photographs. The Pike group supplies 18 packages. Merge them into `Content/Family` alongside the existing groups. Run `Scripts/autoplay.sh pike -Seed=2 -LFPike` and the `bell` rehearsal with and without `-LFEyes`.

For Tobiah and Jubal, set `LF_CAST=well` and compare `Saved/family.json` with [well_levels.json](well_levels.json). Check the two materials, then merge the fourteen packages into `Content/Family`. The office group also has fourteen packages. For Ines and Wick, use `LF_CAST=office` and [office_levels.json](office_levels.json). For the bar, use `LF_CAST=bar` and compare with [levels.json](levels.json). Those 25 packages include both versions of the print. Keep the other groups’ packages in place. Run `Scripts/autoplay.sh well -Seed=2`, `Scripts/autoplay.sh wire -Seed=2`, `Scripts/autoplay.sh family -Seed=2` and `Scripts/autoplay.sh night-kill` one at a time. A motion or weapon change also needs `Scripts/autoplay.sh traversal -Seed=2`. See the [deck kit](../Ferry/README.md) for the frame, ink, crook, buckets and moving props.
