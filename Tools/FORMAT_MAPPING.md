# PIE / ANI → glTF → CMO Conversion

This directory contains two asset converters and this document, which records
how every field of the source formats is mapped along the pipeline.

```
  model.pie  ─┐
              ├─► pie2gltf.py ─► model.gltf + model.bin ─► gltf2cmo.py ─► model.cmo
  anim.json  ─┘   (glTF 2.0)                                              (binary CMO)
```

| File           | Purpose                                                |
|----------------|--------------------------------------------------------|
| `pie2gltf.py`  | PIE model (+ optional ANI animation) → glTF 2.0        |
| `gltf2cmo.py`  | glTF 2.0 → CMO binary                                  |

glTF 2.0 is the interim format because it imports natively into Blender and
other DCC tools — the intermediate is genuinely editable — while remaining a
text (JSON) file. ASCII FBX was evaluated first and rejected: Blender's
importer only accepts *binary* FBX (see §5).

## Usage

```sh
python pie2gltf.py model.pie [animation.json] [-o model.gltf]
python gltf2cmo.py model.gltf [-o model.cmo]
```

`python` is CPython 3.x; no third-party packages are required. `pie2gltf.py`
writes `model.gltf` (JSON) plus a side-car `model.bin` (the binary buffer);
keep them together. If `-o` is omitted the output path is the input path with
the extension swapped.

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
* **UVs** are texture *pixels* with an upper-left origin (e.g. `0..255`).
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

## 2. PIE / ANI → glTF (`pie2gltf.py`)

Output is glTF 2.0. The scene is a root node with one child node per PIE
level; each level node references a `mesh` with a single triangle `primitive`.

### 2.1 Geometry

glTF primitives are per-vertex indexed triangle lists, so `pie2gltf` does the
triangulation and vertex de-duplication here (PIE has per-polygon normals and
per-polygon-vertex UVs, so shared points are split where those differ).

| PIE                              | glTF                                               |
|----------------------------------|----------------------------------------------------|
| `LEVEL` *i*                      | a `mesh` (one primitive) + a `node` referencing it, child of the root node |
| `POINTS` `x y z`                 | `POSITION` accessor (per unique vertex)            |
| `POLYGONS` triangles/quads       | fan-triangulated into the `indices` accessor       |
| derived per-polygon normal       | `NORMAL` accessor                                  |
| `POLYGONS` `u v` (texture pixels)| `TEXCOORD_0` accessor — `u/texW`, `v/texH` (normalised; **no V flip** — glTF and PIE share an upper-left origin) |
| `TEXTURE name w h`               | `material.pbrMetallicRoughness.baseColorTexture` → `texture` → `image` (`uri` = the DDS name) |
| `CONNECTORS x y z`               | empty child `node` with `translation` = position and `extras.PIEConnector` |
| `TYPE` flags, texture size, etc. | `extras` on the root node (`PIE_*` keys)           |
| `BSP` tree                       | **dropped** (render-acceleration data; rebuildable)|

All vertex/index data lives in the binary buffer (`model.bin`); accessors and
buffer-views describe it.

### 2.2 Animation

A PIE/ANI animation is rigid (whole-object transforms), which is exactly what
glTF node-transform animation expresses, so no skeleton is fabricated in the
interim — animation `channels` drive node `translation`/`rotation`/`scale`.

| ANI                       | glTF                                                      |
|---------------------------|-----------------------------------------------------------|
| `frameRate`, `frames`     | sampler `input` accessor — key times = `frame/frameRate` seconds |
| `frames`-type track       | drives the **root** node; each level node tagged `extras.CMOBone` = root |
| `trans` object *i*        | drives level node *i*; that node tagged `extras.CMOBone` = itself |
| `pos / 1000`              | `translation` channel (VEC3)                              |
| `rotation / 1000` degrees | `rotation` channel — Euler XYZ converted to a **quaternion** (VEC4) |
| `scale / 1000`            | `scale` channel (VEC3)                                    |
| `frames`-type `frame`     | recorded as `extras.PIE_FrameLevels` on the root (see §4) |

`CMOBone` is a tool-specific `extras` key naming the node that becomes the
mesh's rigid bone downstream. It is the explicit, in-file contract between the
two converters, and Blender preserves `extras` as object custom properties.

---

## 3. glTF → CMO (`gltf2cmo.py`)

All PIE levels become **sub-meshes of a single CMO mesh** (CMO sub-meshes each
reference their own vertex/index buffer). A glTF primitive is already a flat
per-vertex indexed triangle list, so it maps almost directly onto a CMO
vertex/index buffer.

### 3.1 Geometry

