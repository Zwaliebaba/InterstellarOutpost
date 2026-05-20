# PIE → glTF → CMO Conversion

This directory contains two asset converters and this document, which records
how every field of the formats is mapped along the pipeline.

```
  model.pie ─► pie2gltf.py ─► model.gltf + model.bin ─► gltf2cmo.py ─► model.cmo
               (geometry)     (glTF 2.0 — editable)                    (binary CMO)
```

| File           | Purpose                                                |
|----------------|--------------------------------------------------------|
| `pie2gltf.py`  | PIE model → glTF 2.0 (geometry, materials, connectors) |
| `gltf2cmo.py`  | glTF 2.0 → CMO binary (geometry, and a rig if present) |

glTF 2.0 is the interim format because it imports natively into Blender and
other DCC tools, so the model can be inspected and **rigged by hand** there.
`pie2gltf` produces only geometry; any skeleton/animation is authored in the
DCC tool and carried into the CMO by `gltf2cmo` (see §4).

## Usage

```sh
python pie2gltf.py model.pie [-o model.gltf]
python gltf2cmo.py model.gltf [-o model.cmo]
```

`python` is CPython 3.x; no third-party packages are required. `pie2gltf.py`
writes `model.gltf` (JSON) plus a side-car `model.bin` (the binary buffer);
keep them together. If `-o` is omitted the output path is the input path with
the extension swapped.

---

## 1. Formats

### 1.1 PIE (model — input)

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

### 1.2 CMO (compiled mesh object — output)

Binary mesh format from the Visual Studio 3D content pipeline, per
[`cmodump.cpp`](https://raw.githubusercontent.com/wiki/Microsoft/DirectXMesh/cmodump.cpp).
One file holds `N` meshes; each mesh holds materials, sub-meshes, index/vertex
buffers, optional rigid-skin data, extents, and an optional skeleton +
animation clip. Strings are `UINT` character-count + UTF-16-LE characters
(no null terminator). All structs use 1-byte packing.

---

## 2. PIE → glTF (`pie2gltf.py`)

Output is glTF 2.0. The scene is a root node with one child node per PIE
level; each level node references a `mesh` with a single triangle `primitive`.
This stage carries **geometry only** — no animation.

### 2.1 Geometry

glTF primitives are per-vertex indexed triangle lists, so `pie2gltf` does the
triangulation and vertex de-duplication here (PIE has per-polygon normals and
per-polygon-vertex UVs, so shared points are split where those differ).

| PIE                              | glTF                                               |
|----------------------------------|----------------------------------------------------|
| `LEVEL` *i*                      | a `mesh` (one primitive) + a `node` referencing it, child of the root node |
| `POINTS` `x y z`                 | `POSITION` accessor (per unique vertex)            |
| `POLYGONS` triangles/quads       | fan-triangulated into the `indices` accessor       |
| `POLYGONS` `u v` (texture pixels)| `TEXCOORD_0` accessor — `u/texW`, `v/texH` (normalised; **no V flip** — glTF and PIE share an upper-left origin) |
| `TEXTURE name w h`               | `material.pbrMetallicRoughness.baseColorTexture` → `texture` → `image` (`uri` = the DDS name) |
| `CONNECTORS x y z`               | empty child `node` with `translation` = position and `extras.PIEConnector` |
| `TYPE` flags, texture size, etc. | `extras` on the root node (`PIE_*` keys)           |
| `BSP` tree                       | **dropped** (render-acceleration data; rebuildable)|

### 2.2 Normals

PIE stores no normals. `pie2gltf` computes a flat per-polygon normal the same
way the engine does (`Transform::SurfaceNormal`: `n = (p_last − p0) × (p1 − p0)`,
normalised) and assigns it to every vertex of the polygon. Because a shared
point then carries different normals on different polygons, the de-dup step
splits it — the result is **faceted/flat shading**, matching the engine. Smooth
shading, if wanted, is a recalculation done in the DCC tool after import.

---

## 3. glTF → CMO (`gltf2cmo.py`)

All mesh nodes become **sub-meshes of a single CMO mesh** (each CMO sub-mesh
references its own vertex/index buffer). A glTF primitive is already a flat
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

### 3.2 Normals

`NORMAL` values are read and written verbatim into `Vertex.Normal`
(normalised defensively in case a hand-edited glTF drifted off unit length).
If a primitive has **no** `NORMAL` attribute — possible after hand-editing —
`gltf2cmo` recomputes one per vertex by accumulating adjacent face normals
(`cross(p1−p0, p2−p0)`, glTF/CCW winding) and normalising. CMO stores normals
in the mesh's bind/local space; the runtime rotates them by the bone
transform, so no transform is applied here.

### 3.3 Skeleton & animation (authored in the DCC tool)

`pie2gltf` emits no rig. To get a skeletal CMO, rig the model in the DCC tool
and annotate it so `gltf2cmo` can translate it. The contract is:

* **`extras.CMOBone`** — on every mesh node, a string naming the node that is
  the mesh's bone. (In Blender this is an object custom property; the glTF
  exporter writes object custom properties into `extras`.)
