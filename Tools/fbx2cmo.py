#!/usr/bin/env python3
"""Convert an ASCII FBX file to a CMO (Compiled Mesh Object) binary file.

The CMO layout follows the Visual Studio 3D pipeline format documented by
cmodump.cpp in the Microsoft/DirectXMesh wiki:

    https://raw.githubusercontent.com/wiki/Microsoft/DirectXMesh/cmodump.cpp

This tool is designed to consume FBX files produced by pie2fbx.py. It reads
the standard FBX object graph (Geometry/Model/Material/Texture and the
Animation* objects) plus one tool-specific annotation, the ``CMOBone`` custom
property, which marks the bone a mesh is rigidly skinned to.

Usage:
    python fbx2cmo.py model.fbx [-o model.cmo]

See FORMAT_MAPPING.md for the full field-by-field mapping rationale.
"""

import argparse
import math
import os
import struct
import sys

from fbx_ascii import read_fbx

FBX_KTIME = 46186158000.0
NUM_BONE_INFLUENCES = 4


# ==========================================================================
# Small 4x4 matrix helpers (row-major, DirectX row-vector convention)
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


def mat_rotation(rx_deg, ry_deg, rz_deg):
    """Euler XYZ rotation in row-vector convention (v' = v . Rx . Ry . Rz)."""
    rx, ry, rz = (math.radians(rx_deg), math.radians(ry_deg),
                  math.radians(rz_deg))
    cx, sx = math.cos(rx), math.sin(rx)
    cy, sy = math.cos(ry), math.sin(ry)
    cz, sz = math.cos(rz), math.sin(rz)
    mx = [[1, 0, 0, 0], [0, cx, sx, 0], [0, -sx, cx, 0], [0, 0, 0, 1]]
    my = [[cy, 0, -sy, 0], [0, 1, 0, 0], [sy, 0, cy, 0], [0, 0, 0, 1]]
    mz = [[cz, sz, 0, 0], [-sz, cz, 0, 0], [0, 0, 1, 0], [0, 0, 0, 1]]
    return mat_mul(mat_mul(mx, my), mz)


def compose_trs(t, r, s):
    """Local transform = Scale * Rotation * Translation."""
    return mat_mul(mat_mul(mat_scale(*s), mat_rotation(*r)),
                   mat_translate(*t))


# ==========================================================================
# FBX object graph helpers
# ==========================================================================

def bare_name(fbx_name):
    """'Model::foo' -> 'foo'."""
    return fbx_name.split("::", 1)[1] if "::" in fbx_name else fbx_name


def get_properties(node):
    """Return {prop_name: [values...]} from a node's Properties70 block."""
    result = {}
    props70 = node.find("Properties70")
    if props70 is None:
        return result
    for prop in props70.find_all("P"):
        if len(prop.props) >= 4:
            result[prop.props[0]] = prop.props[4:]
    return result


class FbxScene:
    """A parsed FBX document with id lookups and connection maps."""

    def __init__(self, root_nodes):
        objects = None
        connections = None
        for node in root_nodes:
            if node.name == "Objects":
                objects = node
            elif node.name == "Connections":
                connections = node
        if objects is None:
            raise ValueError("FBX file has no Objects section")

        self.by_id = {}
        for obj in objects.children:
            if obj.props:
                self.by_id[obj.props[0]] = obj

        # connections: list of (kind, child_id, parent_id, prop)
        self.oo = []   # (child, parent)
        self.op = []   # (child, parent, prop)
        if connections is not None:
            for conn in connections.find_all("C"):
                kind = conn.props[0]
                if kind == "OO":
                    self.oo.append((conn.props[1], conn.props[2]))
                elif kind == "OP":
                    self.op.append((conn.props[1], conn.props[2],
                                    conn.props[3]))

    def children_oo(self, parent_id):
        return [c for c, p in self.oo if p == parent_id]

    def parents_oo(self, child_id):
        return [p for c, p in self.oo if c == child_id]

    def objects_of(self, type_name):
        return [o for o in self.by_id.values() if o.name == type_name]


# ==========================================================================
# Geometry extraction
# ==========================================================================

class CmoVertex:
    __slots__ = ("pos", "normal", "uv")

    def __init__(self, pos, normal, uv):
        self.pos = pos
        self.normal = normal
        self.uv = uv

    def key(self):
        return (self.pos, self.normal, self.uv)


