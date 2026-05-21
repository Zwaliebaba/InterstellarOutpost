#pragma once

/*
 * CMOFormat.h - on-disk layout of the CMO (Compiled Mesh Object) format.
 *
 * CMO is the mesh format produced by the Visual Studio 3D content pipeline.
 * A file is little-endian; counts and lengths are 32-bit. Names are stored
 * as non-terminated UTF-16 arrays (length in characters precedes them).
 *
 * The structs below mirror the fixed-size records in the file. Every member
 * is 4-byte, so the records are naturally packed with no padding -- the
 * static_asserts guard against that assumption drifting.
 */

#include <DirectXMath.h>
#include <cstdint>

namespace CMO
{
  // Per-material texture slots in a CMO file. Slot 0 is the diffuse/albedo
  // map; the remaining slots (normal, specular, ...) are not used here.
  constexpr uint32_t kMaxTextures = 8;

  // Material lighting constants (followed in the file by a pixel-shader name
  // and kMaxTextures texture names).
  struct Material
  {
    DirectX::XMFLOAT4   ambient;
    DirectX::XMFLOAT4   diffuse;
    DirectX::XMFLOAT4   specular;
    float               specularPower;
    DirectX::XMFLOAT4   emissive;
    DirectX::XMFLOAT4X4 uvTransform;
  };

  // A submesh: a contiguous index range drawn with one material, indexing
  // into the mesh's vertex/index buffers identified below.
  struct SubMesh
  {
    uint32_t materialIndex;
    uint32_t indexBufferIndex;
    uint32_t vertexBufferIndex;
    uint32_t startIndex;
    uint32_t primCount;
  };

  // VertexPositionNormalTangentColorTexture -- the CMO default vertex.
  struct Vertex
  {
    DirectX::XMFLOAT3 position;
    DirectX::XMFLOAT3 normal;
    DirectX::XMFLOAT4 tangent;
    uint32_t          color; // RGBA
    DirectX::XMFLOAT2 uv;
  };

  // Skinning data for the vertex at the same index in the parallel vertex
  // buffer (skinned meshes only).
  struct SkinningVertex
  {
    uint32_t boneIndex[4];
    float    boneWeight[4];
  };

  struct MeshExtents
  {
    float             centerX, centerY, centerZ;
    float             radius;
    DirectX::XMFLOAT3 aabbMin;
    DirectX::XMFLOAT3 aabbMax;
  };

  struct Bone
  {
    int32_t             parentIndex; // -1 for a root bone
    DirectX::XMFLOAT4X4 invBindPos;
    DirectX::XMFLOAT4X4 bindPos;
    DirectX::XMFLOAT4X4 localTransform;
  };

  // One animation keyframe: a bone's local transform at a point in time.
  struct Keyframe
  {
    uint32_t            boneIndex;
    float               time;
    DirectX::XMFLOAT4X4 transform;
  };

  // Named attachment point carried over from the PIE format. Game code uses
  // connectors as weapon mounts, exhaust/muzzle positions, repair-arm tips,
  // factory delivery points -- anywhere an offset relative to the mesh
  // origin needs to be queried by index. Connectors keep PIE's coordinate
  // convention (no axis flip), so the values match the iVector slots in
  // iIMDShape::connectors when the loader populates them.
  struct Connector
  {
    DirectX::XMFLOAT3 position;
  };

  // PIE-style integer bounds, precomputed by gltf2cmo with the same algorithm
  // as Neuron/Imdload.cpp iV_IMDComputeBounds, so an iIMDShape built from a
  // CMO gets byte-identical selection/collision/visibility metadata without
  // recomputing at load. MeshExtents (above) carries a float AABB + an
  // AABB-centred sphere for the renderer; this carries the four distinct PIE
  // radii and the tight "bouncing-bubble" sphere the game logic expects.
  struct IMDBounds
  {
    int32_t xmin, xmax, ymin, ymax, zmin, zmax; // axis-aligned bounding box
    int32_t radius;     // max box half-extent
    int32_t sradius;    // box diagonal
    int32_t visRadius;  // horizontal extent within the droid-visibility height window
    int32_t oradius;    // tight bounding-sphere radius
    int32_t ocenX, ocenY, ocenZ; // tight bounding-sphere centre
  };

  static_assert(sizeof(Material) == 132, "CMO Material layout mismatch");
  static_assert(sizeof(SubMesh) == 20, "CMO SubMesh layout mismatch");
  static_assert(sizeof(Vertex) == 52, "CMO Vertex layout mismatch");
  static_assert(sizeof(SkinningVertex) == 32, "CMO SkinningVertex layout mismatch");
  static_assert(sizeof(MeshExtents) == 40, "CMO MeshExtents layout mismatch");
  static_assert(sizeof(Bone) == 196, "CMO Bone layout mismatch");
  static_assert(sizeof(Keyframe) == 72, "CMO Keyframe layout mismatch");
  static_assert(sizeof(Connector) == 12, "CMO Connector layout mismatch");
  static_assert(sizeof(IMDBounds) == 52, "CMO IMDBounds layout mismatch");
}
