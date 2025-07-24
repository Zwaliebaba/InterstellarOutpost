#ifndef INCLUDED_FILESYS_UTILS
#define INCLUDED_FILESYS_UTILS

#include "llist.h"

#undef CreateDirectory

std::vector<std::string> ListDirectory(const char* _dir, const char* _filter, bool fullFilename = true);
std::vector<std::string> ListSubDirectoryNames(const char* _dir);

bool IsDirectory(const char* _fullPath);
bool DoesFileExist(const char* _fullPath);
bool AreFilesIdentical(const char* _name1, const char* _name2);

char* ConcatPaths(const char* _firstComponent, ...);
char* GetDirectoryPart(const char* _fullFilePath);
char* GetFilenamePart(const char* _fullFilePath);
const char* GetExtensionPart(const char* _fileFilePath);
char* RemoveExtension(const char* _fullFileName);

bool CreateDirectory(const char* _directory);
bool CreateDirectoryRecursively(const char* _directory);
void DeleteThisFile(const char* _filename);

#endif
