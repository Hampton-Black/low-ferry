# The ferry, town and laundromat

The game loads the finished packages in `Content/Ferry`. The tools here are for changing the art. You can run Low Ferry without Blender, Python, a download or a generation service.

## Editing the deck

Open `look/Low_Ferry.blend` in Blender 5.2.2 LTS. Choose **01 Afterglow** for the approach or **02 Blue hour** for the fight. Numpad 0 enters the camera. Use the Rendered viewport or F12 to see the lamps. The opening solid view shows per-corner weathering. Six cameras and two lighting setups share 18 packed surface maps. The full kit also packs the chosen family photograph. Select **Evening watch** for the bar or **Family photograph** for the frame. The two scenes share mesh data. The file contains the set only. Unreal supplies Haldane, the other people and the moving shot effects.

Each of the 37 deck meshes has its local origin at its in-game placement or pivot. Cover has linked copies. A unit is one centimetre. Blender Y is reversed relative to the Unreal layout. The FBX files export the original at its local origin, before placement and instancing. Preserve the **Grain** UVs, linear **Weather** corner colours and material slot names. **Scuff** on the planking is a second UV set for the single wear map. The normal maps use DirectX green in Unreal. The Blender materials invert that channel at the node.

`art/parts.json` records the local bounds, reference placement, triangle count, material slots, maps and surface parameters. To change an existing shape, export its local mesh and reimport the corresponding package in Unreal. The generator will overwrite hand edits to generated files on its next run. Keep working copies of custom changes or change the generator itself.

The gameplay layout lives in `Source/LowFerry/Rules/LFDeckLayout.cpp`. The cosmetic meshes have no collision. Each wall light by the saloon door has a camera-only box so the shade cannot fill the view while aiming down the deck. Test the sight lines again if you change the bell, lamp, winch, anchor chain, cover, rails or the gangway. The original collision volumes still stop the camera and player.

The saloon generator in `blender/saloon.py` builds both sides of `SM_Backbar`. Check the end grain beside the photograph, the back of the shelves and the cupboard doors from the service aisle. In the dressed set the original counter and shelf boxes still block movement and the camera, but only the timber should be visible. Run `Scripts/autoplay.sh family -Seed=2` from the project root to test both blockers.

## Editing the telegraph office

Open `look/Telegraph.blend` for the first visit in [The wire](../../docs/specs/2026-12-28-09-the-wire.md). Four cameras cover the counter, the spring wire, the key and the staff side. The office uses the deck's materials. Its 16 meshes total 107,049 triangles across the shop and one machine, including the parts hidden on arrival. See `art/office.json` for each local origin and material slot.

- Hide `SM_OfficeInk` to see the blank form. The header, pin, folds and other wires belong to `SM_OfficeBoard`. Only the writing, date, paid stamp and signature should vanish.
- The stock, wall beyond and door leaf are separate. To see the open closet hide `SM_OfficeStock`, show `SM_OfficeBeyond` and swing the leaf around its hinge. In Unreal the original wall and door handle collision.
- The lever rotates about its cross pin. The same gesture moves Ines's hand and the stack. The loose blank sheet (`SM_OfficeDraft`) appears under Wick's hand after a return.
- `SM_OfficeBelt` is hidden in the Blender view. The game parents it to the third drum in the laundromat. Its local origin is the axle.

## Editing the public well

Open `look/Well.blend` for the first visit in [The well](../../docs/specs/2026-12-29-10-the-well.md). Five cameras cover the street, chain, copper patch, handle and gate. The set has 18 packed texture maps. `art/well.json` records 25 meshes with 115,509 triangles in total, including the alternate states and the laundromat pieces. The preview ground is excluded from the export.

- For the open well, hide `SM_WellLocked` and show `SM_WellLoose`. For the dry row hide `Damp`, `Water` and `Trail` and show `Dry`. Keep the hoops in place. For the returned row use `Damp`, `Trail`, `Full` and `Overflow` in place of the original wet row. These names all have the `SM_Well` prefix.
- The rope scales down from the spindle. The bail and load rise together. Only the bucket tips. The component origins and hand targets in `World/LFWellSet.cpp` depend on the export positions. The Blender file shows the parts at rest. In Unreal the handle drives the wrist and the trough fills before the stream appears.
- The liquid surface reflects light in the pail. `M_Trickle` uses translucent highlights moving down the spill. The small droplets, ripples and streams are animated meshes and materials. `M_Damp` shares the ground coordinates to preserve the cracks under the wet areas.
- The ash crook, fourth drum and its copper-patched load are hidden in the opening view. The game places the crook under Tobiah’s right hand. The fourth machine keeps its collision box behind the recessed shell.
- `S_WellCreak` uses wood, leather and light metal. `S_WellDrip` and `S_WellPour` use filtered noise and short rising tones. All three are mono at 48 kHz. Compare the offline mix and the frames with `LF_AUDIO=1 Scripts/autoplay.sh well -LFWell -Seed=2` from the project root.

