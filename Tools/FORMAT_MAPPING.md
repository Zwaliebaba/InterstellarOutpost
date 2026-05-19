# PIE / ANI → FBX → CMO Conversion

This directory contains two asset converters and this document, which records
how every field of the source formats is mapped along the pipeline.

```
  model.pie  ─┐
              ├─► pie2fbx.py ─► model.fbx ─► fbx2cmo.py ─► model.cmo
  anim.json  ─┘   (ASCII FBX)                              (binary CMO)
```

| File             | Purpose                                              |
|------------------|------------------------------------------------------|
| `pie2fbx.py`     | PIE model (+ optional ANI animation) → ASCII FBX     |
| `fbx2cmo.py`     | ASCII FBX → CMO binary                               |
| `fbx_ascii.py`   | Shared minimal ASCII-FBX reader/writer               |

## Usage

```sh
python pie2fbx.py model.pie [animation.json] [-o model.fbx]
python fbx2cmo.py model.fbx [-o model.cmo]
```

`python` is CPython 3.x; no third-party packages are required. If `-o` is
omitted the output path is the input path with the extension swapped.

---

## 1. Source formats

### 1.1 PIE (model)

PIE is the ASCII model format parsed by `Neuron/Imdload.cpp`
(`iV_ProcessIMD`). Coordinates are integers, Y-up.

```
PIE 2                                     ; magic + version
TYPE 200                                  ; model flags (hex)
TEXTURE 0 page-12-player buildings.dds 256 256   ; if flags & 0x200
LEVELS 4                                  ; LOD / sub-object count
LEVEL 1
  POINTS 16        ; <x y z> ...
  POLYGONS 5       ; <hexFlags> <n> <idx..n> [texAnim:4] [u v ..n]
  CONNECTORS 2     ; optional <x y z> attachment points
  BSP 25           ; optional render-acceleration tree
LEVEL 2
  ...
```

* **Polygon flags** — `0x200` = textured (per-vertex UVs follow),
  `0x4000` = texture-animation block follows, `0x2000` = no back-face cull.
* **UVs** are texture *pixels* with a top-left origin (e.g. `0..255`).
* A PIE has **no normals**; the engine derives a flat per-polygon normal with
  `Transform::SurfaceNormal` — `n = (p_last − p0) × (p1 − p0)`.

### 1.2 ANI (animation)

Despite the name, animations are JSON files in `Assets/Anims/`, parsed by
`Neuron/Anim.cpp` (`anim_LoadFromBuffer`). Two kinds exist:

* **`frames`** — one logical object; each state names the PIE *level* to
  display plus a transform. A mesh-swap (flip-book) animation.
* **`trans`** — one `objects[]` entry per PIE level; each is a persistent
  sub-object with its own per-frame transform track.

```json
{ "type": "frames", "model": "RunAnim.pie", "frames": 4, "frameRate": 10,
  "states": [ { "frame": 0, "pos": [0,0,0],
                "rotation": [0,0,0], "scale": [1000,1000,1000] }, ... ] }
```

Engine units (`Neuron/Anim.cpp`, `INT_SCALE = 1000`, `DEG_1 = 65536/360`):

| ANI field  | Engine conversion                  | Real value           |
|------------|------------------------------------|----------------------|
| `pos`      | `pos / 1000`                       | world units          |
| `rotation` | `rotation * DEG_1 / 1000` (bu)     | **degrees = val/1000**|
| `scale`    | `scale` raw, `1000` = identity     | **factor = val/1000** |

### 1.3 CMO (compiled mesh object)

