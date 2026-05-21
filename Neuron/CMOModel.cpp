/*
 * CMOModel.cpp - CMO file parser.
 */
#include "pch.h"
#include "CMOModel.h"
#include "FileSys.h"

#include <algorithm>
#include <cstring>

namespace
{
  // Upper bounds on file-supplied counts. The reader already bounds-checks
  // every access against the buffer, but a corrupt count must not drive a
  // huge allocation before the data behind it is read.
  constexpr uint32_t kCountLimit = 1u << 16;     // meshes, materials, buffers, bones, clips
  constexpr uint32_t kElementLimit = 1u << 24;   // indices / vertices in one buffer
  constexpr uint32_t kKeyframeLimit = 1u << 20;  // keyframes in one clip

  // Bounds-checked sequential reader over a CMO byte buffer. Any read past
  // the end latches a failure flag; callers check Ok() and bail.
  class Reader
  {
  public:
    Reader(const uint8_t* data, size_t size) : m_data(data), m_size(size) {}

    bool Ok() const { return m_ok; }

    size_t Pos() const { return m_pos; }
    size_t Size() const { return m_size; }

    template <typename T>
    T Read()
    {
      T value = {};
      if (m_ok && m_pos + sizeof(T) <= m_size)
      {
        std::memcpy(&value, m_data + m_pos, sizeof(T));
        m_pos += sizeof(T);
      }
      else
        m_ok = false;
      return value;
    }

    // Read `count` packed elements of T. count == 0 yields an empty vector.
    template <typename T>
    void ReadArray(std::vector<T>& out, uint32_t count)
    {
      out.clear();
      if (!m_ok || count == 0)
        return;
      const size_t bytes = static_cast<size_t>(count) * sizeof(T);
      if (bytes / sizeof(T) != count || m_pos + bytes > m_size)
      {
        m_ok = false;
        return;
      }
      out.resize(count);
      std::memcpy(out.data(), m_data + m_pos, bytes);
      m_pos += bytes;
    }

    // Read a CMO name: a 32-bit character count followed by that many
    // non-terminated UTF-16 code units.
    std::wstring ReadString()
    {
      const uint32_t len = Read<uint32_t>();
      std::wstring s;
      if (!m_ok || len == 0)
        return s;
      if (len > kElementLimit)
      {
        m_ok = false;
        return s;
      }
      const size_t bytes = static_cast<size_t>(len) * 2;
      if (m_pos + bytes > m_size)
      {
        m_ok = false;
        return s;
      }
      s.resize(len);
      for (uint32_t i = 0; i < len; ++i)
      {
        uint16_t ch = 0;
        std::memcpy(&ch, m_data + m_pos + static_cast<size_t>(i) * 2, 2);
        s[i] = static_cast<wchar_t>(ch);
      }
      m_pos += bytes;
      return s;
    }

  private:
    const uint8_t* m_data;
    size_t         m_size;
    size_t         m_pos = 0;
    bool           m_ok = true;
  };
}

bool CMO::Model::IsSkinned() const
{
  for (const ModelMesh& mesh : m_meshes)
    if (mesh.skinned)
      return true;
  return false;
}

