/*
 * CMOModel.cpp - CMO file parser.
 */
#include "pch.h"
#include "CMOModel.h"
#include "FileSys.h"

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
  Neuron::byte_buffer_t bytes;
  try
  {
    bytes = Neuron::BinaryFile::ReadFile(path);
  }
  catch (...)
  {
    return nullptr;
  }
  if (bytes.empty())
    return nullptr;

  Reader r(bytes.data(), bytes.size());
  auto model = std::make_unique<Model>();

  const uint32_t meshCount = r.Read<uint32_t>();
  if (!r.Ok() || meshCount == 0 || meshCount > kCountLimit)
    return nullptr;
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

    if (!r.Ok())
      return nullptr;
  }

  return model;
}
