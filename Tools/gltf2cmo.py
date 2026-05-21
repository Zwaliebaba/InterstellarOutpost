#!/usr/bin/env python3
"""Convert a glTF 2.0 file to a CMO (Compiled Mesh Object) binary file.

The CMO layout follows the Visual Studio 3D pipeline format documented by
cmodump.cpp in the Microsoft/DirectXMesh wiki:

    https://raw.githubusercontent.com/wiki/Microsoft/DirectXMesh/cmodump.cpp

This tool consumes glTF files from pie2gltf.py, optionally after a rig has
been added in a DCC tool. It reads the standard glTF object graph
(nodes/meshes/materials/animations) plus one tool-specific annotation, the
``CMOBone`` node ``extras`` key, which names the node a mesh is rigidly
skinned to. If no rig is present the CMO is geometry-only.

Usage:
    python gltf2cmo.py model.gltf [-o model.cmo]

See FORMAT_MAPPING.md for the full field-by-field mapping rationale.
"""

import argparse
import base64
import json
import math
import os
import struct
import sys

NUM_BONE_INFLUENCES = 4

# glTF component type -> (struct format, byte size).
_COMPONENT = {5120: ("b", 1), 5121: ("B", 1), 5122: ("h", 2),
              5123: ("H", 2), 5125: ("I", 4), 5126: ("f", 4)}
_COMPONENTS_PER_TYPE = {"SCALAR": 1, "VEC2": 2, "VEC3": 3, "VEC4": 4,
                        "MAT4": 16}


# ==========================================================================
# 4x4 matrix helpers (row-major, DirectX row-vector convention)
# ==========================================================================

def mat_identity():
    return [[1.0 if r == c else 0.0 for c in range(4)] for r in range(4)]


def mat_mul(a, b):
    out = [[0.0] * 4 for _ in range(4)]
    for r in range(4):
        for c in range(4):
            out[r][c] = sum(a[r][k] * b[k][c] for k in range(4))
    return out


def mat_scale(sx, sy, sz):
    m = mat_identity()
    m[0][0], m[1][1], m[2][2] = sx, sy, sz
    return m


def mat_translate(tx, ty, tz):
    m = mat_identity()
    m[3][0], m[3][1], m[3][2] = tx, ty, tz
    return m


def quat_to_matrix(x, y, z, w):
    """Unit quaternion (x, y, z, w) -> rotation matrix in row-vector form."""
    return [
        [1 - 2 * (y * y + z * z), 2 * (x * y + w * z),
         2 * (x * z - w * y), 0.0],
        [2 * (x * y - w * z), 1 - 2 * (x * x + z * z),
         2 * (y * z + w * x), 0.0],
        [2 * (x * z + w * y), 2 * (y * z - w * x),
         1 - 2 * (x * x + y * y), 0.0],
        [0.0, 0.0, 0.0, 1.0],
    ]


def compose_trs(t, quat, s):
    """Local transform = Scale * Rotation * Translation (row-vector)."""
    return mat_mul(mat_mul(mat_scale(*s), quat_to_matrix(*quat)),
                   mat_translate(*t))


# ==========================================================================
# Normal helpers
# ==========================================================================

def normalize(vec):
    """Return the unit vector; falls back to +Y for a degenerate input."""
    length = math.sqrt(vec[0] * vec[0] + vec[1] * vec[1] + vec[2] * vec[2])
    if length < 1e-9:
        return (0.0, 1.0, 0.0)
    return (vec[0] / length, vec[1] / length, vec[2] / length)


def compute_normals(positions, indices):
    """Recompute per-vertex normals from a triangle list. Used when a glTF
    primitive omits the NORMAL attribute (e.g. after hand-editing): face
    normals are accumulated per vertex, then normalised."""
    accum = [[0.0, 0.0, 0.0] for _ in positions]
    for t in range(0, len(indices) - 2, 3):
        i0, i1, i2 = indices[t], indices[t + 1], indices[t + 2]
        p0, p1, p2 = positions[i0], positions[i1], positions[i2]
        e1 = (p1[0] - p0[0], p1[1] - p0[1], p1[2] - p0[2])
        e2 = (p2[0] - p0[0], p2[1] - p0[1], p2[2] - p0[2])
        face = (e1[1] * e2[2] - e1[2] * e2[1],
                e1[2] * e2[0] - e1[0] * e2[2],
                e1[0] * e2[1] - e1[1] * e2[0])
        for idx in (i0, i1, i2):
            accum[idx][0] += face[0]
            accum[idx][1] += face[1]
            accum[idx][2] += face[2]
    return [normalize(tuple(n)) for n in accum]