std::unique_ptr<CMO::Model> CMO::Model::Load(const std::wstring& path)
{
  const std::wstring fullPath = Neuron::FileSys::GetHomeDirectory() + path;

  Neuron::byte_buffer_t bytes;
  try
  {
    bytes = Neuron::BinaryFile::ReadFile(path);
  }
  catch (...)
  {
    Neuron::DebugTrace(L"CMO::Model::Load: exception reading '{}'\n", fullPath);
    return nullptr;
  }
  if (bytes.empty())
  {
    // Most common cause of a whole-tree failure: the file isn't where
    // FileSys looked. Log the absolute path actually tried.
    Neuron::DebugTrace(L"CMO::Model::Load: file not found or empty: '{}'\n", fullPath);
    return nullptr;
  }

  Reader r(bytes.data(), bytes.size());
  auto model = std::make_unique<Model>();

  const uint32_t meshCount = r.Read<uint32_t>();
  if (!r.Ok() || meshCount == 0 || meshCount > kCountLimit)
  {
    Neuron::DebugTrace(L"CMO::Model::Load: bad mesh count {} in '{}' ({} bytes)\n",
                       meshCount, path, static_cast<uint32_t>(bytes.size()));
    return nullptr;
  }
  model->m_meshes.resize(meshCount);

  for (uint32_t m = 0; m < meshCount; ++m)
  {
    ModelMesh& mesh = model->m_meshes[m];
    mesh.name = r.ReadString();

    // Materials.
    const uint32_t matCount = r.Read<uint32_t>();
    if (!r.Ok() || matCount > kCountLimit)
      return nullptr;
    mesh.materials.resize(matCount);
    for (uint32_t i = 0; i < matCount; ++i)
    {
      ModelMaterial& mat = mesh.materials[i];
      mat.name = r.ReadString();
      const Material raw = r.Read<Material>();
      mat.ambient = raw.ambient;
      mat.diffuse = raw.diffuse;
      mat.specular = raw.specular;
      mat.specularPower = raw.specularPower;
      mat.emissive = raw.emissive;
      r.ReadString(); // pixel-shader name (unused)
      for (uint32_t t = 0; t < kMaxTextures; ++t)
      {
        std::wstring tex = r.ReadString();
        if (t == 0)
          mat.diffuseTexture = std::move(tex);
      }
    }

    // Skeletal-animation flag.
    mesh.skinned = r.Read<uint8_t>() != 0;

    // Submeshes.
    const uint32_t subCount = r.Read<uint32_t>();
    if (!r.Ok() || subCount > kCountLimit)
      return nullptr;
    r.ReadArray(mesh.submeshes, subCount);

    // Index buffers.
    const uint32_t ibCount = r.Read<uint32_t>();
    if (!r.Ok() || ibCount > kCountLimit)
      return nullptr;
    mesh.indexBuffers.resize(ibCount);
    for (uint32_t i = 0; i < ibCount; ++i)
    {
      const uint32_t n = r.Read<uint32_t>();
      if (!r.Ok() || n > kElementLimit)
        return nullptr;
      r.ReadArray(mesh.indexBuffers[i], n);
    }

    // Vertex buffers.
    const uint32_t vbCount = r.Read<uint32_t>();
    if (!r.Ok() || vbCount > kCountLimit)
      return nullptr;
    mesh.vertexBuffers.resize(vbCount);
    for (uint32_t i = 0; i < vbCount; ++i)
    {
      const uint32_t n = r.Read<uint32_t>();
      if (!r.Ok() || n > kElementLimit)
        return nullptr;
      r.ReadArray(mesh.vertexBuffers[i], n);
    }

    // Skinning vertex buffers (parallel to the vertex buffers above).
    const uint32_t svbCount = r.Read<uint32_t>();
    if (!r.Ok() || svbCount > kCountLimit)
      return nullptr;
    mesh.skinningBuffers.resize(svbCount);
    for (uint32_t i = 0; i < svbCount; ++i)
    {
      const uint32_t n = r.Read<uint32_t>();
      if (!r.Ok() || n > kElementLimit)
        return nullptr;
      r.ReadArray(mesh.skinningBuffers[i], n);
    }

    // Mesh extents.
    mesh.extents = r.Read<MeshExtents>();

    // Bones and animation clips (skinned meshes only).
    if (mesh.skinned)
    {
      const uint32_t boneCount = r.Read<uint32_t>();
      if (!r.Ok() || boneCount > kCountLimit)
        return nullptr;
      mesh.bones.resize(boneCount);
      for (uint32_t i = 0; i < boneCount; ++i)
      {
        mesh.bones[i].name = r.ReadString();
        mesh.bones[i].data = r.Read<Bone>();
      }

      const uint32_t clipCount = r.Read<uint32_t>();
      if (!r.Ok() || clipCount > kCountLimit)
        return nullptr;
      mesh.clips.resize(clipCount);
      for (uint32_t i = 0; i < clipCount; ++i)
      {
        AnimationClip& clip = mesh.clips[i];
        clip.name = r.ReadString();
        clip.startTime = r.Read<float>();
        clip.endTime = r.Read<float>();
        const uint32_t kfCount = r.Read<uint32_t>();
        if (!r.Ok() || kfCount > kKeyframeLimit)
          return nullptr;
        r.ReadArray(clip.keyframes, kfCount);
      }
    }

    // Connectors (always present, count may be 0). Sits near the end of the
    // per-mesh section: after extents for unskinned meshes, after bones
    // and clips for skinned ones.
    const uint32_t connectorCount = r.Read<uint32_t>();
    if (!r.Ok() || connectorCount > kCountLimit)
      return nullptr;
    r.ReadArray(mesh.connectors, connectorCount);

    // Texture-animation metadata trailer (0 = not animated). Read by game
    // logic via the iIMDShape built from this model, not by the renderer.
    mesh.numFrames = r.Read<uint32_t>();
    mesh.animInterval = r.Read<uint32_t>();

    // PIE-style integer bounds trailer (selection/collision/visibility).
    mesh.imdBounds = r.Read<IMDBounds>();

    if (!r.Ok())
    {
      Neuron::DebugTrace(L"CMO::Model::Load: parse ran past end of '{}' at byte {} of {} (mesh {})\n",
                         path, static_cast<uint32_t>(r.Pos()), static_cast<uint32_t>(r.Size()), m);
      return nullptr;
    }
  }

  return model;
}

