"""Build Low Ferry upper-body tracks in Blender. Original FBXs remain outside the Unreal project.

blender -b --factory-startup --python-exit-code 1 -P Scripts/arm_motion.py -- --rokoko /path/to/Guns
blender -b --factory-startup --python-exit-code 1 -P Scripts/arm_motion.py -- --cosindra /path/to/Cowboy.fbx
"""
import argparse
import math
import struct
import sys
from pathlib import Path

import bpy
import numpy as np

MIXAMO = ('Hips', 'Neck', 'RightArm', 'LeftArm', 'RightForeArm', 'RightHand',
          'RightHandMiddle1', 'RightHandIndex1', 'RightHandIndex3')
MANNY = ('pelvis', 'neck_01', 'upperarm_r', 'upperarm_l', 'lowerarm_r', 'hand_r',
         'middle_01_r', 'index_01_r', 'index_03_r')


def read(path, names):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    scene = bpy.context.scene
    if not path.is_file() or path.suffix.lower() != '.fbx':
        raise ValueError('Expected the original FBX at ' + str(path))
    bpy.ops.import_scene.fbx(filepath=str(path.resolve()), use_anim=True, ignore_leaf_bones=False)
    for arm in scene.objects:
        if arm.type != 'ARMATURE' or not arm.animation_data or not arm.animation_data.action:
            continue
        bones = {b.name.split(':')[-1].lower(): b for b in arm.pose.bones}
        if all(n.lower() in bones for n in names):
            break
    else:
        raise ValueError('No suitable animated skeleton in ' + path.name)
    lo, hi = map(round, arm.animation_data.action.frame_range)
    if not 3 < hi - lo < 3000:
        raise ValueError('Check clip length')
    rows = []
    for frame in range(lo, hi + 1):
        scene.frame_set(frame)
        # Remove the animated travel and turn of the Manny root. No translation reaches the pawn.
        world = arm.matrix_world
        if names == MANNY and 'root' in bones:
            root = bones['root']
            world = world @ root.bone.matrix_local @ root.matrix.inverted()
        rows.append([tuple(world @ bones[n.lower()].head) for n in names])
    a = np.array(rows)
    scale = np.linalg.norm(a[:, 2] - a[:, 4], axis=1).mean()
    if not np.isfinite(a).all() or scale < 1e-6:
        raise ValueError('Invalid armature')
    print(path.name, len(rows), 'samples from frame', lo, 'at', scene.render.fps / scene.render.fps_base, 'fps')
    return a * (27.8 / scale)


def pitch(v):
    return np.degrees(np.arctan2(v[:, 2], np.linalg.norm(v[:, :2], axis=1)))


def features(a, high):
    hips, neck, shoulder, other, elbow, wrist, middle, index, tip = a.transpose(1, 0, 2)
    w = wrist - shoulder
    front = w[high].copy()
    front[2] = 0
    if np.linalg.norm(front) < 10:
        raise ValueError('Missing extended arm')
    front /= np.linalg.norm(front)
    right = np.cross(front, [0., 0., 1.])
    plane = shoulder - other
    yaw = np.degrees(np.unwrap(np.arctan2(-plane @ front, plane @ right)))
    palm = pitch(middle - wrist)
    return np.column_stack((w @ front, w @ right, w[:, 2], palm,
                            (elbow - shoulder) @ right, yaw, (neck - hips) @ front,
                            pitch(tip - index) - palm))


def residue(a):
    # Remove the changing aim and body heading between the two endpoint poses.
    return a - np.linspace(a[0], a[-1], len(a))


def arc(a, high):
    # Map the performer's reach to the fitted gun and shoulder. Keep the lead of
    # the wrist over the elbow and the small overshoot as the sights settle.
    raw = features(a, high)
    out = residue(raw)
    for i in (0, 2, 3):
        if abs(raw[-1, i] - raw[0, i]) > 8:
            t = (raw[:, i] - raw[0, i]) / (raw[-1, i] - raw[0, i])
        else:
            t = np.linspace(0, 1, len(raw))
        out[:, i] = np.clip(t if high == -1 else 1 - t, -0.08, 1.08)
    return out