# ==========================================================================
# glTF reading
# ==========================================================================

def load_gltf(path):
    with open(path, "r", encoding="utf-8") as handle:
        gltf = json.load(handle)

    buffers = []
    for buffer in gltf.get("buffers", []):
        uri = buffer["uri"]
        if uri.startswith("data:"):
            buffers.append(base64.b64decode(uri.split(",", 1)[1]))
        else:
            bin_path = os.path.join(os.path.dirname(path), uri)
            with open(bin_path, "rb") as handle:
                buffers.append(handle.read())
    return gltf, buffers


def read_accessor(gltf, buffers, accessor_index):
    """Decode a glTF accessor into a list of scalars or component tuples."""
    accessor = gltf["accessors"][accessor_index]
    view = gltf["bufferViews"][accessor["bufferView"]]
    fmt, size = _COMPONENT[accessor["componentType"]]
    ncomp = _COMPONENTS_PER_TYPE[accessor["type"]]
    blob = buffers[view.get("buffer", 0)]

    start = view.get("byteOffset", 0) + accessor.get("byteOffset", 0)
    stride = view.get("byteStride") or size * ncomp
    out = []
    for i in range(accessor["count"]):
        row = struct.unpack_from("<%d%s" % (ncomp, fmt), blob,
                                 start + i * stride)
        out.append(row[0] if ncomp == 1 else row)
    return out


def node_name(node, index):
    return node.get("name", "node%d" % index)


# ==========================================================================
# CMO binary writer
# ==========================================================================

class CmoWriter:
    def __init__(self):
        self.buf = bytearray()

    def u32(self, value):
        self.buf += struct.pack("<I", value & 0xFFFFFFFF)

    def i32(self, value):
        self.buf += struct.pack("<i", value)

    def u16(self, value):
        self.buf += struct.pack("<H", value)

    def u8(self, value):
        self.buf += struct.pack("<B", value)

    def f32(self, value):
        self.buf += struct.pack("<f", value)

    def wstring(self, text):
        # UINT character count, then that many UTF-16-LE wchar_t (no null).
        self.u32(len(text))
        self.buf += text.encode("utf-16-le")

    def matrix(self, mat):
        for row in mat:
            for value in row:
                self.f32(value)

    def write(self, path):
        with open(path, "wb") as handle:
            handle.write(self.buf)


def write_material(writer, material):
    writer.wstring(material["name"])
    for component in ("ambient", "diffuse", "specular"):
        for value in material[component]:
            writer.f32(value)
    writer.f32(material["specular_power"])
    for value in material["emissive"]:
        writer.f32(value)
    writer.matrix(mat_identity())          # UVTransform
    writer.wstring("")                      # pixel shader name (default)
    for slot in range(8):
        writer.wstring(material["textures"][slot]
                       if slot < len(material["textures"]) else "")


# ==========================================================================
# PIE-style integer bounds
# ==========================================================================

# Must match Neuron/imd.h.
DROID_VIS_LOWER = 10
DROID_VIS_UPPER = 100


