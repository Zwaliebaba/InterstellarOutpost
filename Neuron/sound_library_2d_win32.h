#ifndef INCLUDED_SOUND_LIBRARY_2D_WIN32
#define INCLUDED_SOUND_LIBRARY_2D_WIN32

#include <MMSystem.h>
#include <stdio.h>
#include "sound_library_2d.h"

//*****************************************************************************
// Class SoundLib2dBuf
//*****************************************************************************

class SoundLib2dBuf
{
  public:
    StereoSample* m_buffer;
    WAVEHDR m_header;

    SoundLib2dBuf();
    ~SoundLib2dBuf();
};

//*****************************************************************************
// Class SoundLibrary2d
//*****************************************************************************

class SoundLibrary2dWin32 : public SoundLibrary2d
{
  protected:
    FILE* m_wavOutput;
    SoundLib2dBuf* m_buffers;
    unsigned int m_numBuffers;
    unsigned int m_nextBuffer;		// Index of next buffer to send to sound card

  public:
    unsigned int m_fillsRequested;	// Number of outstanding requests for more sound data that Windows has issued
    void (*m_callback)(StereoSample* buf, unsigned int numSamples);

    void Stop() override;

    SoundLibrary2dWin32();
    ~SoundLibrary2dWin32() override;

    void SetCallback(void (*_callback)(StereoSample*, unsigned int)) override;
    void TopupBuffer() override;

    void StartRecordToFile(const char* _filename) override;
    void EndRecordToFile() override;
};

extern SoundLibrary2d* g_soundLibrary2d;

#endif