* The named bone node carries the **animation** — standard glTF
  `translation` / `rotation` (quaternion) / `scale` channels.

`gltf2cmo` then builds a synthetic **rigid** skeleton:

| glTF                                      | CMO                                          |
|-------------------------------------------|----------------------------------------------|
| distinct `extras.CMOBone` names           | `Bone[]` (`ParentIndex = −1`, flat; bind / inverse-bind / local = identity) |
| mesh node → its `CMOBone`                 | `SkinningVertex` buffer, full weight (`1.0`) to that bone |
| animation `channels` targeting a bone node| `Keyframe[]` — `Time` (seconds), `Transform` = `Scale·Rotation·Translation` (rotation rebuilt from the quaternion) |
| animation time range                      | `Clip` `StartTime` / `EndTime`; `keys` = total keyframes across all bones |
| no `CMOBone` on any mesh node             | skeleton flag = 0; CMO is geometry-only (no skinning/bones/clips) |

Each mesh is rigidly skinned to one bone, so multiple sub-meshes can each ride
their own bone — which is the intended use for hand-built rigs (e.g. a
rotating turret as a child bone).

---

## 4. Decisions & known limitations

* **Coordinate system** — positions pass through unchanged (Y-up, 1 PIE
  unit = 1 glTF/CMO unit). No axis or handedness conversion is applied
  (glTF is right-handed, CMO/DirectX left-handed); polygon winding and the
  engine-derived normal direction are preserved as-is, so a model may appear
  mirrored in a right-handed viewer. This keeps the round-trip exact.
* **No ANI input.** The `Assets/Anims/` JSON animation scripts are *not*
  consumed; `pie2gltf` converts the model only. Animation is authored in the
  DCC tool (§3.3).
* **BSP trees** are dropped — a legacy render-acceleration structure derived
  from the polygons, not source data.
* **Texture animation** (`0x4000` polygons) — UVs are still converted; the
  scrolling-animation block itself is not represented and is dropped.
* **Connectors** survive into the glTF as empty nodes but are not part of the
  CMO format, so `gltf2cmo` ignores them. They are useful anchors when hand-
  rigging (e.g. a turret bone placed at a connector).
* **DDS textures** — glTF nominally expects PNG/JPEG; the `.dds` filename is
  kept verbatim as the `image.uri` so the reference reaches the CMO. Blender
  imports the mesh but will not display the texture itself.
* **Tangents / vertex colour** — PIE supplies neither; CMO vertices get a
  placeholder tangent `(1,0,0,1)` and opaque-white colour.
* **CMO strings** are written as a `UINT` character count followed by
  UTF-16-LE characters with **no** null terminator, matching `cmodump.cpp`.
* `gltf2cmo.py` targets the glTF subset emitted by `pie2gltf.py` (extended
  with the §3.3 rig annotations); it is not a general-purpose glTF importer.

---

## 5. Validation status

* **Conversion coverage** — all 516 PIE assets in `Assets/` convert through
  `pie2gltf.py` → `gltf2cmo.py` without error.
* **CMO layout** — every produced CMO re-parses cleanly against the
  `cmodump.cpp` read order with zero trailing/short bytes; spot-checked
  positions, normals, UVs and materials against the sources.
* **Skeleton path** — a hand-authored test rig (a mesh tagged `extras.CMOBone`
  with a rotation animation on the bone node) converts to a CMO with the
  expected bone, `SkinningVertex` buffer, and `Clip`; the keyframe matrices
  match the source quaternions.
* **Normal fallback** — a glTF primitive with the `NORMAL` attribute removed
  converts, with `gltf2cmo` recomputing unit-length normals.
* **Editor import** — Blender 4.0.2 imports the `pie2gltf` output (meshes,
  sub-objects). glTF object custom properties survive an import/export round
  trip, so the `CMOBone` annotation can be set in Blender.

## 6. Follow-ups

1. **General glTF import.** `gltf2cmo.py` reads the glTF subset emitted by
   `pie2gltf.py` plus the §3.3 rig annotations. An arbitrary DCC-exported glTF
   may use interleaved buffer views, sparse accessors, multiple primitives per
   mesh, or a real `skin` with `JOINTS_0`/`WEIGHTS_0` instead of the
   `extras.CMOBone` convention — supporting those would broaden the importer.
2. **Texture animation** — the dropped `0x4000` scrolling effect could be
   carried as a `KHR_texture_transform` animation in glTF.
3. **Texture format** — convert the referenced `.dds` pages to PNG and update
   `image.uri` if in-tool texture preview is needed.
