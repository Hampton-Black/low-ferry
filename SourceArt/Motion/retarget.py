"""Run in a scratch copy of Game Animation Sample with its UE5 mannequin retargeter."""

import json
import struct
from pathlib import Path

import unreal as u

project = Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir())).resolve()
if Path(u.Paths.get_project_file_path()).stem != "GunslingerGASP":
    raise RuntimeError("Run only in a scratch project named GunslingerGASP.")
out = project / "Saved" / "LowFerryTraversal"
out.mkdir(exist_ok=True, parents=True)
destination = "/Game/LowFerryMovement"
lib = u.EditorAssetLibrary
if lib.list_assets(destination):
    raise RuntimeError(f"Use a clean sample copy. {destination} is already occupied.")

# The existing derived idle has exactly the order used by Haldane in the game.
game = Path(__file__).resolve().parents[2]
with (game / "Content/Gunslinger/Motion/Haldane.lfm").open("rb") as f:
    magic, count, _ = struct.unpack("<4sii", f.read(12))
    assert magic == b"LFM1" and count == 89
    names = [f.read(32).split(b"\0", 1)[0].decode("ascii") for _ in range(count)]

source = u.load_asset("/Game/Characters/UEFN_Mannequin/Meshes/SKM_UEFN_Mannequin")
target = u.load_asset("/Game/Characters/UE5_Mannequins/Meshes/SKM_Manny_Simple")
rig = u.load_asset("/Game/Characters/UE5_Mannequins/Rigs/RTG_UEFN_to_UE5_Mannequin")
assert source and target and rig
clips = [
    "Idle/M_Neutral_Crouch_Idle_Loop",
    "Crouch/M_Neutral_Transition_Stand_to_Crouch",
    "Crouch/M_Neutral_Transition_Crouch_to_Stand",
    "Jump/M_Neutral_Jump_Loop_Fall",
]
clips.extend("Crouch/M_Neutral_Crouch_Loop_" + side for side in "F FR RR BR B BL LL FL".split())
clips.extend("Sprint/M_Neutral_Sprint_Loop_" + side for side in "F FR FL".split())
clips.extend(
    "Jump/M_Neutral_Jump_F_" + take + "_Lfoot"
    for take in ("Start_Stand", "Start_Run", "Land_Stand_Light", "Land_Run_Light")
)
clips.extend(
    "Traversal/Vault/M_Neutral_Traversal_Vault_1_0_" + take + "_F_Lfoot" for take in ("stand", "run")
)
inputs = [lib.find_asset_data("/Game/Characters/UEFN_Mannequin/Animations/" + c) for c in clips]
assert len(inputs) == 21 and all(item.is_valid() for item in inputs)
batch = u.IKRetargetBatchOperationInputs()
batch.assets_to_retarget = inputs
batch.source_mesh = source
batch.target_mesh = target
batch.ik_retarget_asset = rig
batch.prefix = "LF_"
batch.target_path = destination
batch.include_referenced_assets = False
batch.overwrite_existing_files = False
outputs = u.IKRetargetBatchOperation.run_batch_retarget(batch)
assert len(outputs) == len(clips)
options = u.AnimPoseEvaluationOptions()
options.set_editor_property("optional_skeletal_mesh", target)
options.set_editor_property("extract_root_motion", False)
options.set_editor_property("incorporate_root_motion_into_pose", False)


def local_sample(pose, name):
    local = u.AnimPoseExtensions.get_bone_pose(pose, name, u.AnimPoseSpaces.LOCAL)
    t, q = local.translation, local.rotation
    return [t.x, t.y, t.z, q.x, q.y, q.z, q.w]


for item in outputs:
    clip = item.get_asset()
    seconds = clip.get_play_length()
    intervals = round(30 * seconds)
    rows = []
    for i in range(intervals + 1):
        pose = u.AnimPoseExtensions.get_anim_pose_at_time(clip, seconds * i / intervals, options)
        rows.append([local_sample(pose, name) for name in names])
    payload = dict(name=clip.get_name(), secs=seconds, bones=names, rows=rows)
    (out / (clip.get_name() + ".json")).write_text(json.dumps(payload))
u.log(f"Low Ferry wrote {len(outputs)} motion tracks to {out}")
