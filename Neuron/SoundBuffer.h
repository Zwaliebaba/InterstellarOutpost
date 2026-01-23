/*
 * SoundBuffer.h
 *
 * Audio buffer loading and management for XAudio2.
 * Handles WAV and ADPCM format loading.
 *
 * Part of the QMixer to XAudio2 migration.
 */
#pragma once

#ifdef USE_XAUDIO2

#include <xaudio2.h>
#include "pieTypes.h"

//-----------------------------------------------------------------------------
// Sound Buffer Structure
//-----------------------------------------------------------------------------

struct SoundBuffer
{
    uint8_t* pData;             // Audio data (PCM or ADPCM)
    UDWORD dataSize;            // Size of audio data in bytes
    WAVEFORMATEX format;        // Wave format
    SDWORD durationMs;          // Duration in milliseconds
    BOOL isCompressed;          // TRUE if ADPCM compressed
};

//-----------------------------------------------------------------------------
// Sound Buffer Functions
//-----------------------------------------------------------------------------

namespace SoundBufferUtils
{
    /*
     * Load a WAV file from memory buffer.
     * Supports PCM and MS-ADPCM formats.
     *
     * @param pFileData     Pointer to WAV file data
     * @param fileSize      Size of file data
     * @param pBuffer       Output sound buffer (caller owns memory)
     * @return              TRUE on success
     */
    BOOL LoadFromMemory(const uint8_t* pFileData, UDWORD fileSize, SoundBuffer* pBuffer);

    /*
     * Load a WAV file from disk.
     *
     * @param filename      Path to WAV file
     * @param pBuffer       Output sound buffer
     * @return              TRUE on success
     */
    BOOL LoadFromFile(const char* filename, SoundBuffer* pBuffer);

    /*
     * Free sound buffer data.
     *
     * @param pBuffer       Sound buffer to free
     */
    void Free(SoundBuffer* pBuffer);

    /*
     * Get duration of audio in milliseconds.
     *
     * @param pBuffer       Sound buffer
     * @return              Duration in milliseconds
     */
    SDWORD GetDurationMs(const SoundBuffer* pBuffer);

    /*
     * Convert ADPCM buffer to PCM.
     * XAudio2 can play ADPCM directly, but this is useful for effects.
     *
     * @param pInput        ADPCM sound buffer
     * @param pOutput       Output PCM sound buffer
     * @return              TRUE on success
     */
    BOOL ConvertADPCMtoPCM(const SoundBuffer* pInput, SoundBuffer* pOutput);

} // namespace SoundBufferUtils

//-----------------------------------------------------------------------------
// RIFF/WAV Parsing Structures
//-----------------------------------------------------------------------------

#pragma pack(push, 1)

struct RIFFHeader
{
    uint32_t chunkID;       // 'RIFF'
    uint32_t chunkSize;     // File size - 8
    uint32_t format;        // 'WAVE'
};

struct WAVChunkHeader
{
    uint32_t chunkID;       // Chunk identifier
    uint32_t chunkSize;     // Chunk size
};

struct WAVFormatChunk
{
    uint16_t audioFormat;   // 1 = PCM, 2 = ADPCM
    uint16_t numChannels;   // 1 = mono, 2 = stereo
    uint32_t sampleRate;    // Samples per second
    uint32_t byteRate;      // Bytes per second
    uint16_t blockAlign;    // Bytes per sample frame
    uint16_t bitsPerSample; // Bits per sample
};

#pragma pack(pop)

// Chunk IDs
#define RIFF_ID     0x46464952  // 'RIFF'
#define WAVE_ID     0x45564157  // 'WAVE'
#define FMT_ID      0x20746D66  // 'fmt '
#define DATA_ID     0x61746164  // 'data'
#define FACT_ID     0x74636166  // 'fact'

//-----------------------------------------------------------------------------
// Sound Buffer Implementation (inline for header-only option)
//-----------------------------------------------------------------------------

