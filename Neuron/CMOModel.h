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
    std::vector<ModelBone>                   bones;      // skinned meshes only
    std::vector<AnimationClip>               clips;      // skinned meshes only
    std::vector<Connector>                   connectors; // PIE-style attachment points; ordered by original PIE index
    uint32_t                                 numFrames = 0;    // texture-animation frame count (0 = not animated)
    uint32_t                                 animInterval = 0; // texture-animation playback interval
    IMDBounds                                imdBounds = {};   // PIE-style integer bounds for iIMDShape metadata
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

  // One skin matrix per bone, ready for the skinned vertex shader: for a
  // vertex with bone indices b_i and weights w_i, the skinned position is
  //   sum_i( w_i * vertex_pos * Palette[b_i] )    (row-vector convention).
  // Each palette entry is invBindPos[i] * currentWorld[i], so a vertex in its
  // bind pose with the current animation pose evaluates to its animated pose.
  using BonePalette = std::vector<DirectX::XMFLOAT4X4>;

  // Sample one named clip on `mesh` at `time` and return the per-bone palette.
  // `time` is clamped to the clip's [startTime, endTime]. If `mesh` has no
  // skeleton or the clip name is unknown, returns the bind-pose palette.
  BonePalette EvaluateClip(const ModelMesh& mesh, const std::wstring& clipName, float time);

  // The bind-pose palette: all identity matrices (skinning leaves the vertex
  // at its bind position). Empty for an unskinned mesh.
  BonePalette EvaluateBindPose(const ModelMesh& mesh);
}
