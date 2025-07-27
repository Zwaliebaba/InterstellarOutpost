#include "pch.h"
#include "hi_res_time.h"

static float g_tickInterval = 1.0;
static float g_timeShift = 0.0;
static bool g_usingFakeTimeMode = false;
static float g_fakeTime;

// *** InitializeHighResTime
void InitializeHighResTime()
{
  // Start be getting the frequency the Performance Counter uses.
  // We need to use the Performance Counter to calibrate the Pentium
  // Counter, if we are going to use it.
  LARGE_INTEGER count;
  QueryPerformanceFrequency(&count);
  g_tickInterval = 1.0 / static_cast<float>(count.QuadPart);
}

inline float GetLowLevelTime()
{
  LARGE_INTEGER count;

  static LARGE_INTEGER startTime;
  static bool initted = false;

  if (!initted)
  {
    QueryPerformanceCounter(&startTime);
    initted = true;
  }

  QueryPerformanceCounter(&count);
  return static_cast<float>(count.QuadPart - startTime.QuadPart) * g_tickInterval;
}

// *** GetHighResTime
float GetHighResTime()
{
  if (g_usingFakeTimeMode)
  {
      return g_fakeTime;
  }

  float timeNow = GetLowLevelTime();
  timeNow -= g_timeShift;

    return timeNow;
}

