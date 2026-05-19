#!/usr/bin/env python3
"""Convert a PIE model (and an optional ANI animation) to an ASCII FBX file.

PIE is the Interstellar Outpost / Warzone-lineage 3D model format parsed by
``Neuron/Imdload.cpp``. ANI files are the JSON animation scripts in
``Assets/Anims/`` parsed by ``Neuron/Anim.cpp`` (``anim_LoadFromBuffer``).

Usage:
    python pie2fbx.py model.pie [animation.json] [-o out.fbx]

See FORMAT_MAPPING.md for the full field-by-field mapping rationale.
"""

import argparse
import json
import os
import sys

from fbx_ascii import FbxNode, array_node, write_fbx

# ---- PIE flag bits (see Neuron/imd.h, Neuron/rendmode.h) ------------------
IV_IMD_XTEX = 0x00000200       # model header: a texture page is referenced
POLY_TEX = 0x00000200          # polygon has per-vertex texture coordinates
POLY_TEXANIM = 0x00004000      # polygon carries a texture-animation block

# ANI engine constants (Neuron/maxpidef.h, Neuron/Anim.cpp).
INT_SCALE = 1000.0             # pos divisor; also scale where 1000 == identity
# Rotation: engine computes angle*DEG_1/INT_SCALE in 65536-per-turn units,
# which reduces to (ANI rotation value / 1000) degrees.

# FBX time unit: one second == 46186158000 "ktime" ticks.
FBX_KTIME = 46186158000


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
        self.levels = []      # list of PieLevel


def _consume_bsp(tokens, pos, node_count):
    """Skip a BSP block. Each node is: leftlink, fwd-list..-1, back-list..-1,
    rightlink (see Neuron/Imdload.cpp _imd_load_bsp)."""
    for _ in range(node_count):
        pos += 1                       # left link
        while int(tokens[pos]) != -1:  # forward polygon list
            pos += 1
        pos += 1
        while int(tokens[pos]) != -1:  # backward polygon list
            pos += 1
        pos += 1
        pos += 1                       # right link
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
            tex_name = " ".join(name_parts)
            tex_w = int(take())
            tex_h = int(take())
            model.texture = (tex_name, tex_w, tex_h)
        elif directive == "NOTEXTURE":
            take()              # index
            take()             # placeholder name
            take()
            take()             # width / height -> untextured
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
        point_count = int(take())
        for _ in range(point_count):
            level.points.append((int(take()), int(take()), int(take())))

        if take().upper() != "POLYGONS":
            raise ValueError("%s: expected POLYGONS directive" % path)
        poly_count = int(take())
        for _ in range(poly_count):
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

        while pos < len(tokens) and tokens[pos].upper() in ("CONNECTORS", "BSP"):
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
# ANI parsing (JSON animation script -> normalised keyframe tracks)
# ==========================================================================

class AniTrack:
    """One animated object: a list of per-frame transforms."""
    def __init__(self, name):
        self.name = name
        self.frames = []   # list of dicts: frame, pos, rot, scale (engine units)


class AniData:
    def __init__(self):
        self.kind = "none"     # "frames" or "trans"
        self.model = ""
        self.frame_count = 0
        self.frame_rate = 1
        self.tracks = []       # list of AniTrack
        self.frame_levels = [] # for "frames": level shown at each step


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


# ==========================================================================
# FBX construction
# ==========================================================================

class FbxBuilder:
    def __init__(self):
        self._next_id = 1000000
        self.objects = []        # FbxNodes inside Objects
        self.connections = []    # FbxNodes inside Connections
        self.def_counts = {}     # ObjectType -> count

    def new_id(self):
        self._next_id += 1
        return self._next_id

    def add_object(self, node, def_type):
        self.objects.append(node)
        self.def_counts[def_type] = self.def_counts.get(def_type, 0) + 1
        return node

    def connect_oo(self, child_id, parent_id):
        self.connections.append(FbxNode("C", ["OO", child_id, parent_id]))

    def connect_op(self, child_id, parent_id, prop):
        self.connections.append(FbxNode("C", ["OP", child_id, parent_id, prop]))


def _prop(name, type1, type2, flags, *values):
    return FbxNode("P", [name, type1, type2, flags, *values])


