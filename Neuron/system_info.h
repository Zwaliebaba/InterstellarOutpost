#ifndef INCLUDED_SYSTEM_INFO_H
#define INCLUDED_SYSTEM_INFO_H

class LocaleInfo
{
  public:
    char* m_language;
    char* m_country;

    LocaleInfo()
      : m_language(nullptr),
        m_country(nullptr) {}

    ~LocaleInfo()
    {
      delete [] m_language;
      delete [] m_country;
    }
};

class AudioInfo
{
  public:
    char** m_deviceNames;
    unsigned int m_numDevices;
    int m_preferredDevice;

    AudioInfo()
      : m_deviceNames(nullptr),
        m_numDevices(0) {}

    ~AudioInfo()
    {
      for (unsigned int i = 0; i < m_numDevices; ++i)
        free(m_deviceNames[i]);
      delete[] m_deviceNames;
    }
};

class SystemInfo
{
  void GetLocaleDetails();
  void GetAudioDetails();

  public:
    LocaleInfo m_localeInfo;
    AudioInfo m_audioInfo;

    SystemInfo();
};

extern SystemInfo* g_systemInfo;

#endif
