// Whole files written so that a crash leaves either the old one or the new one, never half of either (ADR-022).
#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <span>
#include <string>
#include <vector>

namespace Neuron
{

/// What ReadWholeFile found.
enum class FileReadOutcome : std::uint8_t
{
  Read,    // the whole file is in the output
  Missing, // there is no file at that path
  Failed   // there is one, and it could not be read whole: the error says why
};

/// Replaces the file at _path with _bytes, atomically and durably. The bytes go to `<_path>.tmp` first and are flushed to the
/// disk; only then is that file renamed over _path, and the rename is flushed too. A crash before the rename leaves the
/// previous file as it was, and a stale `.tmp` that nothing reads; a crash after it leaves the new one. The folder must
/// exist. False, with _outError saying what failed and the previous file untouched, on any failure. On Windows the
/// rename is MoveFileExW with MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH; elsewhere, so the tests run on Linux,
/// it is rename(2) after fsync(2), and the folder is synced as well.
[[nodiscard]] bool WriteFileDurably(const std::filesystem::path& _path, std::span<const std::byte> _bytes, std::string& _outError);

/// Reads the whole of the file at _path into _outBytes. A file larger than _maxBytes is not read: it fails, which bounds what
/// an untrusted file can make the caller allocate. On anything but Read, _outBytes is left empty.
[[nodiscard]] FileReadOutcome ReadWholeFile(const std::filesystem::path& _path, std::size_t _maxBytes, std::vector<std::byte>& _outBytes,
                                            std::string& _outError);

} // namespace Neuron