namespace
{
  // Component-wise lerp of two 4x4 transforms. Rotation isn't truly linear in
  // matrix form, but with reasonably-spaced keyframes the artefacts are small
  // and this matches what the VS CMO content pipeline does at runtime.
  DirectX::XMFLOAT4X4 LerpMatrix(const DirectX::XMFLOAT4X4& a, const DirectX::XMFLOAT4X4& b, float t)
  {
    DirectX::XMFLOAT4X4 out;
    const float* pa = &a.m[0][0];
    const float* pb = &b.m[0][0];
    float* po = &out.m[0][0];
    const float u = 1.0f - t;
    for (int i = 0; i < 16; ++i)
      po[i] = pa[i] * u + pb[i] * t;
    return out;
  }
}

CMO::BonePalette CMO::EvaluateBindPose(const ModelMesh& mesh)
{
  if (mesh.bones.empty())
    return {};
  DirectX::XMFLOAT4X4 identity;
  DirectX::XMStoreFloat4x4(&identity, DirectX::XMMatrixIdentity());
  return BonePalette(mesh.bones.size(), identity);
}

CMO::BonePalette CMO::EvaluateClip(const ModelMesh& mesh, const std::wstring& clipName, float time)
{
  if (mesh.bones.empty())
    return {};

  const AnimationClip* clip = nullptr;
  for (const AnimationClip& c : mesh.clips)
  {
    if (c.name == clipName)
    {
      clip = &c;
      break;
    }
  }
  if (clip == nullptr)
    return EvaluateBindPose(mesh);

  const float t = std::clamp(time, clip->startTime, clip->endTime);
  const size_t nBones = mesh.bones.size();

  // Start each bone at its rest local transform; override with bracketing
  // keyframes interpolated at time t.
  std::vector<DirectX::XMFLOAT4X4> localTransforms(nBones);
  for (size_t i = 0; i < nBones; ++i)
    localTransforms[i] = mesh.bones[i].data.localTransform;

  for (size_t b = 0; b < nBones; ++b)
  {
    const Keyframe* prev = nullptr;
    const Keyframe* next = nullptr;
    for (const Keyframe& kf : clip->keyframes)
    {
      if (kf.boneIndex != b)
        continue;
      if (kf.time <= t && (prev == nullptr || kf.time > prev->time))
        prev = &kf;
      if (kf.time >= t && (next == nullptr || kf.time < next->time))
        next = &kf;
    }
    if (prev != nullptr && next != nullptr && prev != next)
    {
      const float dt = next->time - prev->time;
      const float frac = dt > 0.0f ? (t - prev->time) / dt : 0.0f;
      localTransforms[b] = LerpMatrix(prev->transform, next->transform, frac);
    }
    else if (prev != nullptr)
      localTransforms[b] = prev->transform;
    else if (next != nullptr)
      localTransforms[b] = next->transform;
  }

  // Hierarchy walk: world[i] = local[i] * world[parent[i]]. Bones are stored
  // parent-before-child by the CMO content pipeline; a bone whose parent
  // index points past it is treated as a root.
  std::vector<DirectX::XMMATRIX> worldTransforms(nBones);
  for (size_t i = 0; i < nBones; ++i)
  {
    const DirectX::XMMATRIX local = DirectX::XMLoadFloat4x4(&localTransforms[i]);
    const int32_t parent = mesh.bones[i].data.parentIndex;
    if (parent >= 0 && static_cast<size_t>(parent) < i)
      worldTransforms[i] = DirectX::XMMatrixMultiply(local, worldTransforms[parent]);
    else
      worldTransforms[i] = local;
  }

  // Skin matrix: invBindPos[i] * currentWorld[i]. A bind-pose vertex
  // transformed by this lands at its animated position.
  BonePalette palette(nBones);
  for (size_t i = 0; i < nBones; ++i)
  {
    const DirectX::XMMATRIX invBind = DirectX::XMLoadFloat4x4(&mesh.bones[i].data.invBindPos);
    const DirectX::XMMATRIX skin = DirectX::XMMatrixMultiply(invBind, worldTransforms[i]);
    DirectX::XMStoreFloat4x4(&palette[i], skin);
  }
  return palette;
}
