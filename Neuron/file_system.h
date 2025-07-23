#ifndef _included_filesystem_h
#define _included_filesystem_h

/*
 * ===========
 * FILE SYSTEM
 * ===========
 *
 *	A file access system designed to allow an app 
 *  to open files for reading/writing.
 *  Will transparently load from compressed archives 
 *  if they are present.
 *
 */

class TextReader;
class BinaryReader;

#include "llist.h"

class FileSystem
{
  public:
    LList<char*> m_searchPath;                                                        // Use to set up mods

    FileSystem();
    ~FileSystem();

    TextReader* GetTextReader(const char* _filename);	                    // Caller must delete the TextReader when done
    BinaryReader* GetBinaryReader(const char* _filename);	                    // Caller must delete the BinaryReader when done

    void ClearSearchPath();
    void AddSearchPath(const char* _path);                                // Must be added in order
};

extern FileSystem* g_fileSystem;

#endif