def extract_mesh(geometry):
    """Triangulate one FBX Geometry into a deduplicated vertex/index buffer."""
    raw = geometry.find("Vertices").props
    points = [(raw[i], raw[i + 1], raw[i + 2]) for i in range(0, len(raw), 3)]
    poly_index = geometry.find("PolygonVertexIndex").props

    normals = []
    normal_layer = geometry.find("LayerElementNormal")
    if normal_layer is not None:
        normals = normal_layer.find("Normals").props
    uvs = []
    uv_layer = geometry.find("LayerElementUV")
    if uv_layer is not None:
        uvs = uv_layer.find("UV").props

    vertices = []
    indices = []
    lookup = {}

    def emit(point_idx, pv):
        nx = ny = nz = 0.0
        if normals:
            nx, ny, nz = normals[pv * 3:pv * 3 + 3]
        u = v = 0.0
        if uvs:
            u, fbx_v = uvs[pv * 2:pv * 2 + 2]
            # pie2fbx stored v with a bottom-left origin; CMO/DirectX wants
            # the original top-left origin back.
            v = 1.0 - fbx_v
        vertex = CmoVertex(tuple(float(c) for c in points[point_idx]),
                           (float(nx), float(ny), float(nz)),
                           (float(u), float(v)))
        key = vertex.key()
        existing = lookup.get(key)
        if existing is None:
            existing = len(vertices)
            lookup[key] = existing
            vertices.append(vertex)
        indices.append(existing)

    polygon = []           # list of (point_idx, polygon_vertex_counter)
    pv_counter = 0
    for raw_index in poly_index:
        last = raw_index < 0
        point_idx = (-raw_index - 1) if last else raw_index
        polygon.append((point_idx, pv_counter))
        pv_counter += 1
        if last:
            for k in range(1, len(polygon) - 1):
                for corner in (polygon[0], polygon[k], polygon[k + 1]):
                    emit(corner[0], corner[1])
            polygon = []

    return vertices, indices


# ==========================================================================
# Animation extraction
# ==========================================================================

def read_curve(scene, curve_id):
    """Return (key_times_seconds, key_values) for an AnimationCurve."""
    curve = scene.by_id[curve_id]
    times = curve.find("KeyTime")
    values = curve.find("KeyValueFloat")
    if times is None or values is None:
        return [], []
    seconds = [t / FBX_KTIME for t in times.props]
    return seconds, [float(v) for v in values.props]


def extract_track(scene, model_id):
    """Build a list of (time_seconds, transform_matrix) keyframes for the
    Model identified by model_id, reading its Lcl Translation/Rotation/Scaling
    AnimationCurveNodes."""
    channels = {"Lcl Translation": None, "Lcl Rotation": None,
                "Lcl Scaling": None}

    for child_id, parent_id, prop in scene.op:
        if parent_id == model_id and prop in channels:
            channels[prop] = child_id

    def sample_channel(curve_node_id, defaults):
        """Return (times, [xs, ys, zs]) for one T/R/S channel."""
        if curve_node_id is None:
            return [0.0], [[defaults[0]], [defaults[1]], [defaults[2]]]
        node = scene.by_id[curve_node_id]
        node_defaults = get_properties(node)
        axes = {"d|X": None, "d|Y": None, "d|Z": None}
        for child_id, parent_id, prop in scene.op:
            if parent_id == curve_node_id and prop in axes:
                axes[prop] = child_id

        times = None
        values = [None, None, None]
        for slot, axis in enumerate(("d|X", "d|Y", "d|Z")):
            if axes[axis] is not None:
                axis_times, axis_values = read_curve(scene, axes[axis])
                values[slot] = axis_values
                if times is None or len(axis_times) > len(times):
                    times = axis_times
        if times is None:
            times = [0.0]
        for slot, axis in enumerate(("d|X", "d|Y", "d|Z")):
            if values[slot] is None:
                fallback = node_defaults.get(axis, [defaults[slot]])[0]
                values[slot] = [float(fallback)]
        return times, values

    t_times, t_vals = sample_channel(channels["Lcl Translation"], (0, 0, 0))
    r_times, r_vals = sample_channel(channels["Lcl Rotation"], (0, 0, 0))
    s_times, s_vals = sample_channel(channels["Lcl Scaling"], (1, 1, 1))

    timeline = max((t_times, r_times, s_times), key=len)
    keyframes = []
    for i, time in enumerate(timeline):
        def at(vals, idx):
            return vals[idx][min(i, len(vals[idx]) - 1)]
        translation = (at(t_vals, 0), at(t_vals, 1), at(t_vals, 2))
        rotation = (at(r_vals, 0), at(r_vals, 1), at(r_vals, 2))
        scale = (at(s_vals, 0), at(s_vals, 1), at(s_vals, 2))
        keyframes.append((time, compose_trs(translation, rotation, scale)))
    return keyframes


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

    def u8(self, value):
        self.buf += struct.pack("<B", value)

    def f32(self, value):
        self.buf += struct.pack("<f", value)

    def u16(self, value):
        self.buf += struct.pack("<H", value)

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
# Conversion
# ==========================================================================