def _properties70(props):
    node = FbxNode("Properties70")
    node.children = props
    return node


def build_geometry(builder, bare_name, level, texture):
    """Create a Geometry node for one PIE level."""
    vertices = []
    for x, y, z in level.points:
        vertices.extend((x, y, z))

    poly_index = []
    normals = []
    uvs = []
    tex_w = texture[1] if texture else 256
    tex_h = texture[2] if texture else 256

    for poly in level.polys:
        indices = poly["indices"]
        for slot, idx in enumerate(indices):
            poly_index.append(idx if slot != len(indices) - 1 else (-idx - 1))

        normal = polygon_normal(level.points, indices)
        for _ in indices:
            normals.extend(normal)

        if poly["uvs"]:
            for u, v in poly["uvs"]:
                # PIE UVs are texture pixels with a top-left origin; FBX wants
                # normalised coordinates with a bottom-left origin.
                uvs.extend((u / tex_w, 1.0 - v / tex_h))
        else:
            for _ in indices:
                uvs.extend((0.0, 0.0))

    geom_id = builder.new_id()
    geom = FbxNode("Geometry", [geom_id, "Geometry::" + bare_name, "Mesh"])
    geom.add(array_node("Vertices", vertices))
    geom.add(array_node("PolygonVertexIndex", poly_index))
    geom.add(FbxNode("GeometryVersion", [124]))

    normal_layer = geom.add(FbxNode("LayerElementNormal", [0]))
    normal_layer.add(FbxNode("Version", [102]))
    normal_layer.add(FbxNode("Name", [""]))
    normal_layer.add(FbxNode("MappingInformationType", ["ByPolygonVertex"]))
    normal_layer.add(FbxNode("ReferenceInformationType", ["Direct"]))
    normal_layer.add(array_node("Normals", normals))

    uv_layer = geom.add(FbxNode("LayerElementUV", [0]))
    uv_layer.add(FbxNode("Version", [101]))
    uv_layer.add(FbxNode("Name", ["map1"]))
    uv_layer.add(FbxNode("MappingInformationType", ["ByPolygonVertex"]))
    uv_layer.add(FbxNode("ReferenceInformationType", ["Direct"]))
    uv_layer.add(array_node("UV", uvs))

    mat_layer = geom.add(FbxNode("LayerElementMaterial", [0]))
    mat_layer.add(FbxNode("Version", [101]))
    mat_layer.add(FbxNode("Name", [""]))
    mat_layer.add(FbxNode("MappingInformationType", ["AllSame"]))
    mat_layer.add(FbxNode("ReferenceInformationType", ["IndexToDirect"]))
    mat_layer.add(array_node("Materials", [0]))

    layer = geom.add(FbxNode("Layer", [0]))
    layer.add(FbxNode("Version", [100]))
    for type_name in ("LayerElementNormal", "LayerElementUV",
                      "LayerElementMaterial"):
        element = layer.add(FbxNode("LayerElement"))
        element.add(FbxNode("Type", [type_name]))
        element.add(FbxNode("TypedIndex", [0]))

    builder.add_object(geom, "Geometry")
    return geom_id


def build_model(builder, bare_name, model_type, extra_props=None,
                translation=(0, 0, 0)):
    model_id = builder.new_id()
    model = FbxNode("Model", [model_id, "Model::" + bare_name, model_type])
    model.add(FbxNode("Version", [232]))
    props = [
        _prop("Lcl Translation", "Lcl Translation", "", "A",
              float(translation[0]), float(translation[1]),
              float(translation[2])),
        _prop("Lcl Rotation", "Lcl Rotation", "", "A", 0.0, 0.0, 0.0),
        _prop("Lcl Scaling", "Lcl Scaling", "", "A", 1.0, 1.0, 1.0),
    ]
    if extra_props:
        props.extend(extra_props)
    model.add(_properties70(props))
    model.add(FbxNode("Shading", [True]))
    model.add(FbxNode("Culling", ["CullingOff"]))
    builder.add_object(model, "Model")
    return model_id