def compute_imd_bounds(positions):
    """Port of Neuron/Imdload.cpp iV_IMDComputeBounds. Returns the 13 int32
    fields of CMO::IMDBounds in struct order. PIE points were integers, and
    pie2gltf passed them through float32 unchanged, so truncating each
    position to int here reproduces the original integer point set (and the
    original results, including the historical tempZMin quirk preserved
    below)."""
    pts = [(int(p[0]), int(p[1]), int(p[2])) for p in positions]
    if not pts:
        return [0] * 13

    xmax = ymax = zmax = tempXMax = tempZMax = -4096
    xmin = ymin = zmin = tempXMin = tempZMin = 4096
    vxmax = [-4096.0, 0.0, 0.0]
    vxmin = [4096.0, 0.0, 0.0]
    vymax = [0.0, -4096.0, 0.0]
    vymin = [0.0, 4096.0, 0.0]
    vzmax = [0.0, 0.0, -4096.0]
    vzmin = [0.0, 0.0, 4096.0]

    for x, y, z in pts:
        if x > xmax:
            xmax = x
        if x < xmin:
            xmin = x
        in_window = DROID_VIS_LOWER < y < DROID_VIS_UPPER
        if x > tempXMax and in_window:
            tempXMax = x
        if x < tempXMin and in_window:
            tempXMin = x
        if y > ymax:
            ymax = y
        if y < ymin:
            ymin = y
        if z > zmax:
            zmax = z
        if z < zmin:
            zmin = z
        if z > tempZMax and in_window:
            tempZMax = z
        # NB: compares against tempZMax, not tempZMin -- faithful to the
        # original Imdload.cpp so CMO and PIE produce the same visRadius.
        if z < tempZMax and in_window:
            tempZMin = z
        if x < vxmin[0]:
            vxmin = [float(x), float(y), float(z)]
        if x > vxmax[0]:
            vxmax = [float(x), float(y), float(z)]
        if y < vymin[1]:
            vymin = [float(x), float(y), float(z)]
        if y > vymax[1]:
            vymax = [float(x), float(y), float(z)]
        if z < vzmin[2]:
            vzmin = [float(x), float(y), float(z)]
        if z > vzmax[2]:
            vzmax = [float(x), float(y), float(z)]

    extreme_x = max(tempXMax, -tempXMin)
    extreme_z = max(tempZMax, -tempZMin)
    vis_radius = max(extreme_x, extreme_z)

    bx = max(xmax, -xmin)
    by = max(ymax, -ymin)
    bz = max(zmax, -zmin)
    radius = max(bx, max(by, bz))
    sradius = int(math.sqrt(bx * bx + by * by + bz * bz))

    def span_sq(a, b):
        dx, dy, dz = a[0] - b[0], a[1] - b[1], a[2] - b[2]
        return dx * dx + dy * dy + dz * dz

    xspan, yspan, zspan = (span_sq(vxmax, vxmin), span_sq(vymax, vymin),
                           span_sq(vzmax, vzmin))
    dia1, dia2, maxspan = vxmin, vxmax, xspan
    if yspan > maxspan:
        dia1, dia2, maxspan = vymin, vymax, yspan
    if zspan > maxspan:
        dia1, dia2, maxspan = vzmin, vzmax, zspan

    cen = [(dia1[0] + dia2[0]) / 2.0, (dia1[1] + dia2[1]) / 2.0,
           (dia1[2] + dia2[2]) / 2.0]
    dx, dy, dz = dia2[0] - cen[0], dia2[1] - cen[1], dia2[2] - cen[2]
    rad_sq = dx * dx + dy * dy + dz * dz
    rad = math.sqrt(rad_sq)

    for x, y, z in pts:
        dx, dy, dz = x - cen[0], y - cen[1], z - cen[2]
        old_to_p_sq = dx * dx + dy * dy + dz * dz
        if old_to_p_sq > rad_sq:
            old_to_p = math.sqrt(old_to_p_sq)
            rad = (rad + old_to_p) / 2.0
            rad_sq = rad * rad
            old_to_new = old_to_p - rad
            cen[0] = (rad * cen[0] + old_to_new * x) / old_to_p
            cen[1] = (rad * cen[1] + old_to_new * y) / old_to_p
            cen[2] = (rad * cen[2] + old_to_new * z) / old_to_p

    return [xmin, xmax, ymin, ymax, zmin, zmax, radius, sradius, vis_radius,
            int(rad), int(cen[0]), int(cen[1]), int(cen[2])]


# ==========================================================================
# Conversion
# ==========================================================================