| glTF                                  | CMO                                              |
|---------------------------------------|--------------------------------------------------|
| each mesh-node primitive              | one vertex buffer + one index buffer + one `SubMesh` |
| `POSITION` / `NORMAL` / `TEXCOORD_0`  | `Vertex` { Position, Normal, Tangent, color, TexCoord } |
| `indices`                             | 16-bit index buffer; `SubMesh.PrimCount` = triangle count |
| `TEXCOORD_0`                          | copied unchanged (glTF and CMO/DirectX share an upper-left origin) |
| —                                     | `Tangent` = `(1,0,0,1)` placeholder; `color` = `0xFFFFFFFF` |
| `material` + `baseColorTexture`       | `Material` struct; image `uri` → texture slot 0  |
| all vertices                          | `MeshExtents` (center, radius, min, max)         |

A primitive with > 65535 vertices is rejected (CMO index buffers are 16-bit).

### 3.2 Skeleton & animation (synthetic rigid skeleton)

CMO animation is skeletal, so each distinct `CMOBone` target becomes one CMO
`Bone`, and every mesh is rigidly skinned to its bone (`SkinningVertex` with
`boneIndex[0]` set, `boneWeight[0] = 1.0`).

| glTF                                      | CMO                                          |
|-------------------------------------------|----------------------------------------------|
| distinct `extras.CMOBone` names           | `Bone[]` (`ParentIndex = −1`, flat; bind/inv-bind/local = identity) |
| mesh node → its `CMOBone`                 | `SkinningVertex` buffer, full weight to that bone |
| animation `channels` targeting a bone node| `Keyframe[]` — `Time` (seconds), `Transform` = `Scale·Rotation·Translation` (rotation rebuilt from the quaternion) |
| animation time range                      | `Clip` `StartTime` / `EndTime`; `keys` = total keyframes across all bones |
| no `CMOBone` anywhere                     | skeleton flag = 0; no skinning/bones/clips written |

If the glTF has no animation, the CMO is geometry-only (skeleton flag `0`, an
empty skinning-buffer count, and the file ends after `MeshExtents`).

---

## 4. Decisions & known limitations

* **Coordinate system** — positions pass through unchanged (Y-up, 1 PIE
  unit = 1 glTF/CMO unit). No axis or handedness conversion is applied
  (glTF is right-handed, CMO/DirectX left-handed); polygon winding and the
  engine-derived normal direction are preserved as-is, so a model may appear
  mirrored in a right-handed viewer. This keeps the round-trip exact.
* **`frames`-type animation** — CMO has no mesh-visibility track, so the
  flip-book "show level *k* at frame *t*" behaviour cannot be reproduced. The
  transform track is baked onto a single root bone and **all** level meshes are
  emitted as sub-meshes (visible together). The original frame→level list is
  preserved in the glTF as `extras.PIE_FrameLevels` for reference.
* **BSP trees** are dropped — they are a legacy render-acceleration structure
  derived from the polygons, not source data.
* **Texture animation** (`0x4000` polygons) — UVs are still converted; the
  scrolling-animation block itself is not represented and is dropped.
* **Connectors** survive into the glTF as empty nodes but are not part of the
  CMO format, so `gltf2cmo` ignores them.
* **DDS textures** — glTF nominally expects PNG/JPEG; the `.dds` filename is
  kept verbatim as the `image.uri` so the reference reaches the CMO. Blender
  imports the mesh but will not display the texture itself.
* **Tangents / vertex colour** — PIE supplies neither; CMO vertices get a
  placeholder tangent `(1,0,0,1)` and opaque-white colour.
* **CMO strings** are written as a `UINT` character count followed by
  UTF-16-LE characters with **no** null terminator, matching `cmodump.cpp`.
* `gltf2cmo.py` targets the glTF subset emitted by `pie2gltf.py`; it is not a
  general-purpose glTF importer.

---

## 5. Validation status

* **Conversion coverage** — all 516 PIE assets and all 10 ANI scripts in
  `Assets/` convert through `pie2gltf.py` → `gltf2cmo.py` without error.
* **CMO layout** — every produced CMO re-parses cleanly against the
  `cmodump.cpp` read order with zero trailing/short bytes; spot-checked
  positions, normals, UVs, materials and keyframe counts against the sources.
* **Editor import** — Blender 4.0.2 imports the glTF output successfully:
  meshes, sub-objects and animation actions all load. (The earlier ASCII-FBX
  prototype failed here — Blender rejects ASCII FBX with
  `ASCII FBX files are not supported`; its importer is binary-only. That is
  why the pipeline uses glTF.)

## 6. Follow-ups

1. **Round-trip importing.** `gltf2cmo.py` reads the glTF subset that
   `pie2gltf.py` emits. Ingesting an arbitrary DCC-edited, re-exported glTF
   would need a more tolerant reader: interleaved buffer views, sparse
   accessors, multiple primitives per mesh, 8/16/32-bit index types, and a
   fallback when `extras.CMOBone` is absent (e.g. infer bones from glTF
   `skins`). Blender does preserve `extras` as custom properties, so the
   annotation itself survives an edit round-trip.
2. **`frames`-type flip-book animation** has no CMO representation (see §4);
   only a different runtime model format could carry it.
3. **Texture format** — if the CMO consumer needs in-tool texture preview,
   convert the referenced `.dds` pages to PNG and update the `image.uri`.