namespace SoundBufferUtils
{

inline BOOL LoadFromMemory(const uint8_t* pFileData, UDWORD fileSize, SoundBuffer* pBuffer)
{
    if (pFileData == nullptr || pBuffer == nullptr || fileSize < sizeof(RIFFHeader))
        return FALSE;

    // Initialize output
    memset(pBuffer, 0, sizeof(SoundBuffer));

    const uint8_t* pCurrent = pFileData;
    const uint8_t* pEnd = pFileData + fileSize;

    // Read RIFF header
    const RIFFHeader* pRiff = reinterpret_cast<const RIFFHeader*>(pCurrent);
    if (pRiff->chunkID != RIFF_ID || pRiff->format != WAVE_ID)
    {
        DBERROR(("SoundBuffer: Invalid RIFF/WAVE header"));
        return FALSE;
    }
    pCurrent += sizeof(RIFFHeader);

    // Parse chunks
    BOOL foundFormat = FALSE;
    BOOL foundData = FALSE;

    while (pCurrent + sizeof(WAVChunkHeader) <= pEnd)
    {
        const WAVChunkHeader* pChunk = reinterpret_cast<const WAVChunkHeader*>(pCurrent);
        const uint8_t* pChunkData = pCurrent + sizeof(WAVChunkHeader);
        UDWORD chunkDataSize = pChunk->chunkSize;

        // Bounds check
        if (pChunkData + chunkDataSize > pEnd)
            break;

        switch (pChunk->chunkID)
        {
            case FMT_ID:
            {
                if (chunkDataSize < sizeof(WAVFormatChunk))
                {
                    DBERROR(("SoundBuffer: Format chunk too small"));
                    return FALSE;
                }

                const WAVFormatChunk* pFmt = reinterpret_cast<const WAVFormatChunk*>(pChunkData);

                // Fill WAVEFORMATEX
                pBuffer->format.wFormatTag = pFmt->audioFormat;
                pBuffer->format.nChannels = pFmt->numChannels;
                pBuffer->format.nSamplesPerSec = pFmt->sampleRate;
                pBuffer->format.nAvgBytesPerSec = pFmt->byteRate;
                pBuffer->format.nBlockAlign = pFmt->blockAlign;
                pBuffer->format.wBitsPerSample = pFmt->bitsPerSample;
                pBuffer->format.cbSize = 0;

                // Check for extended format data (ADPCM)
                if (chunkDataSize > sizeof(WAVFormatChunk))
                {
                    uint16_t extraSize = *reinterpret_cast<const uint16_t*>(pChunkData + sizeof(WAVFormatChunk));
                    pBuffer->format.cbSize = extraSize;
                }

                pBuffer->isCompressed = (pFmt->audioFormat == WAVE_FORMAT_ADPCM);
                foundFormat = TRUE;
                break;
            }

            case DATA_ID:
            {
                // Allocate and copy audio data
                pBuffer->pData = static_cast<uint8_t*>(MALLOC(chunkDataSize));
                if (pBuffer->pData == nullptr)
                {
                    DBERROR(("SoundBuffer: Failed to allocate audio data"));
                    return FALSE;
                }
                memcpy(pBuffer->pData, pChunkData, chunkDataSize);
                pBuffer->dataSize = chunkDataSize;
                foundData = TRUE;
                break;
            }

            case FACT_ID:
                // Skip fact chunk (contains sample count for compressed formats)
                break;

            default:
                // Skip unknown chunks
                break;
        }

        // Move to next chunk (aligned to word boundary)
        pCurrent += sizeof(WAVChunkHeader) + ((chunkDataSize + 1) & ~1);
    }

    if (!foundFormat || !foundData)
    {
        DBERROR(("SoundBuffer: Missing format or data chunk"));
        Free(pBuffer);
        return FALSE;
    }

    // Calculate duration
    pBuffer->durationMs = GetDurationMs(pBuffer);

    return TRUE;
}

inline BOOL LoadFromFile(const char* filename, SoundBuffer* pBuffer)
{
    // Use existing file loading system
    // This would integrate with the game's resource system
    DBERROR(("SoundBuffer::LoadFromFile not implemented - use LoadFromMemory"));
    return FALSE;
}

inline void Free(SoundBuffer* pBuffer)
{
    if (pBuffer == nullptr)
        return;

    if (pBuffer->pData != nullptr)
    {
        FREE(pBuffer->pData);
        pBuffer->pData = nullptr;
    }
    pBuffer->dataSize = 0;
    pBuffer->durationMs = 0;
}

inline SDWORD GetDurationMs(const SoundBuffer* pBuffer)
{
    if (pBuffer == nullptr || pBuffer->format.nAvgBytesPerSec == 0)
        return 0;

    // Duration = data size / bytes per second * 1000
    return static_cast<SDWORD>((pBuffer->dataSize * 1000ULL) / pBuffer->format.nAvgBytesPerSec);
}

inline BOOL ConvertADPCMtoPCM(const SoundBuffer* pInput, SoundBuffer* pOutput)
{
    // XAudio2 handles ADPCM natively, so this is rarely needed
    // Implementation would use Windows ACM codec
    DBERROR(("SoundBuffer::ConvertADPCMtoPCM not implemented"));
    return FALSE;
}

} // namespace SoundBufferUtils

#endif // USE_XAUDIO2
