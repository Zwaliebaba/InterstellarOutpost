#include "pch.h"

#include "ByteReader.h"
#include "ByteWriter.h"

#include <bit>
#include <limits>

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

namespace NeuronCoreTests
{

TEST_CLASS(ByteStreamTests)
{
public:
  TEST_METHOD(ValuesRoundTripExactly)
  {
    Neuron::ByteWriter writer;
    writer.WriteUint8(0xABu);
    writer.WriteUint32(0xDEADBEEFu);
    writer.WriteFloat(-0.1f);
    writer.WriteFloat(std::numeric_limits<float>::denorm_min());
    writer.WriteBool(true);
    const std::vector<std::byte> bytes = writer.TakeBytes();
    Assert::AreEqual(std::size_t{14}, bytes.size());

    Neuron::ByteReader reader(bytes);
    std::uint8_t byte = 0;
    std::uint32_t word = 0;
    float tenth = 0.0f;
    float tiny = 0.0f;
    bool flag = false;
    Assert::IsTrue(reader.ReadUint8(byte) && reader.ReadUint32(word) && reader.ReadFloat(tenth) && reader.ReadFloat(tiny) &&
                   reader.ReadBool(flag));
    Assert::IsTrue(reader.IsComplete());
    Assert::AreEqual(std::uint8_t{0xAB}, byte);
    Assert::AreEqual(0xDEADBEEFu, word);
    Assert::AreEqual(std::bit_cast<std::uint32_t>(-0.1f), std::bit_cast<std::uint32_t>(tenth));
    Assert::AreEqual(std::bit_cast<std::uint32_t>(std::numeric_limits<float>::denorm_min()), std::bit_cast<std::uint32_t>(tiny));
    Assert::IsTrue(flag);
  }

  TEST_METHOD(IntegersAreLittleEndian)
  {
    Neuron::ByteWriter writer;
    writer.WriteUint32(0x04030201u);
    const std::vector<std::byte>& bytes = writer.Bytes();
    for (std::size_t i = 0; i < 4; ++i)
    {
      Assert::AreEqual(static_cast<int>(i + 1), static_cast<int>(bytes[i]));
    }
  }

  TEST_METHOD(AShortReadFailsAndStaysFailed)
  {
    const std::array<std::byte, 3> bytes{std::byte{1}, std::byte{2}, std::byte{3}};
    Neuron::ByteReader reader(bytes);
    std::uint32_t word = 7;
    Assert::IsFalse(reader.ReadUint32(word));
    Assert::AreEqual(7u, word);
    std::uint8_t byte = 0;
    Assert::IsFalse(reader.ReadUint8(byte));
    Assert::IsFalse(reader.IsComplete());
    Assert::AreEqual(std::size_t{0}, reader.RemainingBytes());
  }

  TEST_METHOD(LeftoverBytesAreNotComplete)
  {
    const std::array<std::byte, 2> bytes{std::byte{1}, std::byte{2}};
    Neuron::ByteReader reader(bytes);
    std::uint8_t byte = 0;
    Assert::IsTrue(reader.ReadUint8(byte));
    Assert::AreEqual(std::size_t{1}, reader.RemainingBytes());
    Assert::IsFalse(reader.IsComplete());
  }

  TEST_METHOD(WrittenBytesAreAppendedAsTheyAre)
  {
    Neuron::ByteWriter inner;
    inner.WriteUint32(0x01020304u);
    Neuron::ByteWriter writer;
    writer.Reserve(16);
    writer.WriteUint8(9);
    writer.WriteBytes(inner.Bytes());
    writer.WriteUint8(7);
    const std::vector<std::byte> expected = {std::byte{9}, std::byte{4}, std::byte{3}, std::byte{2}, std::byte{1}, std::byte{7}};
    Assert::IsTrue(expected == writer.Bytes());
  }

  TEST_METHOD(ABoolIsZeroOrOne)
  {
    const std::array<std::byte, 1> bytes{std::byte{2}};
    Neuron::ByteReader reader(bytes);
    bool flag = false;
    Assert::IsFalse(reader.ReadBool(flag));
  }
};

} // namespace NeuronCoreTests
