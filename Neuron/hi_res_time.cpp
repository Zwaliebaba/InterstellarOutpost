#include "pch.h"
#include "hi_res_time.h"

static float g_tickInterval = 1.0;
static float g_lastGetHighResTime = 0.0;
static float g_timeShift = 0.0;
static bool g_usingFakeTimeMode = false;
static float g_fakeTime;

// *** InitialiseHighResTime
void InitialiseHighResTime()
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
    g_lastGetHighResTime = g_fakeTime;
    return g_fakeTime;
  }

  float timeNow = GetLowLevelTime();
  timeNow -= g_timeShift;

  g_lastGetHighResTime = timeNow;
  return timeNow;
}

void SetFakeTimeMode()
{
  g_fakeTime = GetHighResTime();
  g_usingFakeTimeMode = true;
}

void SetRealTimeMode()
{
  g_usingFakeTimeMode = false;
  float realTime = GetLowLevelTime();
  g_timeShift = realTime - g_fakeTime;
}

void IncrementFakeTime(float _increment) { g_fakeTime += _increment; }