def build_material(builder, bare_name):
    material_id = builder.new_id()
    material = FbxNode("Material", [material_id, "Material::" + bare_name, ""])
    material.add(FbxNode("Version", [102]))
    material.add(FbxNode("ShadingModel", ["phong"]))
    material.add(_properties70([
        _prop("AmbientColor", "Color", "", "A", 0.2, 0.2, 0.2),
        _prop("DiffuseColor", "Color", "", "A", 0.8, 0.8, 0.8),
        _prop("SpecularColor", "Color", "", "A", 0.0, 0.0, 0.0),
        _prop("Shininess", "Number", "", "A", 16.0),
        _prop("EmissiveColor", "Color", "", "A", 0.0, 0.0, 0.0),
    ]))
    builder.add_object(material, "Material")
    return material_id


def build_texture(builder, file_name):
    video_id = builder.new_id()
    video = FbxNode("Video", [video_id, "Video::" + file_name, "Clip"])
    video.add(FbxNode("Type", ["Clip"]))
    video.add(FbxNode("FileName", [file_name]))
    video.add(FbxNode("RelativeFilename", [file_name]))
    builder.add_object(video, "Video")

    texture_id = builder.new_id()
    texture = FbxNode("Texture", [texture_id, "Texture::" + file_name, ""])
    texture.add(FbxNode("Type", ["TextureVideoClip"]))
    texture.add(FbxNode("Version", [202]))
    texture.add(FbxNode("TextureName", ["Texture::" + file_name]))
    texture.add(FbxNode("FileName", [file_name]))
    texture.add(FbxNode("RelativeFilename", [file_name]))
    texture.add(FbxNode("ModelUVTranslation", [0.0, 0.0]))
    texture.add(FbxNode("ModelUVScaling", [1.0, 1.0]))
    builder.add_object(texture, "Texture")

    builder.connect_oo(video_id, texture_id)
    return texture_id


def build_anim_curve(builder, key_times, key_values):
    curve_id = builder.new_id()
    curve = FbxNode("AnimationCurve", [curve_id, "AnimCurve::", ""])
    curve.add(FbxNode("Default", [0.0]))
    curve.add(FbxNode("KeyVer", [4009]))
    curve.add(array_node("KeyTime", list(key_times)))
    curve.add(array_node("KeyValueFloat", [float(v) for v in key_values]))
    curve.add(array_node("KeyAttrFlags", [24836]))
    curve.add(array_node("KeyAttrDataFloat", [0.0, 0.0, 0.0, 0.0]))
    curve.add(array_node("KeyAttrRefCount", [len(key_times)]))
    builder.add_object(curve, "AnimationCurve")
    return curve_id


def build_anim_curve_node(builder, layer_id, model_id, channel, key_times,
                           axis_values):
    """channel is the Model property name; axis_values is (xs, ys, zs)."""
    node_id = builder.new_id()
    node = FbxNode("AnimationCurveNode",
                   [node_id, "AnimCurveNode::" + channel, ""])
    node.add(_properties70([
        _prop("d|X", "Number", "", "A", float(axis_values[0][0])),
        _prop("d|Y", "Number", "", "A", float(axis_values[1][0])),
        _prop("d|Z", "Number", "", "A", float(axis_values[2][0])),
    ]))
    builder.add_object(node, "AnimationCurveNode")
    builder.connect_oo(node_id, layer_id)
    builder.connect_op(node_id, model_id, channel)

    for axis_name, values in zip(("d|X", "d|Y", "d|Z"), axis_values):
        curve_id = build_anim_curve(builder, key_times, values)
        builder.connect_op(curve_id, node_id, axis_name)
    return node_id