def convert(fbx_path, cmo_path):
    scene = FbxScene(read_fbx(fbx_path))

    geometry_ids = {o.props[0] for o in scene.objects_of("Geometry")}
    material_nodes = {o.props[0]: o for o in scene.objects_of("Material")}
    texture_nodes = {o.props[0]: o for o in scene.objects_of("Texture")}

    models_by_name = {}
    mesh_models = []   # (model_node, geometry_node) in document order
    root_name = "mesh"

    for obj in scene.by_id.values():
        if obj.name != "Model":
            continue
        name = bare_name(obj.props[1])
        models_by_name[name] = obj
        model_type = obj.props[2] if len(obj.props) > 2 else ""
        if model_type == "Null":
            if 0 in scene.parents_oo(obj.props[0]):
                root_name = name
            continue
        if model_type == "Mesh":
            geom = None
            for child_id in scene.children_oo(obj.props[0]):
                if child_id in geometry_ids:
                    geom = scene.by_id[child_id]
                    break
            if geom is not None:
                mesh_models.append((obj, geom))

    if not mesh_models:
        raise ValueError("%s: no Mesh models found" % fbx_path)

    # --- materials --------------------------------------------------------
    materials = []
    material_index_by_id = {}

    def material_for_model(model):
        for child_id in scene.children_oo(model.props[0]):
            if child_id in material_nodes:
                return child_id
        return None

    def resolve_material(material_id):
        if material_id in material_index_by_id:
            return material_index_by_id[material_id]
        node = material_nodes[material_id]
        props = get_properties(node)

        def color(name, default):
            values = props.get(name)
            if not values:
                return default
            return [float(values[0]), float(values[1]), float(values[2]),
                    1.0]

        textures = []
        for child_id, parent_id, prop in scene.op:
            if parent_id == material_id and child_id in texture_nodes:
                tex = texture_nodes[child_id]
                file_node = (tex.find("RelativeFilename") or
                             tex.find("FileName"))
                if file_node and file_node.props:
                    textures.append(str(file_node.props[0]))
        shininess = props.get("Shininess", [16.0])
        material = {
            "name": bare_name(node.props[1]),
            "ambient": color("AmbientColor", [0.2, 0.2, 0.2, 1.0]),
            "diffuse": color("DiffuseColor", [0.8, 0.8, 0.8, 1.0]),
            "specular": color("SpecularColor", [0.0, 0.0, 0.0, 1.0]),
            "specular_power": float(shininess[0]),
            "emissive": color("EmissiveColor", [0.0, 0.0, 0.0, 1.0]),
            "textures": textures,
        }
        index = len(materials)
        materials.append(material)
        material_index_by_id[material_id] = index
        return index

    # --- bones / skeleton -------------------------------------------------
    bone_names = []
    bone_index_by_name = {}
    mesh_bone = []   # per mesh: bone index, or None

    for model, _geom in mesh_models:
        props = get_properties(model)
        bone_values = props.get("CMOBone")
        if bone_values:
            bone_name = str(bone_values[0])
            if bone_name not in bone_index_by_name:
                bone_index_by_name[bone_name] = len(bone_names)
                bone_names.append(bone_name)
            mesh_bone.append(bone_index_by_name[bone_name])
        else:
            mesh_bone.append(None)

    has_skeleton = len(bone_names) > 0 and any(b is not None
                                               for b in mesh_bone)

    # --- per-mesh geometry ------------------------------------------------
    vertex_buffers = []
    index_buffers = []
    submeshes = []
    all_positions = []

    for slot, (model, geom) in enumerate(mesh_models):
        vertices, indices = extract_mesh(geom)
        if len(vertices) > 0xFFFF:
            raise ValueError("%s: submesh %d has %d vertices (>65535)"
                             % (fbx_path, slot, len(vertices)))
        material_id = material_for_model(model)
        material_index = (resolve_material(material_id)
                          if material_id is not None else 0)
        vertex_buffers.append(vertices)
        index_buffers.append(indices)
        submeshes.append({
            "material": material_index,
            "ib": slot,
            "vb": slot,
            "start": 0,
            "prims": len(indices) // 3,
        })
        for vertex in vertices:
            all_positions.append(vertex.pos)

    if not materials:
        materials.append({
            "name": "default",
            "ambient": [0.2, 0.2, 0.2, 1.0],
            "diffuse": [0.8, 0.8, 0.8, 1.0],
            "specular": [0.0, 0.0, 0.0, 1.0],
            "specular_power": 16.0,
            "emissive": [0.0, 0.0, 0.0, 1.0],
            "textures": [],
        })

    # --- mesh extents -----------------------------------------------------
    if all_positions:
        min_x = min(p[0] for p in all_positions)
        min_y = min(p[1] for p in all_positions)
        min_z = min(p[2] for p in all_positions)
        max_x = max(p[0] for p in all_positions)
        max_y = max(p[1] for p in all_positions)
        max_z = max(p[2] for p in all_positions)
    else:
        min_x = min_y = min_z = max_x = max_y = max_z = 0.0
    center = ((min_x + max_x) / 2.0, (min_y + max_y) / 2.0,
              (min_z + max_z) / 2.0)
    radius = 0.0
    for p in all_positions:
        radius = max(radius, math.dist(p, center))

    # --- bone keyframes ---------------------------------------------------
    bone_tracks = []
    if has_skeleton:
        for bone_name in bone_names:
            target = models_by_name.get(bone_name)
            if target is not None:
                keyframes = extract_track(scene, target.props[0])
            else:
                keyframes = [(0.0, mat_identity())]
            bone_tracks.append(keyframes)

    # --- emit CMO ---------------------------------------------------------
    writer = CmoWriter()
    writer.u32(1)                       # mesh count
    writer.wstring(root_name)           # mesh name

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
        for vertex in vertices:
            writer.f32(vertex.pos[0])
            writer.f32(vertex.pos[1])
            writer.f32(vertex.pos[2])
            writer.f32(vertex.normal[0])
            writer.f32(vertex.normal[1])
            writer.f32(vertex.normal[2])
            writer.f32(1.0)             # tangent xyzw (placeholder)
            writer.f32(0.0)
            writer.f32(0.0)
            writer.f32(1.0)
            writer.u32(0xFFFFFFFF)      # color (opaque white)
            writer.f32(vertex.uv[0])
            writer.f32(vertex.uv[1])

    # skinning vertex buffers (always written; empty when no skeleton)
    if has_skeleton:
        writer.u32(len(vertex_buffers))
        for slot, vertices in enumerate(vertex_buffers):
            bone = mesh_bone[slot] or 0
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

    # mesh extents
    writer.f32(center[0])
    writer.f32(center[1])
    writer.f32(center[2])
    writer.f32(radius)
    writer.f32(min_x)
    writer.f32(min_y)
    writer.f32(min_z)
    writer.f32(max_x)
    writer.f32(max_y)
    writer.f32(max_z)

    # bones + animation clip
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
        writer.f32(0.0)                 # StartTime
        writer.f32(end_time)            # EndTime
        writer.u32(total_keys)          # keys
        for bone_index, keyframes in enumerate(bone_tracks):
            for time, matrix in keyframes:
                writer.u32(bone_index)
                writer.f32(time)
                writer.matrix(matrix)

    writer.write(cmo_path)
    return {
        "submeshes": len(submeshes),
        "vertices": sum(len(vb) for vb in vertex_buffers),
        "materials": len(materials),
        "bones": len(bone_names) if has_skeleton else 0,
    }


def main(argv=None):
    parser = argparse.ArgumentParser(
        description="Convert an ASCII FBX file to a CMO binary file.")
    parser.add_argument("fbx", help="input .fbx file")
    parser.add_argument("-o", "--output", help="output .cmo path")
    args = parser.parse_args(argv)

    output = args.output or (os.path.splitext(args.fbx)[0] + ".cmo")
    stats = convert(args.fbx, output)

    print("fbx2cmo: wrote %s (%d submesh(es), %d vertices, %d material(s), "
          "%d bone(s))" % (output, stats["submeshes"], stats["vertices"],
                           stats["materials"], stats["bones"]))
    return 0


if __name__ == "__main__":
    sys.exit(main())
