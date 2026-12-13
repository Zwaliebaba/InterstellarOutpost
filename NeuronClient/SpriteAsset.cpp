#include "pch.h"

#include "SpriteAsset.h"

#include "DdsTexture.h"

#include <fstream>
#include <iterator>

namespace Neuron
{

namespace
{

bool ReadWholeFile(const std::filesystem::path& _path, std::vector<std::byte>& _outBytes, std::string& _outError)
{
  std::ifstream file(_path, std::ios::binary);
  if (!file)
  {
    _outError = "cannot open " + _path.string();
    return false;
  }
  const std::vector<char> bytes{std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
  _outBytes.resize(bytes.size());
  std::transform(bytes.begin(), bytes.end(), _outBytes.begin(), [](char _value) { return static_cast<std::byte>(_value); });
  return true;
}

} // namespace

bool SpriteAsset::Load(SpriteRenderer& _renderer, const std::filesystem::path& _sidecarPath, SpriteAsset& _outAsset, std::string& _outError,
                       SpritePickMask* _outPickMask)
{
  std::vector<std::byte> bytes;
  if (!ReadWholeFile(_sidecarPath, bytes, _outError))
  {
    return false;
  }
  const std::string_view json(reinterpret_cast<const char*>(bytes.data()), bytes.size());
  if (!SpriteSheet::Parse(json, _outAsset.m_sheet, _outError))
  {
    _outError = _sidecarPath.string() + ": " + _outError;
    return false;
  }

  const std::filesystem::path texturePath = _sidecarPath.parent_path() / _outAsset.m_sheet.TextureFileName();
  if (!ReadWholeFile(texturePath, bytes, _outError))
  {
    return false;
  }
  DdsTexture texture;
  if (!DdsTexture::Parse(bytes, texture, _outError))
  {
    _outError = texturePath.string() + ": " + _outError;
    return false;
  }
  if (static_cast<int>(texture.WidthPixels()) != _outAsset.m_sheet.TextureWidthPixels() ||
      static_cast<int>(texture.HeightPixels()) != _outAsset.m_sheet.TextureHeightPixels())
  {
    _outError = texturePath.string() + ": the texture's size does not match its sidecar";
    return false;
  }
  if (_outPickMask != nullptr && !SpritePickMask::Build(_outAsset.m_sheet, texture, *_outPickMask, _outError))
  {
    _outError = texturePath.string() + ": " + _outError;
    return false;
  }
  if (!_renderer.LoadTexture(texture, _outAsset.m_textureSlot, _outError))
  {
    _outError = texturePath.string() + ": " + _outError;
    return false;
  }
  return true;
}

bool SpriteAsset::FrameInstance(std::uint32_t _frameIndex, PixelPoint _canvasOriginPixels, SpriteInstance& _outInstance) const
{
  const std::vector<SpriteFrame>& frames = m_sheet.Frames();
  if (_frameIndex >= frames.size() || frames[_frameIndex].cellIndex < 0)
  {
    return false;
  }
  const SpriteFrame& frame = frames[_frameIndex];
  const PixelRect& cell = m_sheet.Cells()[static_cast<std::size_t>(frame.cellIndex)];
  const PixelPoint topLeftPixels = _canvasOriginPixels + frame.offsetPixels;
  _outInstance.xPixels = topLeftPixels.x;
  _outInstance.yPixels = topLeftPixels.y;
  _outInstance.widthPixels = static_cast<std::uint32_t>(cell.width);
  _outInstance.heightPixels = static_cast<std::uint32_t>(cell.height);
  _outInstance.texelX = static_cast<std::uint32_t>(cell.x);
  _outInstance.texelY = static_cast<std::uint32_t>(cell.y);
  _outInstance.textureSlot = m_textureSlot;
  return true;
}

} // namespace Neuron