def build_animation(builder, ani, model_ids_by_track):
    """Emit AnimationStack/Layer/CurveNode/Curve objects for an ANI."""
    stack_id = builder.new_id()
    end_ktime = int(round(ani.frame_count / ani.frame_rate * FBX_KTIME))
    stack = FbxNode("AnimationStack",
                    [stack_id, "AnimStack::" + (ani.model or "Take 001"), ""])
    stack.add(_properties70([
        _prop("LocalStart", "KTime", "Time", "", 0),
        _prop("LocalStop", "KTime", "Time", "", end_ktime),
        _prop("ReferenceStart", "KTime", "Time", "", 0),
        _prop("ReferenceStop", "KTime", "Time", "", end_ktime),
    ]))
    builder.add_object(stack, "AnimationStack")

    layer_id = builder.new_id()
    layer = FbxNode("AnimationLayer", [layer_id, "AnimLayer::BaseLayer", ""])
    builder.add_object(layer, "AnimationLayer")
    builder.connect_oo(layer_id, stack_id)

    for track, model_id in zip(ani.tracks, model_ids_by_track):
        key_times = [int(round(i / ani.frame_rate * FBX_KTIME))
                     for i in range(len(track.frames))]

        translate = ([], [], [])
        rotate = ([], [], [])
        scale = ([], [], [])
        for frame in track.frames:
            for axis in range(3):
                translate[axis].append(frame["pos"][axis] / INT_SCALE)
                rotate[axis].append(frame["rot"][axis] / INT_SCALE)
                scale[axis].append(frame["scale"][axis] / INT_SCALE)

        build_anim_curve_node(builder, layer_id, model_id, "Lcl Translation",
                              key_times, translate)
        build_anim_curve_node(builder, layer_id, model_id, "Lcl Rotation",
                              key_times, rotate)
        build_anim_curve_node(builder, layer_id, model_id, "Lcl Scaling",
                              key_times, scale)


def _header_nodes(builder, model_name):
    header = FbxNode("FBXHeaderExtension")
    header.add(FbxNode("FBXHeaderVersion", [1003]))
    header.add(FbxNode("FBXVersion", [7400]))
    creator = header.add(FbxNode("SceneInfo",
                                 ["SceneInfo::GlobalInfo", "UserData"]))
    creator.add(FbxNode("Type", ["UserData"]))
    creator.add(FbxNode("Version", [100]))

    global_settings = FbxNode("GlobalSettings")
    global_settings.add(FbxNode("Version", [1000]))
    global_settings.add(_properties70([
        _prop("UpAxis", "int", "Integer", "", 1),
        _prop("UpAxisSign", "int", "Integer", "", 1),
        _prop("FrontAxis", "int", "Integer", "", 2),
        _prop("FrontAxisSign", "int", "Integer", "", 1),
        _prop("CoordAxis", "int", "Integer", "", 0),
        _prop("CoordAxisSign", "int", "Integer", "", 1),
        _prop("UnitScaleFactor", "double", "Number", "", 1.0),
    ]))

    documents = FbxNode("Documents")
    documents.add(FbxNode("Count", [1]))
    doc = documents.add(FbxNode("Document", [builder.new_id(),
                                             "Scene", "Scene"]))
    doc.add(FbxNode("RootNode", [0]))

    references = FbxNode("References")
    return header, global_settings, documents, references


def _definitions_node(builder):
    definitions = FbxNode("Definitions")
    definitions.add(FbxNode("Version", [100]))
    total = sum(builder.def_counts.values()) + 1
    definitions.add(FbxNode("Count", [total]))
    global_type = definitions.add(FbxNode("ObjectType", ["GlobalSettings"]))
    global_type.add(FbxNode("Count", [1]))
    for obj_type, count in sorted(builder.def_counts.items()):
        type_node = definitions.add(FbxNode("ObjectType", [obj_type]))
        type_node.add(FbxNode("Count", [count]))
    return definitions