def resolve_material(gltf, gltf_material_index):
    """Translate a glTF material into the CMO material dict."""
    src = gltf.get("materials", [])[gltf_material_index] \
        if gltf_material_index is not None and \
        gltf_material_index < len(gltf.get("materials", [])) else {}
    pbr = src.get("pbrMetallicRoughness", {})
    base = pbr.get("baseColorFactor", [0.8, 0.8, 0.8, 1.0])

    textures = []
    color_texture = pbr.get("baseColorTexture")
    if color_texture is not None:
        tex = gltf["textures"][color_texture["index"]]
        image = gltf["images"][tex["source"]]
        uri = image.get("uri", "")
        if uri and not uri.startswith("data:"):
            textures.append(uri)

    return {
        "name": src.get("name", "material"),
        "ambient": [0.2, 0.2, 0.2, 1.0],
        "diffuse": list(base),
        "specular": [0.0, 0.0, 0.0, 1.0],
        "specular_power": 16.0,
        "emissive": [0.0, 0.0, 0.0, 1.0],
        "textures": textures,
    }


def extract_track(gltf, buffers, node_index):
    """Build [(time_seconds, transform_matrix)] keyframes for a node from the
    animation channels that target it."""
    samplers_by_path = {}
    for animation in gltf.get("animations", []):
        for channel in animation["channels"]:
            target = channel["target"]
            if target.get("node") == node_index:
                samplers_by_path[target["path"]] = \
                    animation["samplers"][channel["sampler"]]

    if not samplers_by_path:
        return [(0.0, mat_identity())]

    def channel_data(path):
        sampler = samplers_by_path.get(path)
        if sampler is None:
            return None, None
        times = read_accessor(gltf, buffers, sampler["input"])
        values = read_accessor(gltf, buffers, sampler["output"])
        return times, values

    t_times, t_vals = channel_data("translation")
    r_times, r_vals = channel_data("rotation")
    s_times, s_vals = channel_data("scale")

    timeline = max((t for t in (t_times, r_times, s_times) if t),
                   key=len, default=[0.0])

    keyframes = []
    for i, time in enumerate(timeline):
        translation = (t_vals[min(i, len(t_vals) - 1)] if t_vals
                       else (0.0, 0.0, 0.0))
        rotation = (r_vals[min(i, len(r_vals) - 1)] if r_vals
                    else (0.0, 0.0, 0.0, 1.0))
        scale = (s_vals[min(i, len(s_vals) - 1)] if s_vals
                 else (1.0, 1.0, 1.0))
        keyframes.append((time, compose_trs(translation, rotation, scale)))
    return keyframes