def save(path, kind, clips):
    data = bytearray(struct.pack('<4sII', b'ARM1', kind, len(clips)))
    for clip in clips:
        if not 4 <= len(clip) <= 120 or not np.isfinite(clip).all() or abs(clip).max() > 180:
            raise ValueError('Unexpected channel value or clip size')
        data.extend(struct.pack('<I', len(clip)))
        data.extend(clip.astype('<f4').tobytes())
    path.parent.mkdir(parents=True, exist_ok=True)
    tmp = path.with_suffix('.partial')
    tmp.write_bytes(data)
    tmp.replace(path)
    print('Saved', path, [len(c) for c in clips])


def rokoko(folder, target):
    heavy = read(folder / 'Pistol_Heavy_mixamo.fbx', MIXAMO)
    fight = read(folder / 'PistolFight_mixamo.fbx', MIXAMO)
    if (len(heavy), len(fight)) != (1612, 723):
        raise ValueError('Expected the 24 fps Rokoko free pack, with unmodified frame ranges')
    lift = arc(heavy[1196:1219], -1)
    lower = arc(heavy[535:557], 0)
    fire = residue(features(fight[328:338], 0))
    if not (fire[:, 0].min() < -8 and fire[:, 3].max() > 12):
        raise ValueError('Unexpected recoil')
    save(target / 'Rokoko.lfarm', 1, (lift, lower, fire))


def cosindra(path, target):
    a = read(path, MANNY)
    if not 40 <= len(a) <= 54:
        raise ValueError('Expected the 47-frame Cowboy Quick Draw on UE5 Manny')
    arm = a[:, 5] - a[:, 2]
    length = np.linalg.norm(arm[:, :2], axis=1)
    if length[-8:].max() < 30:
        raise ValueError('Right arm does not finish extended')
    end = int(np.argmax(length[len(a) // 2:]) + len(a) // 2)
    # Match the palm nearest the right hip to Haldane's first moment of contact.
    right = a[:, 2] - a[:, 3]
    belt = a[:, 0] + 0.48 * right + np.array([0, 0, 10])
    touch = int(np.argmin(np.linalg.norm(a[:end - 4, 5] - belt[:end - 4], axis=1)))
    if arm[end, 2] - arm[touch, 2] < 14:
        raise ValueError('Check the source draw and facing')
    reach = max(0, touch - 10)
    draw = a[touch:end + 1]
    print('Contact, extension indices', touch, end)
    # Pre-contact shoulder and elbow motion. Normalise the hand approach by its actual travel.
    lead = a[reach:touch + 1]
    if len(lead) < 4:
        lead = np.repeat(a[touch:touch + 1], 4, axis=0)
    dist = np.linalg.norm(lead[:, 5] - lead[-1, 5], axis=1)
    approach = residue(features(np.concatenate((lead, a[end:end + 1])), -1)[:-1])
    approach[:, 0] = np.clip(1 - dist / dist[0], 0, 1) if dist[0] > 3 else np.linspace(0, 1, len(lead))
    # Only the progress of the hand, elbow and torso matter before contact. Keep
    # the stowed weapon fixed, with no wrist or barrel travel in the lead clip.
    approach[:, [1, 2, 3, 7]] = 0
    save(target / 'Cosindra.lfarm', 2, (approach, arc(draw, -1)))


if __name__ == '__main__':
    cli = argparse.ArgumentParser()
    source = cli.add_mutually_exclusive_group(required=True)
    source.add_argument('--rokoko', type=Path)
    source.add_argument('--cosindra', type=Path)
    cli.add_argument('--out', type=Path, default=Path(__file__).resolve().parents[1] / 'Content/Gunslinger/Motion')
    args = cli.parse_args(sys.argv[sys.argv.index('--') + 1:])
    if args.rokoko:
        rokoko(args.rokoko, args.out)
    else:
        cosindra(args.cosindra, args.out)
