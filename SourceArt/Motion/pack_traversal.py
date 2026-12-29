"""Build Traversal.lfm from the 30 Hz local-space export of Epic's Game Animation Sample.
Run with a scratch motion directory. Only Haldane's derived game tracks go in Content.
"""

import argparse
import json
import struct
from pathlib import Path

import numpy as np


def build(source, output):
    names = []
    tracks = []

    def read(clip):
        doc = json.loads((source / f"LF_M_Neutral_{clip}.json").read_text())
        if not names:
            names.extend(doc["bones"])
        assert names == doc["bones"] and names[1] == "pelvis"
        return np.asarray(doc["rows"], dtype=np.float32)

    def add(track, stride=0):
        assert np.isfinite(track).all()
        assert np.allclose(np.linalg.norm(track[:, :, 3:], axis=2), 1, atol=0.001)
        tracks.append((track, stride))

    add(read("Crouch_Idle_Loop")[:-1])
    # Offsets from the first harmonic of the forward separation between the boots.
    # Each directional loop spans four complete strides, as in Haldane.lfm.
    for mode, directions, offsets, strides in (
        (
            "Crouch",
            "F FR RR BR B BL LL FL",
            [1, 1, 1, 1, 2, 1, 1, 1],
            [189, 192, 192, 159, 159, 165, 182, 179],
        ),
        ("Sprint", "FL F FR", [-2, -2, -2], [319, 312, 318]),
    ):
        for d, offset, stride in zip(directions.split(), offsets, strides, strict=True):
            frames = read(f"{mode}_Loop_{d}")[:-1]
            add(np.roll(frames, -offset, axis=0), stride)

    # Trim the long holds, run-ups and off-the-ledge tails. Capsule physics supplies
    # displacement. The two vault root curves are warped to the chosen load in LFTraversal.
    add(read("Transition_Stand_to_Crouch")[2:24])
    add(read("Transition_Crouch_to_Stand")[:19])
    add(read("Jump_F_Start_Stand_Lfoot")[8:40])
    add(read("Jump_F_Start_Run_Lfoot")[5:36])
    add(read("Jump_Loop_Fall")[:-1])
    add(read("Jump_F_Land_Stand_Light_Lfoot")[15:36])
    add(read("Jump_F_Land_Run_Light_Lfoot")[15:29])
    add(read("Traversal_Vault_1_0_stand_F_Lfoot")[:28])
    add(read("Traversal_Vault_1_0_run_F_Lfoot")[20:42])
    assert len(tracks) == 21
    with output.open("wb") as f:
        f.write(struct.pack("<4sii", b"LFM1", len(names), len(tracks)))
        for name in names:
            f.write(struct.pack("<32s", name.encode("ascii")))
        for track, stride in tracks:
            f.write(struct.pack("<if", len(track), stride))
            f.write(track[:, 1, :3].astype("<f4").tobytes())
            f.write(track[:, :, 3:].astype("<f4").tobytes())


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("source", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    build(args.source, args.output)
