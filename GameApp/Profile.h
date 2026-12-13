// The client's profile on this machine: the player id it was given on first run, kept in Profile.dat (Design/MVP-Mining.md §2,
// ADR-022).
#pragma once

#include "PlayerId.h"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <span>
#include <string>
#include <vector>

namespace Game
{

/// The version of the layout EncodeProfile writes and the only one DecodeProfile reads.
inline constexpr std::uint32_t PROFILE_FORMAT_VERSION = 1;

/// The bytes of a profile file: the magic "IOPF", the version, the id and the CRC-32 of what comes before it.
inline constexpr std::size_t PROFILE_FILE_BYTES = 4 + 4 + PlayerId::SIZE_BYTES + 4;

/// Who this machine's player is. There is no login: the id is the player (Design/MVP-Mining.md §0, 13).
struct Profile
{
  PlayerId playerId;
};

[[nodiscard]] std::vector<std::byte> EncodeProfile(const Profile& _profile);

/// False, with _outProfile untouched and _outReason saying why in a sentence fit to show the player, for a file of the wrong
/// size, a wrong magic, a version this build does not read, a checksum that does not match, or the nil id.
[[nodiscard]] bool DecodeProfile(std::span<const std::byte> _bytes, Profile& _outProfile, std::string& _outReason);

/// The profile in the file at _path, or, when there is no file there, a new one whose id is _randomBytes, written there
/// durably first (Neuron::WriteFileDurably). The folder must exist. The caller passes fresh random bytes every time; they are
/// used only for a new profile, and nil bytes are refused rather than written. A file that is there and cannot be read or
/// decoded is never overwritten: false, with _outError naming the file and saying that deleting it makes a new profile.
[[nodiscard]] bool LoadOrCreateProfile(const std::filesystem::path& _path, std::span<const std::byte, PlayerId::SIZE_BYTES> _randomBytes,
                                       Profile& _outProfile, std::string& _outError);

} // namespace Game
