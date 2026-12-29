# Haldane's traversal tracks

The finished file is `Content/Gunslinger/Motion/Traversal.lfm`. The game reads it alongside `Haldane.lfm` through `Player/LFBodyClip.cpp`. The revolver still defaults to take B, with the same Cosindra and Rokoko arm takes. The 21 body tracks derive from Epic's Game Animation Sample already used for Haldane.

| Indices | Tracks |
| --- | --- |
| 0–8 | Crouch idle and eight directions |
| 9–11 | Forward-left, forward and forward-right sprint |
| 12–13 | Stand to crouch and crouch to stand |
| 14–18 | Standing and moving jump, fall, standing and moving landing |
| 19–20 | Two-hand vault from a stop and single-hand running vault |

While armed, Haldane uses the standing take and retains the gun in his right hand. The support hand, gun and holster follow the fitted pose. The body aligns to a rotated load while the player can still turn the camera. The runtime uses the world capsule for a jump and a swept path for the vault. The two measured root curves live in `Rules/LFTraversal.cpp`.

## Rebuild

The repository contains derived tracks and the extraction scripts. To repeat the export use a licensed local copy of Epic's Game Animation Sample with the UEFN mannequin, Manny Simple and the UEFN-to-UE5 retargeter. Work in a scratch copy with the project file named `GunslingerGASP.uproject`. Leave the `LowFerryMovement` content folder empty. Run these from the Low Ferry repository root. Set `SAMPLE` to that scratch copy and use a Python 3.12 environment with NumPy.

```bash
UE="/Users/Shared/Epic Games/UE_5.9/Engine/Binaries/Mac/UnrealEditor-Cmd"
"$UE" "$SAMPLE/GunslingerGASP.uproject" -run=pythonscript -script="$PWD/SourceArt/Motion/retarget.py" -EnablePlugins=PythonScriptPlugin,EditorScriptingUtilities -NullRHI -NoSound -Unattended -NoP4 -NoPythonPipInstall
python3 SourceArt/Motion/pack_traversal.py "$SAMPLE/Saved/LowFerryTraversal" "$SAMPLE/Saved/Traversal.lfm"
cmp "$SAMPLE/Saved/Traversal.lfm" Content/Gunslinger/Motion/Traversal.lfm
```

The export reads the bone order from the installed `Haldane.lfm` and samples local transforms at 30 Hz. The packer trims each take, aligns the gait phases, and writes pelvis translation and normalized rotations. A different version of the sample can change the source timing. Check the vault clearance, hand contact, sprint distance and crouched footfalls again after any change. Use `Scripts/autoplay.sh traversal -Seed=2` and `Scripts/autoplay.sh family -Seed=2` for the two consumers.
