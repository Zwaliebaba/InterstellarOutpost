#include "pch.h"
#include "file_system.h"
#include "binary_stream_readers.h"
#include "filesys_utils.h"
#include "string_utils.h"
#include "text_stream_readers.h"

FileSystem* g_fileSystem = nullptr;

FileSystem::FileSystem() {}

FileSystem::~FileSystem() {}

TextReader* FileSystem::GetTextReader(const char* _filename)
{
  TextReader* reader = nullptr;

  for (int i = 0; i < m_searchPath.Size(); ++i)
  {
    char fullFilename[512];
    sprintf(fullFilename, "%s%s", m_searchPath[i], _filename);
    if (DoesFileExist(fullFilename))
    {
      reader = new TextFileReader(fullFilename);
      break;
    }
  }

  if (!reader)
  {
    if (DoesFileExist(_filename))
      reader = new TextFileReader(_filename);
  }

  return reader;
}

BinaryReader* FileSystem::GetBinaryReader(const char* _filename)
{
  BinaryReader* reader = nullptr;

  for (int i = 0; i < m_searchPath.Size(); ++i)
  {
    char fullFilename[512];
    sprintf(fullFilename, "%s%s", m_searchPath[i], _filename);
    if (DoesFileExist(fullFilename))
    {
      reader = new BinaryFileReader(fullFilename);
      break;
    }
  }

  if (!reader)
  {
    if (DoesFileExist(_filename))
      reader = new BinaryFileReader(_filename);
  }

  return reader;
}

int WildCmp(const char* wild, const char* string)
{
  const char* cp = nullptr;
  const char* mp = nullptr;

  while ((*string) && (*wild != '*'))
  {
    if ((*wild != *string) && (*wild != '?'))
      return 0;
    wild++;
    string++;
  }

  while (*string)
  {
    if (*wild == '*')
    {
      if (!*++wild)
        return 1;
      mp = wild;
      cp = string + 1;
    }
    else if ((*wild == *string) || (*wild == '?'))
    {
      wild++;
      string++;
    }
    else
    {
      wild = mp;
      string = cp++;
    }
  }

  while (*wild == '*')
    wild++;
  return !*wild;
}

// The string is copied and entered into llist
// in correct alphabetical order.
// The string wont be added if it is already present.
void OrderedInsert(LList<char*>* _llist, const char* _newString)
{
  bool added = false;

  for (int i = 0; i < _llist->Size() - 1; ++i)
  {
    char* thisString = _llist->GetData(i);
    if (strcmp(_newString, thisString) == 0)
    {
      // String duplicate
      return;
    }
    if (strcmp(_newString, thisString) < 0)
    {
      _llist->PutDataAtIndex(newStr(_newString), i);
      added = true;
      break;
    }
  }

  if (!added)
    _llist->PutDataAtEnd(newStr(_newString));
}

void FileSystem::ClearSearchPath() { m_searchPath.EmptyAndDelete(); }

void FileSystem::AddSearchPath(const char* _path) { m_searchPath.PutData(newStr(_path)); }