## Editing the Pike house

Open `look/Pike.blend` for [The two lamps](../../docs/specs/2026-12-29-11-the-two-lamps.md). The six cameras cover the road, open window, lamp, threshold, five stitches and portrait. The set uses the deck’s surface library. Use the material menu on `SM_PikePrint` to switch between **Sunday at the photographer** and **Hester alone** in the packed copy. To pack both materials on a rebuild, keep `T_Pikes.png` and `T_Solo.png` in `../Family/art`. The Unreal portraits are separate assets in the [cast kit](../Family/README.md).

- `art/pike.json` records 85,214 triangles across 12 meshes. The patched work cap accounts for 2,844. Its placement in Blender shows the stitching. In Unreal the head, handoff and second machine each place an instance. Preserve the local origin when changing the crown or peak.
- `blender/pike.py`, `mending.py` and `work_cap.py` generate the structure, workroom and cap. The brass, chimney and flame have separate pivots. The flame moves above the wick and the brass turns in Hester’s hand. Keep the shade clear of the inspection camera.
- `SM_Shore` omits the old siding at this address. Use the current shore mesh with both the Pike house and street sets. Collision for the new doorway, sash and furniture belongs to `World/LFTown.cpp`. Run the `pike` rehearsal to check both visits and the `bell` rehearsal for the shot. Use `-LFOtherLine` on the first or `-LFEyes` on the second for the variants.
- The sounds are local CC0 foley and filtered noise. `S_PikeWick` marks the touch on the lamp. `S_PikeBrim` is common to both homecomings. `S_PikeCap` follows the cloth to the table and `S_PikeSeat` marks the seat taking weight. Each file is mono at 48 kHz. To log the contacts, use `LF_AUDIO=1 Scripts/autoplay.sh pike -LFPike -Seed=2 '-LogCmds=LogLowFerry Verbose'`.

## Editing the street and laundromat

Open `look/Street.blend` for [The last door](../../docs/specs/2026-12-30-14-the-last-door.md). Cameras 01–04 cover the booth, sign and supper house. Cameras 05–07 face the three shops. Cameras 08–10 take you through the coin laundry. Camera 11 looks across the stranded skiff. `SM_StudyGround` is a removable shadow catcher for the Blender views. In Unreal the basin supplies the ground.

- `art/street.json` contains 25 mesh exports and 256,002 triangles across all alternatives. Only one of the six population numbers appears at a time. The four drums instance the same dial and paddle. `SM_WellDrum` comes from the well kit. The cap, belt and pail come from their original sets. Only the coat is new here.
- `blender/landing.py` builds the grille, booth, hinged door, chain, light beyond and sign. For the return, hide `SM_StreetLock`, show `SM_StreetDusk` and swing `SM_StreetLeaf` about its hinge. Swap `SM_StreetPop9` for one of the other numerals. Keep exactly one visible. Change both viewport and render visibility.
- `supper.py` builds the porch, room and table. Show `SM_StreetWatcher` for the other line. `shops.py` and `skiff.py` share the roadside meshes. `washroom.py` builds the coin laundry, with `washer.py` supplying the shared body. The dial stays level and the paddle and load turn together about the drum axis.
- Use the current deck build alongside the street. `SM_Shore` now has 41,276 triangles. An older version includes overlapping facades and roofs. The office still uses its original shore trim. The placement, lights and state changes live in `World/LFStreetSet.cpp`. `World/LFTown.cpp` owns collision, interaction points, hinges and axles.
- The three new material packages are `M_Enamel`, `M_Nickel` and `M_Letterpress`. They use vertex colour and existing maps. The street adds no texture downloads. The two scripts named `landing.py` have different jobs. The file under `blender/` models the booth and sign. The file under `unreal/` imports all five kits.

## Rebuilding from source

