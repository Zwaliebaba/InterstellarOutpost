#!/usr/bin/env python3
"""Convert a PIE model (and an optional ANI animation) to a glTF 2.0 file.

PIE is the Interstellar Outpost / Warzone-lineage 3D model format parsed by
``Neuron/Imdload.cpp``. ANI files are the JSON animation scripts in
``Assets/Anims/`` parsed by ``Neuron/Anim.cpp`` (``anim_LoadFromBuffer``).

Output is a glTF 2.0 file (``.gltf`` JSON) plus a side-car binary buffer
(``.bin``). glTF imports natively into Blender and other DCC tools, so the
intermediate is genuinely editable; see FORMAT_MAPPING.md for the full
field-by-field mapping rationale.

Usage:
    python pie2gltf.py model.pie [animation.json] [-o out.gltf]
"""

import argparse
import json
import math
import os
import struct
import sys

# ---- PIE flag bits (see Neuron/imd.h, Neuron/rendmode.h) ------------------
IV_IMD_XTEX = 0x00000200       # model header: a texture page is referenced
POLY_TEX = 0x00000200          # polygon has per-vertex texture coordinates
POLY_TEXANIM = 0x00004000      # polygon carries a texture-animation block

# ANI engine constants (Neuron/maxpidef.h, Neuron/Anim.cpp). Rotation reduces
# to (ANI value / 1000) degrees; scale and position both divide by 1000.
INT_SCALE = 1000.0

# glTF enum constants.
GLTF_FLOAT = 5126
GLTF_USHORT = 5123
GLTF_UINT = 5125
ARRAY_BUFFER = 34962
ELEMENT_ARRAY_BUFFER = 34963
MODE_TRIANGLES = 4


def _f32(value):
    """Round a float to the float32 value that will actually be stored."""
    return struct.unpack("<f", struct.pack("<f", value))[0]


# ==========================================================================
# PIE parsing
# ==========================================================================

class PieLevel:
    def __init__(self):
        self.points = []      # list of (x, y, z) ints
        self.polys = []       # list of dicts: flags, indices, uvs, texanim
        self.connectors = []  # list of (x, y, z) ints


class PieModel:
    def __init__(self):
        self.version = 2
        self.type_flags = 0
        self.texture = None   # (filename, width, height) or None
        self.levels = []


def _consume_bsp(tokens, pos, node_count):
    """Skip a BSP block. Each node is: leftlink, fwd-list..-1, back-list..-1,
    rightlink (see Neuron/Imdload.cpp _imd_load_bsp)."""
    for _ in range(node_count):
        pos += 1
        while int(tokens[pos]) != -1:
            pos += 1
        pos += 1
        while int(tokens[pos]) != -1:
            pos += 1
        pos += 1
        pos += 1
    return pos


