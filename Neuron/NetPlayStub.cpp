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

uint32_t NEThashFile(char* pFileName)
{
    if (!pFileName)
        return 0;

    FILE* file = nullptr;
    if (fopen_s(&file, pFileName, "rb") != 0 || !file)
        return 0;

    uint32_t hash = 0;
    uint8_t buffer[1024];
    size_t bytesRead;

    while ((bytesRead = fread(buffer, 1, sizeof(buffer), file)) > 0)
    {
        hash = NEThashBuffer(buffer, static_cast<uint32_t>(bytesRead));
    }

    fclose(file);
    return hash;
}

UCHAR NEThashVal(uint32_t value)
{
    // Simple hash reduction to single byte
    UCHAR result = 0;
    result ^= static_cast<UCHAR>(value & 0xFF);
    result ^= static_cast<UCHAR>((value >> 8) & 0xFF);
    result ^= static_cast<UCHAR>((value >> 16) & 0xFF);
    result ^= static_cast<UCHAR>((value >> 24) & 0xFF);
    return result;
}

uint32_t NEThashBuffer(const uint8_t* pData, uint32_t size)
{
    if (!pData || size == 0)
        return 0;

    // Simple FNV-1a style hash
    uint32_t hash = 2166136261u;
    for (uint32_t i = 0; i < size; ++i)
    {
        hash ^= pData[i];
        hash *= 16777619u;
    }
    return hash;
}