The local `SourceArt/Ferry` kit includes five packed Blender files, the exact original inputs, 115 FBXs, 21 textures and 28 waves. These larger files are ignored by Git. The source scripts, manifests and finished Unreal packages are intended to travel with the project. The normal game build does not run an art build.

Run the following from this directory in a fresh working copy. The first command checks the 53 original inputs and license files without using the network. On a Git-only checkout use `python3 restore_inputs.py --download` first. This fetches missing files from the URLs in `sources.json`, verifies their SHA-256 digests and leaves edited files alone. If a provider changes a file, use the original from the offline kit.

```bash
python3 restore_inputs.py
BLENDER=/Applications/Blender.app/Contents/MacOS/Blender
"$BLENDER" -b --factory-startup --python-exit-code 1 --python blender/sky.py
"$BLENDER" -b --factory-startup --python-exit-code 1 --python blender/weather.py
"$BLENDER" -b --factory-startup --python-exit-code 1 --python blender/make.py
LF_OFFICE=1 "$BLENDER" -b --factory-startup --python-exit-code 1 --python blender/make.py
LF_WELL=1 "$BLENDER" -b --factory-startup --python-exit-code 1 --python blender/make.py
LF_PIKE=1 "$BLENDER" -b --factory-startup --python-exit-code 1 --python blender/make.py
LF_STREET=1 "$BLENDER" -b --factory-startup --python-exit-code 1 --python blender/make.py
```

With `../Family/art/T_Family.png` beside the deck kit, the Blender scene shows the original selected print. Without that optional input the frame has a plain inset. Unreal uses the two versions imported by the [family kit](../Family/README.md). The glass of bourbon starts hidden. Show `SM_Bourbon` in the Blender Outliner to preview it.

The first `make.py` run builds `look/Low_Ferry.blend` and the deck meshes in `art/`. The second builds `look/Telegraph.blend`, its manifest and the office meshes. The third builds `look/Well.blend`, `art/well.json` and the well meshes. The fourth builds `look/Pike.blend`, `art/pike.json` and the house meshes. The fifth builds `look/Street.blend`, `art/street.json` and the street meshes. Each runs in a new background scene. The modelling scripts share the helpers and seeded random stream in `make.py`. Run them through the entry point. A matching `parts.json` is more useful than comparing FBX files byte for byte because the exporter includes timestamps.

For sound, use Python 3.12 with the packages in `sound/requirements.txt` in a separate environment. Run `python3 sound/design.py`. It prints the duration and level of each effect, then writes 16-bit PCM to `sound/render/`. Air and Pulse are crossfaded loops. The sound build has no network calls.

## Recreating the Unreal packages

The launch scripts use the existing packages. The two import scripts are for rebuilding the kit in an **empty Unreal 5.9 project named Wharf**. They are guarded against writing into Low Ferry. In the scratch project, use this folder as `SourceArt/Ferry` beside `Wharf.uproject`, with the art, raw assets and rendered sounds in place. From the scratch project root on this Mac run the following one command at a time.

```bash
UE="/Users/Shared/Epic Games/UE_5.9/Engine/Binaries/Mac/UnrealEditor-Cmd"
"$UE" "$PWD/Wharf.uproject" -run=pythonscript -script="$PWD/SourceArt/Ferry/unreal/landing.py" -EnablePlugins=PythonScriptPlugin,EditorScriptingUtilities -NullRHI -NoSound -Unattended -NoP4 -NoPythonPipInstall
LF_OFFICE=1 "$UE" "$PWD/Wharf.uproject" -run=pythonscript -script="$PWD/SourceArt/Ferry/unreal/landing.py" -EnablePlugins=PythonScriptPlugin,EditorScriptingUtilities -NullRHI -NoSound -Unattended -NoP4 -NoPythonPipInstall
LF_WELL=1 "$UE" "$PWD/Wharf.uproject" -run=pythonscript -script="$PWD/SourceArt/Ferry/unreal/landing.py" -EnablePlugins=PythonScriptPlugin,EditorScriptingUtilities -NullRHI -NoSound -Unattended -NoP4 -NoPythonPipInstall
LF_PIKE=1 "$UE" "$PWD/Wharf.uproject" -run=pythonscript -script="$PWD/SourceArt/Ferry/unreal/landing.py" -EnablePlugins=PythonScriptPlugin,EditorScriptingUtilities -NullRHI -NoSound -Unattended -NoP4 -NoPythonPipInstall
LF_STREET=1 "$UE" "$PWD/Wharf.uproject" -run=pythonscript -script="$PWD/SourceArt/Ferry/unreal/landing.py" -EnablePlugins=PythonScriptPlugin,EditorScriptingUtilities -NullRHI -NoSound -Unattended -NoP4 -NoPythonPipInstall
"$UE" "$PWD/Wharf.uproject" -run=pythonscript -script="$PWD/SourceArt/Ferry/unreal/audio.py" -EnablePlugins=PythonScriptPlugin,EditorScriptingUtilities -NullRHI -NoSound -Unattended -NoP4 -NoPythonPipInstall
```