def parse_pie(path):
    with open(path, "r", encoding="utf-8", errors="replace") as handle:
        tokens = handle.read().split()

    model = PieModel()
    pos = 0

    def take():
        nonlocal pos
        value = tokens[pos]
        pos += 1
        return value

    if take().upper() not in ("PIE", "IMD"):
        raise ValueError("%s: not a PIE file" % path)
    model.version = int(take())

    if take().upper() != "TYPE":
        raise ValueError("%s: expected TYPE directive" % path)
    model.type_flags = int(take(), 16)

    if model.type_flags & IV_IMD_XTEX:
        directive = take().upper()
        if directive == "TEXTURE":
            take()  # texture page index (unused)
            name_parts = []
            while "." not in tokens[pos]:
                name_parts.append(take())
            name_parts.append(take())          # final token holding ".ext"
            model.texture = (" ".join(name_parts), int(take()), int(take()))
        elif directive == "NOTEXTURE":
            take(); take(); take(); take()
        else:
            raise ValueError("%s: expected TEXTURE directive" % path)

    if take().upper() != "LEVELS":
        raise ValueError("%s: expected LEVELS directive" % path)
    level_count = int(take())

    for _ in range(level_count):
        if take().upper() != "LEVEL":
            raise ValueError("%s: expected LEVEL directive" % path)
        take()  # level index

        level = PieLevel()

        if take().upper() != "POINTS":
            raise ValueError("%s: expected POINTS directive" % path)
        for _ in range(int(take())):
            level.points.append((int(take()), int(take()), int(take())))

        if take().upper() != "POLYGONS":
            raise ValueError("%s: expected POLYGONS directive" % path)
        for _ in range(int(take())):
            flags = int(take(), 16)
            n = int(take())
            indices = [int(take()) for _ in range(n)]
            texanim = None
            if flags & POLY_TEXANIM:
                texanim = [int(take()) for _ in range(4)]
            uvs = []
            if flags & POLY_TEX:
                for _ in range(n):
                    uvs.append((int(take()), int(take())))
            level.polys.append({"flags": flags, "indices": indices,
                                 "uvs": uvs, "texanim": texanim})

        while pos < len(tokens) and tokens[pos].upper() in ("CONNECTORS",
                                                            "BSP"):
            directive = take().upper()
            count = int(take())
            if directive == "CONNECTORS":
                for _ in range(count):
                    level.connectors.append(
                        (int(take()), int(take()), int(take())))
            else:
                pos = _consume_bsp(tokens, pos, count)

        model.levels.append(level)

    return model


# ==========================================================================
# ANI parsing
# ==========================================================================

class AniTrack:
    def __init__(self, name):
        self.name = name
        self.frames = []   # list of dicts: frame, pos, rot, scale


class AniData:
    def __init__(self):
        self.kind = "none"
        self.model = ""
        self.frame_count = 0
        self.frame_rate = 1
        self.tracks = []
        self.frame_levels = []


def _read_states(states):
    frames = []
    for state in states:
        frames.append({
            "frame": int(state["frame"]),
            "pos": [int(v) for v in state["pos"]],
            "rot": [int(v) for v in state["rotation"]],
            "scale": [int(v) for v in state["scale"]],
        })
    return frames


def parse_ani(path):
    with open(path, "r", encoding="utf-8") as handle:
        root = json.load(handle)

    ani = AniData()
    ani.kind = root["type"]
    ani.model = root.get("model", "")
    ani.frame_count = int(root["frames"])
    ani.frame_rate = max(1, int(root["frameRate"]))

    if ani.kind == "frames":
        track = AniTrack(ani.model or "object")
        track.frames = _read_states(root["states"])
        ani.tracks.append(track)
        ani.frame_levels = [f["frame"] for f in track.frames]
    elif ani.kind == "trans":
        for obj in root["objects"]:
            track = AniTrack(obj.get("name", "object%d" % obj.get("index", 0)))
            track.frames = _read_states(obj["states"])
            ani.tracks.append(track)
    else:
        raise ValueError("%s: unknown ANI type %r" % (path, ani.kind))

    return ani


# ==========================================================================
# Geometry helpers
# ==========================================================================

def _cross(a, b):
    return (a[1] * b[2] - a[2] * b[1],
            a[2] * b[0] - a[0] * b[2],
            a[0] * b[1] - a[1] * b[0])


def polygon_normal(points, indices):
    """Flat per-polygon normal, matching Transform::SurfaceNormal:
    n = (p_last - p0) x (p1 - p0), normalised."""
    p0 = points[indices[0]]
    p1 = points[indices[1]]
    pl = points[indices[-1]]
    edge_a = (pl[0] - p0[0], pl[1] - p0[1], pl[2] - p0[2])
    edge_b = (p1[0] - p0[0], p1[1] - p0[1], p1[2] - p0[2])
    nx, ny, nz = _cross(edge_a, edge_b)
    length = (nx * nx + ny * ny + nz * nz) ** 0.5
    if length < 1e-6:
        return (0.0, 1.0, 0.0)
    return (nx / length, ny / length, nz / length)


