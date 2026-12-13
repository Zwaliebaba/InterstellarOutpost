#include "pch.h"

#include "Checksum.h"

#include <string_view>
#include <vector>

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

namespace NeuronCoreTests
{

namespace
{

[[nodiscard]] std::vector<std::byte> BytesOf(std::string_view _text)
{
  std::vector<std::byte> bytes;
  for (const char letter : _text)
  {
    bytes.push_back(static_cast<std::byte>(letter));
  }
  return bytes;
}

} // namespace

TEST_CLASS(ChecksumTests)
{
public:
  TEST_METHOD(TheStandardCheckValuesComeOut)
  {
    // The check value every CRC-32/ISO-HDLC catalogue lists, and two zlib agrees on.
    Assert::AreEqual(0xCBF43926u, Neuron::Crc32(BytesOf("123456789")));
    Assert::AreEqual(0x00000000u, Neuron::Crc32({}));
    Assert::AreEqual(0x414FA339u, Neuron::Crc32(BytesOf("The quick brown fox jumps over the lazy dog")));
    Assert::AreEqual(0xE8B7BE43u, Neuron::Crc32(BytesOf("a")));
  }

  TEST_METHOD(EverySingleBitFlipChangesIt)
  {
    std::vector<std::byte> bytes = BytesOf("a save file, more or less");
    const std::uint32_t whole = Neuron::Crc32(bytes);
    for (std::size_t index = 0; index < bytes.size(); ++index)
    {
      for (int bit = 0; bit < 8; ++bit)
      {
        bytes[index] ^= static_cast<std::byte>(1u << bit);
        Assert::IsTrue(whole != Neuron::Crc32(bytes));
        bytes[index] ^= static_cast<std::byte>(1u << bit);
      }
    }
    Assert::AreEqual(whole, Neuron::Crc32(bytes));
  }
};

} // namespace NeuronCoreTests
