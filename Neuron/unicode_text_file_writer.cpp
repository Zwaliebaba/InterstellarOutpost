#include "pch.h"
#include "unicode_text_file_writer.h"
#include <fcntl.h>
#include <io.h>

static unsigned int s_offsets[] = {31, 7, 9, 1, 11, 2, 5, 5, 3, 17, 40, 12, 35, 22, 27, 2};

UnicodeTextFileWriter::UnicodeTextFileWriter(char* _filename, bool _encrypt, bool _assertOnFail)
  : TextFileWriter(_filename, false,
                   _assertOnFail)	
{
  if (!m_canWrite)
    return;

  _setmode(_fileno(m_file), _O_U16TEXT);
  wchar_t BOM[2];
  BOM[0] = 0xFEFF;
  BOM[1] = 0x0;

  if (fputws(BOM, m_file) == WEOF)
  {
    // Error opening file
    fclose(m_file);
    m_file = nullptr;
    m_canWrite = false;
  }
  else if (_encrypt)
    fwprintf(m_file, L"redshirt2");

  m_encrypt = _encrypt;
}

UnicodeTextFileWriter::operator bool() const { return TextFileWriter::operator bool(); }

int UnicodeTextFileWriter::printf(const UnicodeString& _str) { return printf(_str.m_unicodestring); }

int UnicodeTextFileWriter::printf(const wchar_t* _fmt, ...)
{
  wchar_t buf[10240];
  va_list ap;
  va_start(ap, _fmt);

  int len = vswprintf(buf, sizeof(buf) / sizeof(wchar_t), _fmt, ap);

  if (m_encrypt)
  {
    for (int i = 0; i < len; ++i)
    {
      if (buf[i] > 32)
      {
        m_offsetIndex++;
        m_offsetIndex %= 16;
        int j = buf[i] + s_offsets[m_offsetIndex];
        if (j >= 128)
          j -= 95;
        buf[i] = j;
      }
    }
  }

  if (!m_canWrite)
    return -1;

  return fputws(buf, m_file);
}