def build_level_mesh(level, texture):
    """Triangulate one PIE level into a deduplicated, per-vertex glTF
    primitive: a vertex list of (pos, normal, uv) plus a triangle index list.
    PIE stores per-polygon normals and per-polygon-vertex UVs, so shared
    points are split where those differ."""
    tex_w = texture[1] if texture else 256
    tex_h = texture[2] if texture else 256

    vertices = []
    indices = []
    lookup = {}

    for poly in level.polys:
        point_ids = poly["indices"]
        n = len(point_ids)
        normal = polygon_normal(level.points, point_ids)
        if poly["uvs"]:
            # glTF and PIE both use an upper-left texture origin: normalise
            # the pixel coordinates, no V flip.
            uvs = [(u / tex_w, v / tex_h) for u, v in poly["uvs"]]
        else:
            uvs = [(0.0, 0.0)] * n

        corners = []
        for k in range(n):
            raw = level.points[point_ids[k]]
            pos = (_f32(raw[0]), _f32(raw[1]), _f32(raw[2]))
            corners.append((pos, normal, uvs[k]))

        for k in range(1, n - 1):
            for corner in (corners[0], corners[k], corners[k + 1]):
                existing = lookup.get(corner)
                if existing is None:
                    existing = len(vertices)
                    lookup[corner] = existing
                    vertices.append(corner)
                indices.append(existing)

    return vertices, indices


# ==========================================================================
# glTF assembly
# ==========================================================================

def euler_xyz_to_quat(rx_deg, ry_deg, rz_deg):
    """Euler XYZ degrees -> quaternion (x, y, z, w), applying X then Y then Z."""
    rx, ry, rz = (math.radians(rx_deg) / 2.0, math.radians(ry_deg) / 2.0,
                  math.radians(rz_deg) / 2.0)

    def mul(a, b):
        ax, ay, az, aw = a
        bx, by, bz, bw = b
        return (aw * bx + ax * bw + ay * bz - az * by,
                aw * by - ax * bz + ay * bw + az * bx,
                aw * bz + ax * by - ay * bx + az * bw,
                aw * bw - ax * bx - ay * by - az * bz)

    qx = (math.sin(rx), 0.0, 0.0, math.cos(rx))
    qy = (0.0, math.sin(ry), 0.0, math.cos(ry))
    qz = (0.0, 0.0, math.sin(rz), math.cos(rz))
    return mul(mul(qz, qy), qx)


class GltfBuilder:
    """Accumulates the binary buffer and the accessor/bufferView tables."""

    def __init__(self):
        self.blob = bytearray()
        self.buffer_views = []
        self.accessors = []

    def _add_view(self, raw, target):
        while len(self.blob) % 4:        # keep bufferViews 4-byte aligned
            self.blob.append(0)
        offset = len(self.blob)
        self.blob += raw
        view = {"buffer": 0, "byteOffset": offset, "byteLength": len(raw)}
        if target is not None:
            view["target"] = target
        self.buffer_views.append(view)
        return len(self.buffer_views) - 1

    def accessor(self, component_type, type_name, rows, target,
                 minmax=False):
        ncomp = {"SCALAR": 1, "VEC2": 2, "VEC3": 3, "VEC4": 4}[type_name]
        fmt = {GLTF_FLOAT: "f", GLTF_UINT: "I", GLTF_USHORT: "H"}[
            component_type]
        flat = []
        if ncomp == 1:
            flat = list(rows)
        else:
            for row in rows:
                flat.extend(row)
        raw = struct.pack("<%d%s" % (len(flat), fmt), *flat)
        view = self._add_view(raw, target)
        acc = {"bufferView": view, "componentType": component_type,
               "count": len(rows), "type": type_name}
        if minmax:
            if ncomp == 1:
                acc["min"] = [min(rows)]
                acc["max"] = [max(rows)]
            else:
                columns = list(zip(*rows))
                acc["min"] = [min(c) for c in columns]
                acc["max"] = [max(c) for c in columns]
        self.accessors.append(acc)
        return len(self.accessors) - 1