def build_fbx(model, ani, model_name):
    builder = FbxBuilder()

    # Texture / material -------------------------------------------------
    material_id = None
    texture_id = None
    if model.texture:
        material_id = build_material(builder, model.texture[0])
        texture_id = build_texture(builder, model.texture[0])
        builder.connect_op(texture_id, material_id, "DiffuseColor")
    else:
        material_id = build_material(builder, model_name + "_default")

    # Decide which model node acts as the CMO bone for each level --------
    ani_kind = ani.kind if ani else "none"
    root_bone_name = model_name
    level_bone_names = []
    for i in range(len(model.levels)):
        if ani_kind == "trans":
            level_bone_names.append("%s_L%d" % (model_name, i))
        elif ani_kind == "frames":
            level_bone_names.append(root_bone_name)
        else:
            level_bone_names.append(None)

    # Root node ----------------------------------------------------------
    meta = [
        _prop("PIE_Version", "KString", "", "", str(model.version)),
        _prop("PIE_TypeFlags", "KString", "", "", "0x%X" % model.type_flags),
        _prop("PIE_LevelCount", "int", "Integer", "", len(model.levels)),
        _prop("ANI_Type", "KString", "", "", ani_kind),
    ]
    if model.texture:
        meta.append(_prop("PIE_Texture", "KString", "", "",
                           "%s %d %d" % model.texture))
    if ani:
        meta.append(_prop("ANI_FrameRate", "int", "Integer", "",
                           ani.frame_rate))
        meta.append(_prop("ANI_Frames", "int", "Integer", "",
                           ani.frame_count))
        if ani.frame_levels:
            meta.append(_prop("PIE_FrameLevels", "KString", "", "",
                               ",".join(str(v) for v in ani.frame_levels)))
    root_id = build_model(builder, root_bone_name, "Null", extra_props=meta)
    builder.connect_oo(root_id, 0)

    # Per-level mesh + geometry -----------------------------------------
    level_model_ids = []
    for i, level in enumerate(model.levels):
        bare = "%s_L%d" % (model_name, i)
        geom_id = build_geometry(builder, bare, level, model.texture)

        extra = []
        bone_name = level_bone_names[i]
        if bone_name is not None:
            extra.append(_prop("CMOBone", "KString", "", "", bone_name))
        anim_tex = any(p["texanim"] for p in level.polys)
        if anim_tex:
            extra.append(_prop("PIE_HasTexAnim", "bool", "", "", True))

        model_id = build_model(builder, bare, "Mesh", extra_props=extra)
        level_model_ids.append(model_id)
        builder.connect_oo(model_id, root_id)
        builder.connect_oo(geom_id, model_id)
        builder.connect_oo(material_id, model_id)

        for j, connector in enumerate(level.connectors):
            conn_id = build_model(builder, "%s_conn%d" % (bare, j), "Null",
                                  extra_props=[_prop("PIEConnector", "int",
                                                     "Integer", "", j)],
                                  translation=connector)
            builder.connect_oo(conn_id, model_id)

    # Animation ----------------------------------------------------------
    if ani:
        if ani.kind == "trans":
            track_targets = level_model_ids[:len(ani.tracks)]
            if len(track_targets) < len(ani.tracks):
                raise ValueError(
                    "ANI has %d objects but PIE has %d levels"
                    % (len(ani.tracks), len(model.levels)))
        else:  # frames: the single track drives the shared root node
            track_targets = [root_id]
        build_animation(builder, ani, track_targets)

    # Assemble document --------------------------------------------------
    header, global_settings, documents, references = _header_nodes(
        builder, model_name)

    objects_node = FbxNode("Objects")
    objects_node.children = builder.objects
    connections_node = FbxNode("Connections")
    connections_node.children = builder.connections
    definitions = _definitions_node(builder)

    takes = FbxNode("Takes")
    takes.add(FbxNode("Current", [ani.model if ani else ""]))

    return [header, global_settings, documents, references, definitions,
            objects_node, connections_node, takes]


# ==========================================================================
# Entry point
# ==========================================================================

def main(argv=None):
    parser = argparse.ArgumentParser(
        description="Convert a PIE model (+ optional ANI) to ASCII FBX.")
    parser.add_argument("pie", help="input .pie model file")
    parser.add_argument("ani", nargs="?",
                        help="optional .json animation script")
    parser.add_argument("-o", "--output", help="output .fbx path")
    args = parser.parse_args(argv)

    model = parse_pie(args.pie)
    ani = parse_ani(args.ani) if args.ani else None

    model_name = os.path.splitext(os.path.basename(args.pie))[0]
    output = args.output or (os.path.splitext(args.pie)[0] + ".fbx")

    root_nodes = build_fbx(model, ani, model_name)
    write_fbx(output, root_nodes)

    print("pie2fbx: wrote %s (%d level(s)%s)" % (
        output, len(model.levels),
        ", %s animation" % ani.kind if ani else ""))
    return 0


if __name__ == "__main__":
    sys.exit(main())