def convert(gltf_path, cmo_path):
    gltf, buffers = load_gltf(gltf_path)
    nodes = gltf.get("nodes", [])

    name_to_index = {node_name(n, i): i for i, n in enumerate(nodes)}

    mesh_nodes = [(i, n) for i, n in enumerate(nodes) if "mesh" in n]
    if not mesh_nodes:
        raise ValueError("%s: no mesh nodes found" % gltf_path)

    root_name = "mesh"
    num_frames = 0
    anim_interval = 0
    for index, node in enumerate(nodes):
        if "mesh" not in node and node.get("extras", {}).get("PIE_Version"):
            root_name = node_name(node, index)
            extras = node.get("extras", {})
            num_frames = int(extras.get("PIE_NumFrames", 0))
            anim_interval = int(extras.get("PIE_AnimInterval", 0))
            break

    # --- bones ------------------------------------------------------------
    bone_names = []
    bone_index_by_name = {}
    for _index, node in mesh_nodes:
        bone = node.get("extras", {}).get("CMOBone")
        if bone is not None and bone not in bone_index_by_name:
            bone_index_by_name[bone] = len(bone_names)
            bone_names.append(bone)
    has_skeleton = bool(bone_names)

    # --- geometry ---------------------------------------------------------
    materials = []
    material_cache = {}
    vertex_buffers = []
    index_buffers = []
    submeshes = []
    mesh_bone = []
    all_positions = []

    for node_index, node in mesh_nodes:
        mesh = gltf["meshes"][node["mesh"]]
        bone = node.get("extras", {}).get("CMOBone")
        bone_index = bone_index_by_name.get(bone, 0)

        for primitive in mesh["primitives"]:
            attributes = primitive["attributes"]
            positions = [tuple(float(c) for c in p) for p in
                         read_accessor(gltf, buffers,
                                       attributes["POSITION"])]
            indices = [int(i) for i in
                       read_accessor(gltf, buffers, primitive["indices"])]
            uvs = (read_accessor(gltf, buffers, attributes["TEXCOORD_0"])
                   if "TEXCOORD_0" in attributes else None)
            if "NORMAL" in attributes:
                # normalise defensively in case a hand-edited glTF drifted
                normals = [normalize(tuple(float(c) for c in n)) for n in
                           read_accessor(gltf, buffers,
                                         attributes["NORMAL"])]
            else:
                # a hand-edited glTF may omit normals; recompute them
                normals = compute_normals(positions, indices)

            if len(positions) > 0xFFFF:
                raise ValueError("%s: primitive has %d vertices (>65535)"
                                 % (gltf_path, len(positions)))

            gltf_material = primitive.get("material")
            if gltf_material not in material_cache:
                material_cache[gltf_material] = len(materials)
                materials.append(resolve_material(gltf, gltf_material))
            material_index = material_cache[gltf_material]

            vertices = []
            for v in range(len(positions)):
                pos = positions[v]
                # glTF and CMO/DirectX share an upper-left texture origin.
                uv = (tuple(float(c) for c in uvs[v]) if uvs
                      else (0.0, 0.0))
                vertices.append((pos, normals[v], uv))
                all_positions.append(pos)

            slot = len(vertex_buffers)
            vertex_buffers.append(vertices)
            index_buffers.append([int(i) for i in indices])
            mesh_bone.append(bone_index)
            submeshes.append({
                "material": material_index, "ib": slot, "vb": slot,
                "start": 0, "prims": len(indices) // 3,
            })

    if not materials:
        materials.append(resolve_material(gltf, None))

    # --- mesh extents -----------------------------------------------------
    if all_positions:
        xs = [p[0] for p in all_positions]
        ys = [p[1] for p in all_positions]
        zs = [p[2] for p in all_positions]
        lo = (min(xs), min(ys), min(zs))
        hi = (max(xs), max(ys), max(zs))
    else:
        lo = hi = (0.0, 0.0, 0.0)
    center = ((lo[0] + hi[0]) / 2.0, (lo[1] + hi[1]) / 2.0,
              (lo[2] + hi[2]) / 2.0)
    radius = max((math.dist(p, center) for p in all_positions), default=0.0)

    # --- bone keyframes ---------------------------------------------------
    bone_tracks = []
    if has_skeleton:
        for bone_name in bone_names:
            target = name_to_index.get(bone_name)
            bone_tracks.append(extract_track(gltf, buffers, target)
                               if target is not None
                               else [(0.0, mat_identity())])

    # --- emit CMO ---------------------------------------------------------
    writer = CmoWriter()
    writer.u32(1)                       # mesh count
    writer.wstring(root_name)

    writer.u32(len(materials))
    for material in materials:
        write_material(writer, material)

    writer.u8(1 if has_skeleton else 0)

    writer.u32(len(submeshes))
    for sub in submeshes:
        writer.u32(sub["material"])
        writer.u32(sub["ib"])
        writer.u32(sub["vb"])
        writer.u32(sub["start"])
        writer.u32(sub["prims"])

    writer.u32(len(index_buffers))
    for indices in index_buffers:
        writer.u32(len(indices))
        for index in indices:
            writer.u16(index)

    writer.u32(len(vertex_buffers))
    for vertices in vertex_buffers:
        writer.u32(len(vertices))
        for pos, normal, uv in vertices:
            writer.f32(pos[0])
            writer.f32(pos[1])
            writer.f32(pos[2])
            writer.f32(normal[0])
            writer.f32(normal[1])
            writer.f32(normal[2])
            writer.f32(1.0)             # tangent xyzw (placeholder)
            writer.f32(0.0)
            writer.f32(0.0)
            writer.f32(1.0)
            writer.u32(0xFFFFFFFF)      # color (opaque white)
            writer.f32(uv[0])
            writer.f32(uv[1])

    if has_skeleton:
        writer.u32(len(vertex_buffers))
        for slot, vertices in enumerate(vertex_buffers):
            bone = mesh_bone[slot]
            writer.u32(len(vertices))
            for _ in vertices:
                writer.u32(bone)        # boneIndex[0]
                for _ in range(NUM_BONE_INFLUENCES - 1):
                    writer.u32(0)
                writer.f32(1.0)         # boneWeight[0]
                for _ in range(NUM_BONE_INFLUENCES - 1):
                    writer.f32(0.0)
    else:
        writer.u32(0)

    writer.f32(center[0])
    writer.f32(center[1])
    writer.f32(center[2])
    writer.f32(radius)
    writer.f32(lo[0])
    writer.f32(lo[1])
    writer.f32(lo[2])
    writer.f32(hi[0])
    writer.f32(hi[1])
    writer.f32(hi[2])

    if has_skeleton:
        writer.u32(len(bone_names))
        for bone_name in bone_names:
            writer.wstring(bone_name)
            writer.i32(-1)              # ParentIndex (flat rigid skeleton)
            writer.matrix(mat_identity())   # InvBindPos
            writer.matrix(mat_identity())   # BindPos
            writer.matrix(mat_identity())   # LocalTransform

        end_time = 0.0
        total_keys = 0
        for keyframes in bone_tracks:
            total_keys += len(keyframes)
            for time, _ in keyframes:
                end_time = max(end_time, time)

        writer.u32(1)                   # clip count
        writer.wstring("Take")
        writer.f32(0.0)
        writer.f32(end_time)
        writer.u32(total_keys)
        for bone_index, keyframes in enumerate(bone_tracks):
            for time, matrix in keyframes:
                writer.u32(bone_index)
                writer.f32(time)
                writer.matrix(matrix)

    # Connectors: PIE-style attachment points (weapon mounts, exhausts, ...).
    # pie2gltf emits each one as a child node of its level node, tagged with
    # extras.PIEConnector = <original index> and a translation in PIE space.
    # Multi-level PIEs put connectors on each level, but no game-bound PIE
    # has both multiple LEVELs and CONNECTORS, so flattening to one ordered
    # list per CMO mesh keeps the original semantics.
    connectors = []
    for mesh_node_index, _ in mesh_nodes:
        mesh_node = nodes[mesh_node_index]
        for child_idx in mesh_node.get("children", []):
            child = nodes[child_idx]
            extras = child.get("extras") or {}
            if "PIEConnector" in extras:
                t = child.get("translation", [0.0, 0.0, 0.0])
                connectors.append((int(extras["PIEConnector"]), t))
    connectors.sort(key=lambda c: c[0])

    writer.u32(len(connectors))
    for _idx, t in connectors:
        writer.f32(float(t[0]))
        writer.f32(float(t[1]))
        writer.f32(float(t[2]))

    # Texture-animation frame count + playback interval (0 = not animated).
    # The UV cycle isn't rendered any more, but game logic reads these
    # (muzzle-flash gating, getStaticTimeValueRange divisor), so they must
    # survive into the iIMDShape built from this CMO.
    writer.u32(num_frames)
    writer.u32(anim_interval)

    # PIE-style integer bounds (selection/collision/visibility), precomputed
    # so the iIMDShape built from this CMO needs no load-time recompute.
    for value in compute_imd_bounds(all_positions):
        writer.i32(value)

    writer.write(cmo_path)
    return {
        "submeshes": len(submeshes),
        "vertices": sum(len(vb) for vb in vertex_buffers),
        "materials": len(materials),
        "bones": len(bone_names) if has_skeleton else 0,
        "connectors": len(connectors),
    }


def main(argv=None):
    parser = argparse.ArgumentParser(
        description="Convert a glTF 2.0 file to a CMO binary file.")
    parser.add_argument("gltf", help="input .gltf file")
    parser.add_argument("-o", "--output", help="output .cmo path")
    args = parser.parse_args(argv)

    output = args.output or (os.path.splitext(args.gltf)[0] + ".cmo")
    stats = convert(args.gltf, output)

    print("gltf2cmo: wrote %s (%d submesh(es), %d vertices, %d material(s), "
          "%d bone(s), %d connector(s))" % (output, stats["submeshes"],
                                            stats["vertices"], stats["materials"],
                                            stats["bones"], stats["connectors"]))
    return 0


if __name__ == "__main__":
    sys.exit(main())