def build_animation(builder, ani, node_index_by_track):
    samplers = []
    channels = []
    for track, node_index in zip(ani.tracks, node_index_by_track):
        times = [_f32(i / ani.frame_rate) for i in range(len(track.frames))]
        translations = [(f["pos"][0] / INT_SCALE, f["pos"][1] / INT_SCALE,
                         f["pos"][2] / INT_SCALE) for f in track.frames]
        rotations = [euler_xyz_to_quat(f["rot"][0] / INT_SCALE,
                                       f["rot"][1] / INT_SCALE,
                                       f["rot"][2] / INT_SCALE)
                     for f in track.frames]
        scales = [(f["scale"][0] / INT_SCALE, f["scale"][1] / INT_SCALE,
                   f["scale"][2] / INT_SCALE) for f in track.frames]

        time_acc = builder.accessor(GLTF_FLOAT, "SCALAR", times, None,
                                    minmax=True)
        t_acc = builder.accessor(GLTF_FLOAT, "VEC3", translations, None)
        r_acc = builder.accessor(GLTF_FLOAT, "VEC4", rotations, None)
        s_acc = builder.accessor(GLTF_FLOAT, "VEC3", scales, None)

        base = len(samplers)
        samplers.append({"input": time_acc, "output": t_acc,
                         "interpolation": "LINEAR"})
        samplers.append({"input": time_acc, "output": r_acc,
                         "interpolation": "LINEAR"})
        samplers.append({"input": time_acc, "output": s_acc,
                         "interpolation": "LINEAR"})
        for offset, path in ((0, "translation"), (1, "rotation"),
                             (2, "scale")):
            channels.append({"sampler": base + offset,
                             "target": {"node": node_index, "path": path}})

    return {"name": ani.model or "Take", "samplers": samplers,
            "channels": channels}


