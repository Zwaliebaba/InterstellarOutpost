#ifndef INCLUDE_UNICODE_TEXT_STREAM_READERS_H
#define INCLUDE_UNICODE_TEXT_STREAM_READERS_H

#include <stdio.h>
#include <wchar.h>

#include "text_stream_readers.h"
#include "unicode_string.h"

//*****************************************************************************
// Class UnicodeTextReader
//*****************************************************************************

class UnicodeTextReader : public TextReader
{
  protected:
    UnicodeString m_unicodeline;
    UnicodeString m_restOfUnicodeLine;
    UnicodeString m_unicodeToken;
    WCHAR m_seperatorWchars[16];

    virtual void DoubleMaxLineLen();
    virtual wchar_t* ReadUnicodeLine(wchar_t* ws, size_t n);
    virtual WCHAR ReadUnicodeChar();

  public:
    UnicodeTextReader();
    ~UnicodeTextReader() override;

    bool IsOpen() const override;
    bool ReadLine() override;
    bool TokenAvailable() override;

    const UnicodeString& GetNextUnicodeToken() override;
    const UnicodeString& GetRestOfUnicodeLine() override;

    void SetSeperatorChars(const char* _seperatorChars) override;
    void SetDefaultSeperatorChars() override;

    void CleanLine() override;

    NO_COPY(UnicodeTextReader)
};

//*****************************************************************************
// Class UnicodeTextFileReader
//*****************************************************************************

class UnicodeTextFileReader : public UnicodeTextReader
{
  protected:
    FILE* m_file;
    wchar_t* ReadUnicodeLine(wchar_t* ws, size_t n) override;
    WCHAR ReadUnicodeChar() override;

  public:
    UnicodeTextFileReader(const char* _filename);
    ~UnicodeTextFileReader() override;

    bool IsOpen() const override;
    bool ReadLine() override;

    NO_COPY(UnicodeTextFileReader)
};

//*****************************************************************************
// Class UnicodeTextDataReader
//*****************************************************************************

class UnicodeTextDataReader : public UnicodeTextReader
{
  protected:
    const char* m_data;
    unsigned int m_dataSize;
    unsigned int m_offset;
    wchar_t* ReadUnicodeLine(wchar_t* ws, size_t n) override;
    WCHAR ReadUnicodeChar() override;

  public:
    UnicodeTextDataReader(const char* _data, unsigned int _dataSize, const char* _filename);

    bool IsOpen() const override;
    bool ReadLine() override;

    NO_COPY(UnicodeTextDataReader)
};

#endif
