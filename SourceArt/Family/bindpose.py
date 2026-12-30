"""Keep the FBX bind pose consistent with the evaluated skeleton at import.

Reapply reference matrices evaluated at double precision for the two local
templates. Blender writes some of the links from single-precision transforms.
Small round-off differences accumulate along the finger chains.
"""

from io_scene_fbx import encode_bin, parse_fbx
import numpy as np


def one(parent, kind):
    item, = (child for child in parent.elems if child.id == kind)
    return item


def matrix(element):
    return np.asarray(element.props[0]).reshape(4, 4).T


def rebuild(item, replacements):
    # Blender's FBX reader and writer have separate node types.
    kinds = {
        "Y": "int16", "B": "bool", "Z": "int8", "C": "char", "I": "int32",
        "L": "int64", "F": "float32", "D": "float64", "S": "string", "R": "bytes",
        "f": "float32_array", "i": "int32_array", "l": "int64_array",
        "d": "float64_array", "c": "byte_array", "b": "bool_array",
    }
    output = encode_bin.FBXElem(item.id)
    for prop, kind in zip(item.props, item.props_type):
        getattr(output, "add_" + kinds[chr(kind)])(replacements.get(id(item), prop))
    output.elems.extend(rebuild(child, replacements) for child in item.elems)
    return output


def finish(path, reference):
    scene, version = parse_fbx.parse(str(path))
    objects = one(scene, b"Objects")
    pose = [child for child in one(objects, b"Pose").elems if child.id == b"PoseNode"]
    assert len(pose) == len(reference) == 90
    nodes = {one(entry, b"Node").props[0]: i for i, entry in enumerate(pose)}
    connections = one(scene, b"Connections")
    mesh = matrix(one(pose[0], b"Matrix"))
    assert np.allclose(mesh, reference[0], rtol=0, atol=1e-7)
    updated = {}
    for cluster in objects.elems:
        if cluster.id != b"Deformer" or cluster.props[-1] != b"Cluster":
            continue
        key, = (c.props[1] for c in connections.elems if c.props[0] == b"OO" and c.props[2] == cluster.props[0])
        index = nodes[key]
        current = one(pose[index], b"Matrix")
        bind = reference[index]
        if not np.allclose(matrix(current), bind, rtol=0, atol=.0003):
            raise ValueError(f"{path.stem} needs a new reference for bone {index}")
        link = one(cluster, b"TransformLink")
        assert np.array_equal(matrix(current), matrix(link))
        updated[id(current)] = updated[id(link)] = np.ascontiguousarray(bind.T).ravel()
        updated[id(one(cluster, b"Transform"))] = np.ascontiguousarray(np.linalg.solve(bind, mesh).T).ravel()
    assert len(updated) == 88 * 3
    encode_bin.write(str(path), rebuild(scene, updated), version)
