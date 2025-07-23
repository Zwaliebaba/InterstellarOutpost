#ifndef _included_unicodeTextFileWriter_h
#define _included_unicodeTextFileWriter_h

/*
 *	A thin wrapper for ordinary text file IO
 *  with the added ability to encrypt the data
 *  as it is sent to the file
 *
 */

#include <stdio.h>

#include "text_file_writer.h"
#include "unicode_string.h"

class UnicodeTextFileWriter : public TextFileWriter
{
  public:
    UnicodeTextFileWriter(char* _filename, bool _encrypt = false, bool _assertOnFail = true);

    operator bool() const override;

    int printf(const wchar_t* fmt, ...);
    int printf(const UnicodeString& _str);
};

#endif