Check the bounds and the final `SUCCESS` in `Saved/import.txt` after each mesh import because each run replaces the report. Check `Saved/audio.txt` for `SUCCESS` as well. There should be 194 packages under `Content/Ferry` in the scratch project. The scripts keep existing packages, so use an empty scratch content folder for a fresh build. They import linear colour, preserve normals and tangents, skip automatic collision and bind materials by slot name. Review packages in the scratch project before bringing changes over to Low Ferry.

## Sources and permissions

The geometry, placement, lettering layout, wear map, sky treatment, lighting, synthesized effects and sound mixes were made for Low Ferry. The following licenses apply to the source materials listed here.

| Source | Contributor | Use |
| --- | --- | --- |
| [Rough Wood](https://polyhaven.com/a/rough_wood) | Rob Tuytel | Deck, structural timbers and lettering |
| [Weathered Peeling Timber](https://polyhaven.com/a/weathered_peeling_timber) | Dimitrios Savva | Peeling paint on the hull, saloon and trim |
| [Rusty Iron](https://polyhaven.com/a/rusty_iron) | Amal Kumar | Weathered iron, brass and fittings |
| [Hessian 230](https://polyhaven.com/a/hessian_230) | colormass and Rico Cilliers | Rope, sackcloth and the pennant |
| [Dry Ground 01](https://polyhaven.com/a/dry_ground_01) | Rob Tuytel | Lakebed and mesas |
| [Rock 05](https://polyhaven.com/a/rock_05) | Rob Tuytel | Well masonry and footstones |
| [Wasteland Clouds](https://polyhaven.com/a/wasteland_clouds_puresky) | Sergej Majboroda and Jarod Guest | Open sky |
| [The Sky Is On Fire](https://polyhaven.com/a/the_sky_is_on_fire) | Greg Zaal | Low cloud at sunset |
| [Kalam Regular](https://raw.githubusercontent.com/google/fonts/main/ofl/kalam/METADATA.pb) | Indian Type Foundry | Handwriting in the open log and on telegrams |
| [Rye Regular](https://github.com/google/fonts/tree/main/ofl/rye) | Sorkin Type Co | Mesh lettering |
| [Impact Sounds](https://kenney.nl/assets/impact-sounds) and [RPG Audio](https://kenney.nl/assets/rpg-audio) | Kenney | Wood, boots, metal, cloth, latch, glass, telegraph contacts, windlass and Pike room sounds |
| [Elbe ferry at Sandau](https://freesound.org/people/miguelstar2/sounds/198470/) | miguelstar2 | A short mechanical sound in the winch release and chain |
| [Ship bell](https://freesound.org/people/Sojan/sounds/353233/) | Sojan | Two pitched layers under the synthesized bronze bell |
| [Chain](https://freesound.org/people/egomassive/sounds/536737/) | egomassive, with source sounds by Ani_Music and Metrostock99 | Anchor chain and winch tail |

The eight [Poly Haven assets](https://polyhaven.com/license) and the listed Kenney and Freesound recordings are [CC0](https://creativecommons.org/publicdomain/zero/1.0/). The Kenney files came from the [CC0 Sounds archive](https://cc0-sounds.exi.software/collection/kenney_impactsounds/). The Freesound source files in the kit are the public high-quality previews. See the manifest for exact URLs.

Rye is © 2011 Sorkin Type Co with Reserved Font Name “Rye”, distributed under the [SIL Open Font License 1.1](https://github.com/google/fonts/blob/main/ofl/rye/OFL.txt). The original font and its full license travel together in `raw/fonts`. The game only uses the converted letter outlines.

Kalam is © 2014 Indian Type Foundry and is distributed under the [SIL Open Font License 1.1](https://raw.githubusercontent.com/google/fonts/main/ofl/kalam/OFL.txt). The offline kit includes the original font and its license in `raw/fonts`. The ledger and wires use converted outlines.
