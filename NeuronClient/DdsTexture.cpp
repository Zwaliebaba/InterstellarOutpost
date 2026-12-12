#include "pch.h"

#include "DdsTexture.h"

#include <cstring>

namespace Neuron
{

namespace
{

constexpr std::size_t HEADER_BYTES = 128; // "DDS " + the 124-byte DDS_HEADER
constexpr std::uint32_t DDS_HEADER_SIZE = 124;
constexpr std::uint32_t PIXEL_FORMAT_SIZE = 32;
constexpr std::uint32_t DDPF_ALPHAPIXELS = 0x1;
constexpr std::uint32_t DDPF_FOURCC = 0x4;
constexpr std::uint32_t DDPF_RGB = 0x40;
constexpr std::uint32_t MAX_DIMENSION_PIXELS = 16384; // D3D12_REQ_TEXTURE2D_U_OR_V_DIMENSION

std::uint32_t ReadUint32(std::span<const std::byte> _bytes, std::size_t _offset) noexcept
{
  std::uint32_t value = 0;
  for (std::size_t i = 0; i < 4; ++i)
  {
    value |= static_cast<std::uint32_t>(std::to_integer<std::uint8_t>(_bytes[_offset + i])) << (8 * i);
  }
  return value;
}

} // namespace

bool DdsTexture::Parse(std::span<const std::byte> _file, DdsTexture& _outTexture, std::string& _outError)
{
  if (_file.size() < HEADER_BYTES)
  {
    _outError = "too short to be a DDS file";
    return false;
  }
  if (std::memcmp(_file.data(), "DDS ", 4) != 0)
  {
    _outError = "not a DDS file";
    return false;
  }

  // Offsets are from the start of the file: the magic, then DDS_HEADER.
  const std::uint32_t headerSize = ReadUint32(_file, 4);
  const std::uint32_t heightPixels = ReadUint32(_file, 12);
  const std::uint32_t widthPixels = ReadUint32(_file, 16);
  const std::uint32_t mipCount = ReadUint32(_file, 28);
  const std::uint32_t formatSize = ReadUint32(_file, 76);
  const std::uint32_t formatFlags = ReadUint32(_file, 80);
  const std::uint32_t bitCount = ReadUint32(_file, 88);
  const std::uint32_t redMask = ReadUint32(_file, 92);
  const std::uint32_t greenMask = ReadUint32(_file, 96);
  const std::uint32_t blueMask = ReadUint32(_file, 100);
  const std::uint32_t alphaMask = ReadUint32(_file, 104);
  const std::uint32_t caps2 = ReadUint32(_file, 112);

  if (headerSize != DDS_HEADER_SIZE || formatSize != PIXEL_FORMAT_SIZE)
  {
    _outError = "bad DDS header size";
    return false;
  }
  if ((formatFlags & DDPF_FOURCC) != 0)
  {
    _outError = "compressed or DX10-header DDS; only the legacy B8G8R8A8_UNORM header is read";
    return false;
  }
  if ((formatFlags & (DDPF_RGB | DDPF_ALPHAPIXELS)) != (DDPF_RGB | DDPF_ALPHAPIXELS) || bitCount != 32 || redMask != 0x00FF0000 ||
      greenMask != 0x0000FF00 || blueMask != 0x000000FF || alphaMask != 0xFF000000)
  {
    _outError = "pixel format is not B8G8R8A8_UNORM";
    return false;
  }
  if (mipCount > 1)
  {
    _outError = "more than one mip level";
    return false;
  }
  if (caps2 != 0)
  {
    _outError = "cube maps and volume textures are not sprite sheets";
    return false;
  }
  if (widthPixels == 0 || heightPixels == 0 || widthPixels > MAX_DIMENSION_PIXELS || heightPixels > MAX_DIMENSION_PIXELS)
  {
    _outError = "texture size out of range";
    return false;
  }
  const std::size_t pixelBytes = static_cast<std::size_t>(widthPixels) * heightPixels * 4;
  if (_file.size() < HEADER_BYTES + pixelBytes)
  {
    _outError = "the file is shorter than its pixels";
    return false;
  }

  _outTexture.m_widthPixels = widthPixels;
  _outTexture.m_heightPixels = heightPixels;
  const std::span<const std::byte> pixels = _file.subspan(HEADER_BYTES, pixelBytes);
  _outTexture.m_pixels.assign(pixels.begin(), pixels.end());
  return true;
}

} // namespace Neuron