def build_gltf(model, ani, model_name, bin_uri):
    builder = GltfBuilder()
    ani_kind = ani.kind if ani else "none"

    # --- meshes ---------------------------------------------------------
    meshes = []
    for i, level in enumerate(model.levels):
        vertices, indices = build_level_mesh(level, model.texture)
        positions = [v[0] for v in vertices]
        normals = [v[1] for v in vertices]
        uvs = [v[2] for v in vertices]

        pos_acc = builder.accessor(GLTF_FLOAT, "VEC3", positions,
                                   ARRAY_BUFFER, minmax=True)
        nrm_acc = builder.accessor(GLTF_FLOAT, "VEC3", normals, ARRAY_BUFFER)
        uv_acc = builder.accessor(GLTF_FLOAT, "VEC2", uvs, ARRAY_BUFFER)
        idx_acc = builder.accessor(GLTF_UINT, "SCALAR", indices,
                                   ELEMENT_ARRAY_BUFFER)
        meshes.append({
            "name": "%s_L%d" % (model_name, i),
            "primitives": [{
                "attributes": {"POSITION": pos_acc, "NORMAL": nrm_acc,
                               "TEXCOORD_0": uv_acc},
                "indices": idx_acc, "material": 0, "mode": MODE_TRIANGLES,
            }],
        })

    # --- materials / textures ------------------------------------------
    pbr = {"baseColorFactor": [0.8, 0.8, 0.8, 1.0],
           "metallicFactor": 0.0, "roughnessFactor": 1.0}
    images = []
    textures = []
    samplers = []
    if model.texture:
        images.append({"uri": model.texture[0]})
        samplers.append({"magFilter": 9729, "minFilter": 9987,
                         "wrapS": 10497, "wrapT": 10497})
        textures.append({"sampler": 0, "source": 0})
        pbr["baseColorTexture"] = {"index": 0}
    materials = [{"name": model.texture[0] if model.texture
                  else model_name + "_default",
                  "pbrMetallicRoughness": pbr}]

    # --- nodes ----------------------------------------------------------
    nodes = []

    def add_node(node):
        nodes.append(node)
        return len(nodes) - 1

    root_index = add_node({"name": model_name})

    level_indices = []
    for i, _level in enumerate(model.levels):
        node = {"name": "%s_L%d" % (model_name, i), "mesh": i}
        if ani_kind == "trans":
            node["extras"] = {"CMOBone": node["name"]}
        elif ani_kind == "frames":
            node["extras"] = {"CMOBone": model_name}
        level_indices.append(add_node(node))

    for level_node, level in zip(level_indices, model.levels):
        connector_children = []
        for j, connector in enumerate(level.connectors):
            connector_children.append(add_node({
                "name": "%s_conn%d" % (nodes[level_node]["name"], j),
                "translation": [float(connector[0]), float(connector[1]),
                                float(connector[2])],
                "extras": {"PIEConnector": j},
            }))
        if connector_children:
            nodes[level_node]["children"] = connector_children

    nodes[root_index]["children"] = level_indices

    meta = {"PIE_Version": model.version,
            "PIE_TypeFlags": "0x%X" % model.type_flags,
            "PIE_LevelCount": len(model.levels), "ANI_Type": ani_kind}
    if model.texture:
        meta["PIE_Texture"] = "%s %d %d" % model.texture
    if ani:
        meta["ANI_FrameRate"] = ani.frame_rate
        meta["ANI_Frames"] = ani.frame_count
        if ani.frame_levels:
            meta["PIE_FrameLevels"] = ",".join(str(v)
                                               for v in ani.frame_levels)
    nodes[root_index]["extras"] = meta

    # --- animation ------------------------------------------------------
    animations = []
    if ani:
        if ani.kind == "trans":
            if len(ani.tracks) > len(level_indices):
                raise ValueError("ANI has %d objects but PIE has %d levels"
                                  % (len(ani.tracks), len(model.levels)))
            targets = level_indices[:len(ani.tracks)]
        else:
            targets = [root_index]
        animations.append(build_animation(builder, ani, targets))

    # --- document -------------------------------------------------------
    gltf = {
        "asset": {"version": "2.0",
                  "generator": "InterstellarOutpost pie2gltf"},
        "scene": 0,
        "scenes": [{"nodes": [root_index]}],
        "nodes": nodes,
        "meshes": meshes,
        "materials": materials,
        "accessors": builder.accessors,
        "bufferViews": builder.buffer_views,
        "buffers": [{"uri": bin_uri, "byteLength": len(builder.blob)}],
    }
    if images:
        gltf["images"] = images
        gltf["textures"] = textures
        gltf["samplers"] = samplers
    if animations:
        gltf["animations"] = animations

    return gltf, bytes(builder.blob)


# ==========================================================================
# Entry point
# ==========================================================================

def main(argv=None):
    parser = argparse.ArgumentParser(
        description="Convert a PIE model (+ optional ANI) to glTF 2.0.")
    parser.add_argument("pie", help="input .pie model file")
    parser.add_argument("ani", nargs="?",
                        help="optional .json animation script")
    parser.add_argument("-o", "--output", help="output .gltf path")
    args = parser.parse_args(argv)

    model = parse_pie(args.pie)
    ani = parse_ani(args.ani) if args.ani else None

    model_name = os.path.splitext(os.path.basename(args.pie))[0]
    output = args.output or (os.path.splitext(args.pie)[0] + ".gltf")
    bin_path = os.path.splitext(output)[0] + ".bin"

    gltf, blob = build_gltf(model, ani, model_name,
                            os.path.basename(bin_path))

    with open(bin_path, "wb") as handle:
        handle.write(blob)
    with open(output, "w", encoding="utf-8") as handle:
        json.dump(gltf, handle, indent=2)
        handle.write("\n")

    print("pie2gltf: wrote %s + %s (%d level(s)%s)" % (
        output, os.path.basename(bin_path), len(model.levels),
        ", %s animation" % ani.kind if ani else ""))
    return 0


if __name__ == "__main__":
    sys.exit(main())
