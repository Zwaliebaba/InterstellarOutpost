#include "pch.h"

#include "DurableFile.h"

#if defined(_WIN32)
#   include "WindowsHeaders.h"
#else
#   include <cerrno>
#   include <fcntl.h>
#   include <unistd.h>
#endif

#include <fstream>
#include <system_error>

namespace Neuron
{

namespace
{

/// Where a file's next version is written before it replaces the file.
[[nodiscard]] std::filesystem::path TemporaryPath(const std::filesystem::path& _path)
{
  std::filesystem::path temporary = _path;
  temporary += ".tmp";
  return temporary;
}

// The two steps that differ by platform: write and flush a new file, then put it in place of the old one.
#if defined(_WIN32)

[[nodiscard]] std::string WithLastError(const std::string& _what)
{
  return _what + " (Windows error " + std::to_string(GetLastError()) + ")";
}

[[nodiscard]] bool WriteAndFlush(const std::filesystem::path& _path, std::span<const std::byte> _bytes, std::string& _outError)
{
  const HANDLE file = CreateFileW(_path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
  if (file == INVALID_HANDLE_VALUE)
  {
    _outError = WithLastError("could not create the temporary file");
    return false;
  }
  constexpr std::size_t MAX_CHUNK_BYTES = std::size_t{1} << 30; // WriteFile takes a DWORD
  bool written = true;
  for (std::size_t offset = 0; written && offset < _bytes.size();)
  {
    const auto chunkBytes = static_cast<DWORD>(std::min(_bytes.size() - offset, MAX_CHUNK_BYTES));
    DWORD wroteBytes = 0;
    written = WriteFile(file, _bytes.data() + offset, chunkBytes, &wroteBytes, nullptr) != FALSE && wroteBytes == chunkBytes;
    offset += wroteBytes;
  }
  const bool flushed = written && FlushFileBuffers(file) != FALSE;
  if (!flushed)
  {
    _outError = WithLastError(written ? "could not flush the temporary file to the disk" : "could not write the temporary file");
  }
  CloseHandle(file);
  return flushed;
}

[[nodiscard]] bool Replace(const std::filesystem::path& _from, const std::filesystem::path& _to, std::string& _outError)
{
  if (MoveFileExW(_from.c_str(), _to.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) == FALSE)
  {
    _outError = WithLastError("could not replace the file with the temporary one");
    return false;
  }
  return true;
}

#else

[[nodiscard]] std::string WithErrno(const std::string& _what)
{
  return _what + " (" + std::generic_category().message(errno) + ")";
}

[[nodiscard]] bool WriteAndFlush(const std::filesystem::path& _path, std::span<const std::byte> _bytes, std::string& _outError)
{
  const int file = ::open(_path.c_str(), O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0644);
  if (file < 0)
  {
    _outError = WithErrno("could not create the temporary file");
    return false;
  }
  bool written = true;
  for (std::size_t offset = 0; written && offset < _bytes.size();)
  {
    const ssize_t wroteBytes = ::write(file, _bytes.data() + offset, _bytes.size() - offset);
    written = wroteBytes > 0 || (wroteBytes < 0 && errno == EINTR);
    offset += wroteBytes > 0 ? static_cast<std::size_t>(wroteBytes) : 0;
  }
  const bool flushed = written && ::fsync(file) == 0;
  if (!flushed)
  {
    _outError = WithErrno(written ? "could not flush the temporary file to the disk" : "could not write the temporary file");
  }
  ::close(file);
  return flushed;
}

[[nodiscard]] bool Replace(const std::filesystem::path& _from, const std::filesystem::path& _to, std::string& _outError)
{
  std::error_code error;
  std::filesystem::rename(_from, _to, error);
  if (error)
  {
    _outError = "could not replace the file with the temporary one (" + error.message() + ")";
    return false;
  }
  // The rename is an entry in the folder, so it is durable once the folder is.
  const std::filesystem::path folder = _to.has_parent_path() ? _to.parent_path() : std::filesystem::path(".");
  const int directory = ::open(folder.c_str(), O_RDONLY | O_DIRECTORY | O_CLOEXEC);
  if (directory >= 0)
  {
    static_cast<void>(::fsync(directory));
    ::close(directory);
  }
  return true;
}

#endif

} // namespace

bool WriteFileDurably(const std::filesystem::path& _path, std::span<const std::byte> _bytes, std::string& _outError)
{
  const std::filesystem::path temporary = TemporaryPath(_path);
  if (!WriteAndFlush(temporary, _bytes, _outError))
  {
    std::error_code ignored;
    std::filesystem::remove(temporary, ignored);
    return false;
  }
  return Replace(temporary, _path, _outError);
}

FileReadOutcome ReadWholeFile(const std::filesystem::path& _path, std::size_t _maxBytes, std::vector<std::byte>& _outBytes,
                              std::string& _outError)
{
  _outBytes.clear();
  std::error_code error;
  const std::filesystem::file_status status = std::filesystem::status(_path, error);
  if (status.type() == std::filesystem::file_type::not_found)
  {
    return FileReadOutcome::Missing;
  }
  if (error || status.type() != std::filesystem::file_type::regular)
  {
    _outError = error ? "could not be examined (" + error.message() + ")" : "is not a regular file";
    return FileReadOutcome::Failed;
  }
  const std::uintmax_t sizeBytes = std::filesystem::file_size(_path, error);
  if (error)
  {
    _outError = "could not be examined (" + error.message() + ")";
    return FileReadOutcome::Failed;
  }
  if (sizeBytes > _maxBytes)
  {
    _outError = "is " + std::to_string(sizeBytes) + " bytes, more than the " + std::to_string(_maxBytes) + " a valid one can be";
    return FileReadOutcome::Failed;
  }

  std::ifstream file(_path, std::ios::binary);
  std::vector<std::byte> bytes(static_cast<std::size_t>(sizeBytes));
  if (!file || !file.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(bytes.size())) ||
      file.peek() != std::ifstream::traits_type::eof())
  {
    _outError = "could not be read whole";
    return FileReadOutcome::Failed;
  }
  _outBytes = std::move(bytes);
  return FileReadOutcome::Read;
}

} // namespace Neuron
