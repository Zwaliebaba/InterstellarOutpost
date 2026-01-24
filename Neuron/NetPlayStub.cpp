/*
 * NetPlayStub.cpp
 *
 * Hash function implementations for save game compatibility.
 * Global variables are now defined in NetPlayCompat.cpp.
 */
#include "pch.h"
#include "NetPlayStub.h"
#include <cstdio>

// Hash functions - kept functional for save game compatibility

UDWORD NEThashFile(char* pFileName)
{
    if (!pFileName)
        return 0;

    FILE* file = nullptr;
    if (fopen_s(&file, pFileName, "rb") != 0 || !file)
        return 0;

    UDWORD hash = 0;
    uint8_t buffer[1024];
    size_t bytesRead;

    while ((bytesRead = fread(buffer, 1, sizeof(buffer), file)) > 0)
    {
        hash = NEThashBuffer(buffer, static_cast<UDWORD>(bytesRead));
    }

    fclose(file);
    return hash;
}

UCHAR NEThashVal(UDWORD value)
{
    // Simple hash reduction to single byte
    UCHAR result = 0;
    result ^= static_cast<UCHAR>(value & 0xFF);
    result ^= static_cast<UCHAR>((value >> 8) & 0xFF);
    result ^= static_cast<UCHAR>((value >> 16) & 0xFF);
    result ^= static_cast<UCHAR>((value >> 24) & 0xFF);
    return result;
}

UDWORD NEThashBuffer(const uint8_t* pData, UDWORD size)
{
    if (!pData || size == 0)
        return 0;

    // Simple FNV-1a style hash
    UDWORD hash = 2166136261u;
    for (UDWORD i = 0; i < size; ++i)
    {
        hash ^= pData[i];
        hash *= 16777619u;
    }
    return hash;
}
