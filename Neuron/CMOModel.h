#pragma once

/*
 * CMOModel.h - parsed in-memory representation of a CMO mesh asset.
 *
 * CMO::Model::Load parses a .cmo file into the CPU-side structures below.
 * GPU buffers, lit/skinned rendering and animation evaluation are layered on
 * top of this representation in later steps; this header is the parse result
 * only.
 */

#include "CMOFormat.h"

#include <memory>
#include <string>
#include <vector>

namespace CMO
{
  // One material: the lighting constants plus the diffuse texture name. The
  // CMO file also carries a UV transform, a pixel-shader name and seven
  // further texture slots; only the diffuse map and lighting terms are kept.
  struct ModelMaterial
  {
    std::wstring      name;
    std::wstring      diffuseTexture; // texture slot 0; may be empty
    DirectX::XMFLOAT4 ambient = {0.2f, 0.2f, 0.2f, 1.0f};
    DirectX::XMFLOAT4 diffuse = {0.8f, 0.8f, 0.8f, 1.0f};
    DirectX::XMFLOAT4 specular = {0.0f, 0.0f, 0.0f, 1.0f};
    DirectX::XMFLOAT4 emissive = {0.0f, 0.0f, 0.0f, 1.0f};
    float             specularPower = 1.0f;
  };

  struct ModelBone
  {
    std::wstring name;
    Bone         data = {};
  };

  struct AnimationClip
  {
    std::wstring          name;
    float                 startTime = 0.0f;
    float                 endTime = 0.0f;
    std::vector<Keyframe> keyframes;
  };

  // One CMO mesh. Submeshes index into this mesh's own vertex/index buffers;
  // materials, bones and clips are likewise mesh-local. skinningBuffers, when
  // present, run parallel to vertexBuffers.
  struct ModelMesh
  {
    std::wstring                             name;
    std::vector<ModelMaterial>               materials;
    std::vector<SubMesh>                     submeshes;
    std::vector<std::vector<uint16_t>>       indexBuffers;
    std::vector<std::vector<Vertex>>         vertexBuffers;
    std::vector<std::vector<SkinningVertex>> skinningBuffers;
    MeshExtents                              extents = {};
    bool                                     skinned = false;
    std::vector<ModelBone>                   bones; // skinned meshes only
    std::vector<AnimationClip>               clips; // skinned meshes only
  };

  // A parsed .cmo asset (CPU side).
  class Model
  {
  public:
    // Parse a .cmo file. Returns nullptr for a missing or malformed file.
    static std::unique_ptr<Model> Load(const std::wstring& path);

    const std::vector<ModelMesh>& Meshes() const { return m_meshes; }

    // True if any mesh carries a skeleton.
    bool IsSkinned() const;

  private:
    std::vector<ModelMesh> m_meshes;
  };
}