Binary mesh format from the Visual Studio 3D content pipeline, per
[`cmodump.cpp`](https://raw.githubusercontent.com/wiki/Microsoft/DirectXMesh/cmodump.cpp).
One file holds `N` meshes; each mesh holds materials, sub-meshes, index/vertex
buffers, optional rigid-skin data, extents, and an optional skeleton +
animation clip. Strings are `UINT` character-count + UTF-16-LE characters
(no null terminator). All structs use 1-byte packing.

---

## 2. PIE / ANI → FBX (`pie2fbx.py`)

Output is ASCII FBX 7.4. The scene is a root `Null` node with one mesh node
per PIE level beneath it.

### 2.1 Geometry

| PIE                              | FBX                                                |
|----------------------------------|----------------------------------------------------|
| `LEVEL` *i*                      | `Geometry::<model>_L<i>` + `Model::<model>_L<i>` (`Mesh`), parented to the root |
| `POINTS` `x y z`                 | `Geometry.Vertices` (one xyz triple per point)     |
| `POLYGONS` vertex indices        | `Geometry.PolygonVertexIndex` (last index of each polygon negated as `-i-1`, the FBX polygon-end marker) |
| derived per-polygon normal       | `LayerElementNormal`, `ByPolygonVertex` / `Direct` |
| `POLYGONS` `u v` (texture pixels)| `LayerElementUV` — `u/texW`, `1 − v/texH` (normalised, **origin flipped to bottom-left**) |
| `TEXTURE name w h`               | `Material` + `Texture` + `Video`; `Texture` linked to `Material.DiffuseColor` |
| `CONNECTORS x y z`               | child `Null` node `…_conn<j>` with `Lcl Translation` = position, custom prop `PIEConnector` |
| `TYPE` flags, texture w/h, etc.  | custom string properties on the root node (`PIE_*`)|
| `BSP` tree                       | **dropped** (render-acceleration data; rebuildable)|

Triangles and quads are written as-is — FBX supports n-gons.

### 2.2 Animation

A PIE/ANI animation is rigid (whole-object transforms), so it maps to
standard FBX `AnimationStack` / `AnimationLayer` / `AnimationCurveNode` /
`AnimationCurve` objects driving node `Lcl Translation/Rotation/Scaling`.

| ANI                       | FBX                                                       |
|---------------------------|-----------------------------------------------------------|
| `frameRate`, `frames`     | `AnimationStack` `LocalStop` time; key times = `frame/frameRate` seconds → FBX ktime (`× 46186158000`) |
| `frames`-type track       | drives the **root** node; each `Mesh` node tagged `CMOBone` = root |
| `trans` object *i*        | drives `Model::<model>_L<i>`; that node tagged `CMOBone` = itself |
| `pos / 1000`              | `Lcl Translation` curves                                  |
| `rotation / 1000` degrees | `Lcl Rotation` curves                                     |
| `scale / 1000`            | `Lcl Scaling` curves                                      |
| `frames`-type `frame`     | recorded as `PIE_FrameLevels` on the root (see §4)        |

`CMOBone` is a tool-specific custom property naming the node that becomes the
mesh's rigid bone downstream. It is the explicit, in-file contract between the
two converters.

---

## 3. FBX → CMO (`fbx2cmo.py`)

All PIE levels become **sub-meshes of a single CMO mesh** (CMO sub-meshes each
reference their own vertex/index buffer).

### 3.1 Geometry

| FBX                                   | CMO                                              |
|---------------------------------------|--------------------------------------------------|
| each `Geometry`                       | one vertex buffer + one index buffer + one `SubMesh` |
| polygons                              | fan-triangulated; `SubMesh.PrimCount` = triangle count |
| `Vertices` + `Normals` + `UV`         | `Vertex` { Position, Normal, Tangent, color, TexCoord } |
| shared positions w/ differing UV/normal| duplicated into distinct `Vertex` entries (CMO is a flat indexed buffer) |
| `UV` `v`                              | `1 − v` (origin flipped **back** to DirectX top-left) |
| —                                     | `Tangent` = `(1,0,0,1)` placeholder; `color` = `0xFFFFFFFF` |
| `Material` + linked `Texture`         | `Material` struct; texture filename → texture slot 0 |
| all vertices                          | `MeshExtents` (center, radius, min, max)         |

`Vertex` indices are 16-bit; a sub-mesh with > 65535 vertices is rejected.

### 3.2 Skeleton & animation (synthetic rigid skeleton)

CMO animation is skeletal, so each distinct `CMOBone` target becomes one CMO
`Bone`, and every mesh is rigidly skinned to its bone (`SkinningVertex` with
`boneIndex[0]` set, `boneWeight[0] = 1.0`).

| FBX                                       | CMO                                          |
|-------------------------------------------|----------------------------------------------|
| distinct `CMOBone` names                  | `Bone[]` (`ParentIndex = −1`, flat; bind/inv-bind/local = identity) |
| mesh → its `CMOBone`                      | `SkinningVertex` buffer, full weight to that bone |
| `AnimationCurve` keys on a bone node      | `Keyframe[]` — `Time` (seconds), `Transform` = `Scale·Rotation·Translation` |
| stack duration                            | `Clip` `StartTime` / `EndTime`; `keys` = total keyframes across all bones |
| FBX has no `CMOBone` anywhere             | skeleton flag = 0; no skinning/bones/clips written |

If the FBX has no animation, the CMO is geometry-only (skeleton flag `0`, an
empty skinning-buffer count, and the file ends after `MeshExtents`).

---

## 4. Decisions & known limitations

* **Coordinate system** — positions pass through unchanged (Y-up, 1 PIE
  unit = 1 FBX/CMO unit). No axis or handedness conversion is applied; polygon
  winding and the engine-derived normal direction are preserved as-is.
* **`frames`-type animation** — CMO has no mesh-visibility track, so the
  flip-book "show level *k* at frame *t*" behaviour cannot be reproduced. The
  transform track is baked onto a single root bone and **all** level meshes are
  emitted as sub-meshes (visible together). The original frame→level list is
  preserved in the FBX as `PIE_FrameLevels` for reference.
* **BSP trees** are dropped — they are a legacy render-acceleration structure
  derived from the polygons, not source data.
* **Texture animation** (`0x4000` polygons) — UVs are still converted; the
  scrolling-animation block itself is not represented (flagged on the FBX node
  via `PIE_HasTexAnim`, dropped at the CMO stage).
* **Connectors** survive into the FBX as `Null` nodes but are not part of the
  CMO format, so `fbx2cmo` ignores them.
* **Tangents / vertex colour** — PIE supplies neither; CMO vertices get a
  placeholder tangent `(1,0,0,1)` and opaque-white colour.
* **CMO strings** are written as a `UINT` character count followed by
  UTF-16-LE characters with **no** null terminator, matching `cmodump.cpp`.
* `fbx2cmo.py` targets the FBX subset emitted by `pie2fbx.py`; it is not a
  general-purpose FBX importer.

---

## 5. Validation status

* **Conversion coverage** — all 516 PIE assets and all 10 ANI scripts in
  `Assets/` convert through `pie2fbx.py` → `fbx2cmo.py` without error.
* **CMO layout** — every produced CMO re-parses cleanly against the
  `cmodump.cpp` read order with zero trailing/short bytes.
* **FBX integrity** — output is internally consistent: every `Connections`
  id resolves to a real object, all `PolygonVertexIndex` values are in range,
  normal/UV layer element counts match the polygon-vertex count, and the
  `Definitions` count matches the object count.
* **Editor import — FAILS.** Blender 4.0.2 rejects the output with
  `ASCII FBX files are not supported`. Blender's `io_scene_fbx` importer
  only accepts **binary** FBX. The ASCII FBX written here is editable in a
  *text* editor and by the Autodesk FBX SDK, but **not** in Blender.

## 6. Follow-ups

1. **Editor (Blender) editability.** To make the interim openable in Blender,
   either (a) add a binary-FBX writer to `pie2fbx.py` and a binary-FBX reader
   to `fbx2cmo.py`, or (b) switch the interim to glTF 2.0 — Blender imports it
   natively, `.gltf` is JSON (text, diff-able), and glTF node animation +
   skinning map onto CMO exactly as the FBX path does. A text-only bridge
   (Autodesk FBX Converter / FBX SDK ASCII→binary) also works without code
   changes.
2. **Round-trip importing.** `fbx2cmo.py` only reads the FBX subset that
   `pie2fbx.py` emits. Consuming a DCC-edited, re-exported FBX needs a more
   tolerant reader: arbitrary layer mapping/reference modes, smoothing data,
   pre-triangulated meshes, and a fallback when the `CMOBone` custom property
   is absent (e.g. infer bones from the FBX skin/cluster deformers).
3. **`frames`-type flip-book animation** has no CMO representation (see §4);
   only a different runtime model format could carry it.
