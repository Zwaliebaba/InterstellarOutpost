#include "pch.h"

#include "DurableFile.h"

#include <chrono>
#include <filesystem>
#include <fstream>
#include <initializer_list>
#include <string>
#include <system_error>
#include <vector>

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

namespace NeuronCoreTests
{

namespace
{

/// A folder of its own under the system's temporary folder, removed with everything in it at the end of the test.
class TemporaryFolder
{
public:
  TemporaryFolder()
    : m_path(std::filesystem::temp_directory_path() /
             ("DurableFileTests-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count())))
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

[[nodiscard]] std::vector<std::byte> Bytes(std::initializer_list<unsigned> _values)
{
  std::vector<std::byte> bytes;
  for (const unsigned value : _values)
  {
    bytes.push_back(static_cast<std::byte>(value));
  }
  return bytes;
}

} // namespace

TEST_CLASS(DurableFileTests)
{
public:
  TEST_METHOD(AFileRoundTrips)
  {
    const TemporaryFolder folder;
    const std::filesystem::path path = folder.Path() / "Universe.dat";
    const std::vector<std::byte> written = Bytes({0x00, 0xFF, 0x10, 0x0D, 0x0A, 0x1A});
    std::string error;
    Assert::IsTrue(Neuron::WriteFileDurably(path, written, error));
    std::vector<std::byte> read;
    Assert::IsTrue(Neuron::ReadWholeFile(path, 1024, read, error) == Neuron::FileReadOutcome::Read);
    Assert::IsTrue(read == written);
    Assert::IsFalse(std::filesystem::exists(folder.Path() / "Universe.dat.tmp")); // renamed into place, not copied

    // An empty file is a file.
    Assert::IsTrue(Neuron::WriteFileDurably(path, {}, error));
    Assert::IsTrue(Neuron::ReadWholeFile(path, 1024, read, error) == Neuron::FileReadOutcome::Read);
    Assert::IsTrue(read.empty());
  }

  TEST_METHOD(AWriteReplacesTheWholeFile)
  {
    const TemporaryFolder folder;
    const std::filesystem::path path = folder.Path() / "Universe.dat";
    std::string error;
    Assert::IsTrue(Neuron::WriteFileDurably(path, Bytes({1, 2, 3, 4, 5, 6, 7, 8}), error));
    Assert::IsTrue(Neuron::WriteFileDurably(path, Bytes({9, 9}), error));
    std::vector<std::byte> read;
    Assert::IsTrue(Neuron::ReadWholeFile(path, 1024, read, error) == Neuron::FileReadOutcome::Read);
    Assert::IsTrue(read == Bytes({9, 9})); // shorter, and none of the old file is left at the end
  }

  TEST_METHOD(ALeftoverTemporaryFileIsIgnoredAndReplaced)
  {
    // What a crash between the write and the rename leaves: the old file, and a .tmp beside it.
    const TemporaryFolder folder;
    const std::filesystem::path path = folder.Path() / "Universe.dat";
    std::string error;
    Assert::IsTrue(Neuron::WriteFileDurably(path, Bytes({1, 2, 3}), error));
    {
      std::ofstream torn(folder.Path() / "Universe.dat.tmp", std::ios::binary);
      torn << "half of something";
    }
    std::vector<std::byte> read;
    Assert::IsTrue(Neuron::ReadWholeFile(path, 1024, read, error) == Neuron::FileReadOutcome::Read);
    Assert::IsTrue(read == Bytes({1, 2, 3}));

    // The next write goes over the leftover, and the file is the new one.
    Assert::IsTrue(Neuron::WriteFileDurably(path, Bytes({4, 5}), error));
    Assert::IsTrue(Neuron::ReadWholeFile(path, 1024, read, error) == Neuron::FileReadOutcome::Read);
    Assert::IsTrue(read == Bytes({4, 5}));
    Assert::IsFalse(std::filesystem::exists(folder.Path() / "Universe.dat.tmp"));
  }

  TEST_METHOD(AMissingFileIsMissingAndALargeOneIsNotRead)
  {
    const TemporaryFolder folder;
    std::vector<std::byte> read = Bytes({7});
    std::string error;
    Assert::IsTrue(Neuron::ReadWholeFile(folder.Path() / "Nothing.dat", 1024, read, error) == Neuron::FileReadOutcome::Missing);
    Assert::IsTrue(read.empty());

    const std::filesystem::path path = folder.Path() / "Big.dat";
    Assert::IsTrue(Neuron::WriteFileDurably(path, std::vector<std::byte>(100), error));
    Assert::IsTrue(Neuron::ReadWholeFile(path, 99, read, error) == Neuron::FileReadOutcome::Failed);
    Assert::IsFalse(error.empty());
    Assert::IsTrue(read.empty());
    Assert::IsTrue(Neuron::ReadWholeFile(path, 100, read, error) == Neuron::FileReadOutcome::Read);
    Assert::AreEqual(std::size_t{100}, read.size());

    // A folder where the file should be is not a file.
    Assert::IsTrue(Neuron::ReadWholeFile(folder.Path(), 1024, read, error) == Neuron::FileReadOutcome::Failed);
  }

  TEST_METHOD(AWriteIntoAFolderThatIsNotThereFailsAndSaysSo)
  {
    const TemporaryFolder folder;
    std::string error;
    Assert::IsFalse(Neuron::WriteFileDurably(folder.Path() / "Missing" / "Universe.dat", Bytes({1}), error));
    Assert::IsFalse(error.empty());
  }
};

} // namespace NeuronCoreTests
