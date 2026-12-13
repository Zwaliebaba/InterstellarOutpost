#include "pch.h"

#include "Profile.h"

#include "ByteReader.h"
#include "ByteWriter.h"
#include "Checksum.h"
#include "DurableFile.h"

namespace Game
{

namespace
{

constexpr std::uint32_t MAGIC = 0x46504F49u; // "IOPF", little-endian
constexpr std::size_t CHECKSUM_BYTES = 4;

/// A path as UTF-8, for a message: the native form may be wide.
[[nodiscard]] std::string PathText(const std::filesystem::path& _path)
{
  const std::u8string text = _path.u8string();
  return {reinterpret_cast<const char*>(text.data()), text.size()};
}

} // namespace

std::vector<std::byte> EncodeProfile(const Profile& _profile)
{
  Neuron::ByteWriter writer;
  writer.Reserve(PROFILE_FILE_BYTES);
  writer.WriteUint32(MAGIC);
  writer.WriteUint32(PROFILE_FORMAT_VERSION);
  _profile.playerId.Write(writer);
  writer.WriteUint32(Neuron::Crc32(writer.Bytes()));
  return writer.TakeBytes();
}

bool DecodeProfile(std::span<const std::byte> _bytes, Profile& _outProfile, std::string& _outReason)
{
  if (_bytes.size() != PROFILE_FILE_BYTES)
  {
    _outReason = "it is " + std::to_string(_bytes.size()) + " bytes long, and a profile is " + std::to_string(PROFILE_FILE_BYTES);
    return false;
  }
  Neuron::ByteReader reader(_bytes);
  std::uint32_t magic = 0;
  std::uint32_t version = 0;
  Profile profile;
  std::uint32_t checksum = 0;
  static_cast<void>(reader.ReadUint32(magic) && reader.ReadUint32(version) && PlayerId::Read(reader, profile.playerId) &&
                    reader.ReadUint32(checksum));
  if (magic != MAGIC)
  {
    _outReason = "it is not a profile: it does not start with IOPF";
    return false;
  }
  if (version != PROFILE_FORMAT_VERSION)
  {
    _outReason = "it is in format version " + std::to_string(version) + ", and this build reads only version " +
                 std::to_string(PROFILE_FORMAT_VERSION);
    return false;
  }
  if (checksum != Neuron::Crc32(_bytes.first(_bytes.size() - CHECKSUM_BYTES)))
  {
    _outReason = "its checksum does not match its contents: it is damaged";
    return false;
  }
  if (profile.playerId.IsNil())
  {
    _outReason = "it holds the nil player id";
    return false;
  }
  _outProfile = profile;
  return true;
}

bool LoadOrCreateProfile(const std::filesystem::path& _path, std::span<const std::byte, PlayerId::SIZE_BYTES> _randomBytes,
                         Profile& _outProfile, std::string& _outError)
{
  const std::string refusal = "The profile " + PathText(_path) + " cannot be used: ";
  const std::string remedy =
    ".\n\nIt has been left as it is. Deleting it makes a new profile, and the game then knows you as a new player.";
  std::vector<std::byte> bytes;
  std::string reason;
  switch (Neuron::ReadWholeFile(_path, PROFILE_FILE_BYTES, bytes, reason))
  {
  case Neuron::FileReadOutcome::Read:
    if (!DecodeProfile(bytes, _outProfile, reason))
    {
      _outError = refusal + reason + remedy;
      return false;
    }
    return true;
  case Neuron::FileReadOutcome::Failed:
    _outError = refusal + "it " + reason + remedy;
    return false;
  case Neuron::FileReadOutcome::Missing:
    break;
  }

  const Profile created{PlayerId::FromBytes(_randomBytes)};
  if (created.playerId.IsNil())
  {
    _outError = "A new profile could not be made: the random bytes for its id were all zero.";
    return false;
  }
  if (!Neuron::WriteFileDurably(_path, EncodeProfile(created), reason))
  {
    _outError = "A new profile could not be written to " + PathText(_path) + ": " + reason + ".";
    return false;
  }
  _outProfile = created;
  return true;
}

} // namespace Game
