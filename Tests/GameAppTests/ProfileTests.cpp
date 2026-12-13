#include "pch.h"

#include "Checksum.h"
#include "DurableFile.h"
#include "Profile.h"

#include <array>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <string>
#include <system_error>
#include <vector>

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

namespace GameAppTests
{

namespace
{

/// A folder of its own under the system's temporary folder, removed with everything in it at the end of the test.
class TemporaryFolder
{
public:
  TemporaryFolder()
    : m_path(std::filesystem::temp_directory_path() /
             ("ProfileTests-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count())))
  {
    std::filesystem::create_directories(m_path);
  }

  TemporaryFolder(const TemporaryFolder&) = delete;
  TemporaryFolder& operator=(const TemporaryFolder&) = delete;
  TemporaryFolder(TemporaryFolder&&) = delete;
  TemporaryFolder& operator=(TemporaryFolder&&) = delete;

  ~TemporaryFolder()
  {
    try
    {
      std::error_code ignored;
      std::filesystem::remove_all(m_path, ignored);
    }
    catch (...)
    {
      // A destructor must not throw, and even the error_code overload of remove_all copies paths, which can allocate.
      // The folder is temporary, so a cleanup that fails is ignored.
      return;
    }
  }

  [[nodiscard]] const std::filesystem::path& Path() const noexcept
  {
    return m_path;
  }

private:
  std::filesystem::path m_path;
};

[[nodiscard]] std::array<std::byte, Game::PlayerId::SIZE_BYTES> RandomBytes(std::uint8_t _seed)
{
  std::array<std::byte, Game::PlayerId::SIZE_BYTES> bytes{};
  for (std::size_t index = 0; index < bytes.size(); ++index)
  {
    bytes[index] = static_cast<std::byte>(((static_cast<std::size_t>(_seed) * 31u) + (index * 7u) + 1u) & 0xFFu);
  }
  return bytes;
}

[[nodiscard]] std::vector<std::byte> FileBytes(const std::filesystem::path& _path)
{
  std::vector<std::byte> bytes;
  std::string error;
  Assert::IsTrue(Neuron::ReadWholeFile(_path, 1 << 20, bytes, error) == Neuron::FileReadOutcome::Read);
  return bytes;
}

void Reseal(std::vector<std::byte>& _file)
{
  const std::uint32_t checksum = Neuron::Crc32(std::span(_file).first(_file.size() - 4));
  for (std::size_t index = 0; index < 4; ++index)
  {
    _file[_file.size() - 4 + index] = static_cast<std::byte>((checksum >> (index * 8)) & 0xFFu);
  }
}

/// Writes _bytes as the profile, tries to load it, expects a refusal that names the file, and checks the file is untouched.
void AssertRefusedAndUntouched(const std::filesystem::path& _path, const std::vector<std::byte>& _bytes)
{
  std::string error;
  Assert::IsTrue(Neuron::WriteFileDurably(_path, _bytes, error));
  Game::Profile profile;
  Assert::IsFalse(Game::LoadOrCreateProfile(_path, RandomBytes(9), profile, error));
  Assert::IsTrue(error.find(_path.filename().string()) != std::string::npos);
  Assert::IsTrue(error.find("Deleting it") != std::string::npos);
  Assert::IsTrue(profile.playerId.IsNil());
  Assert::IsTrue(FileBytes(_path) == _bytes);
}

} // namespace

TEST_CLASS(ProfileTests)
{
public:
  TEST_METHOD(TheFirstRunMakesAProfileAndLaterRunsReadIt)
  {
    const TemporaryFolder folder;
    const std::filesystem::path path = folder.Path() / "Profile.dat";
    Game::Profile first;
    std::string error;
    Assert::IsTrue(Game::LoadOrCreateProfile(path, RandomBytes(1), first, error));
    Assert::IsTrue(first.playerId == Game::PlayerId::FromBytes(RandomBytes(1)));
    Assert::AreEqual(Game::PROFILE_FILE_BYTES, FileBytes(path).size());

    // Another run brings other random bytes, which a profile that exists does not use.
    Game::Profile second;
    Assert::IsTrue(Game::LoadOrCreateProfile(path, RandomBytes(2), second, error));
    Assert::IsTrue(second.playerId == first.playerId);
  }

  TEST_METHOD(AProfileRoundTripsAndHasItsLayout)
  {
    const Game::Profile profile{Game::PlayerId::FromBytes(RandomBytes(5))};
    const std::vector<std::byte> bytes = Game::EncodeProfile(profile);
    Assert::AreEqual(std::size_t{28}, bytes.size());
    Assert::IsTrue(bytes[0] == std::byte{'I'} && bytes[1] == std::byte{'O'} && bytes[2] == std::byte{'P'} && bytes[3] == std::byte{'F'});
    Game::Profile read;
    std::string reason;
    Assert::IsTrue(Game::DecodeProfile(bytes, read, reason));
    Assert::IsTrue(read.playerId == profile.playerId);
  }

  TEST_METHOD(AnUnreadableProfileIsRefusedAndNeverOverwritten)
  {
    const TemporaryFolder folder;
    const std::filesystem::path path = folder.Path() / "Profile.dat";
    const std::vector<std::byte> good = Game::EncodeProfile({Game::PlayerId::FromBytes(RandomBytes(3))});

    std::vector<std::byte> flipped = good;
    flipped[10] ^= std::byte{0x01};
    AssertRefusedAndUntouched(path, flipped); // the checksum

    std::vector<std::byte> newer = good;
    newer[4] = std::byte{Game::PROFILE_FORMAT_VERSION + 1};
    Reseal(newer);
    AssertRefusedAndUntouched(path, newer); // a version this build does not read

    std::vector<std::byte> other = good;
    other[0] = std::byte{'X'};
    Reseal(other);
    AssertRefusedAndUntouched(path, other); // not a profile

    AssertRefusedAndUntouched(path, std::vector<std::byte>(good.begin(), good.end() - 1)); // short
    std::vector<std::byte> longer = good;
    longer.push_back(std::byte{0});
    AssertRefusedAndUntouched(path, longer);
    AssertRefusedAndUntouched(path, {});

    AssertRefusedAndUntouched(path, Game::EncodeProfile({Game::NO_PLAYER})); // the nil id
  }

  TEST_METHOD(NilRandomBytesMakeNoProfile)
  {
    const TemporaryFolder folder;
    const std::filesystem::path path = folder.Path() / "Profile.dat";
    Game::Profile profile;
    std::string error;
    Assert::IsFalse(Game::LoadOrCreateProfile(path, std::array<std::byte, Game::PlayerId::SIZE_BYTES>{}, profile, error));
    Assert::IsFalse(error.empty());
    Assert::IsFalse(std::filesystem::exists(path));
  }
};

} // namespace GameAppTests
