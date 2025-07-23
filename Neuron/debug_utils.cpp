#include "pch.h"
#include "debug_utils.h"
#include "string_utils.h"
#include "matrix34.h"
#include "net_mutex.h"
#include "vector3.h"

static char* s_AppDebugOutRedirect = nullptr;
static char* s_AppDebugLogPathPrefix = nullptr;

//
// Returns a new string containing the full path name for the log file _filename, inside the
// appropriate directory.
//
char* AppDebugLogPath(const char* _filename)
{
  if (s_AppDebugLogPathPrefix)
  {
    auto path = new char[strlen(_filename) + strlen(s_AppDebugLogPathPrefix) + 1];

    strcpy(path, s_AppDebugLogPathPrefix);
    strcat(path, _filename);
    return path;
  }
  return newStr(_filename);
}

void AppDebugLogPathPrefix(const char* _filename)
{
  if (s_AppDebugLogPathPrefix)
    delete [] s_AppDebugLogPathPrefix;
  s_AppDebugLogPathPrefix = newStr(_filename);
}

#ifndef WIN32
inline
void OutputDebugString( const char *s )
{
	fputs( s, stderr );
}
#endif

void AppDebugOutRedirect(const char* _filename)
{
  // re-using same log file is a no-op
  if (!s_AppDebugOutRedirect || strcmp(s_AppDebugOutRedirect, AppDebugLogPath(_filename)) != 0)
  {
    s_AppDebugOutRedirect = AppDebugLogPath(_filename);

    // Check we have write access, and clear the file

    FILE* file = fopen(s_AppDebugOutRedirect, "w");

    if (!file)
    {
      delete s_AppDebugOutRedirect;
      s_AppDebugOutRedirect = nullptr;

      AppDebugOut("Failed to open %s for writing\n", _filename);
    }
    else
      fclose(file);
  }
}

#ifndef NO_DEBUG_OUTPUT

static NetMutex s_appDebugOutMutex;

void AppDebugOut(const char* _msg, ...)
{
  char buf[10240];
  va_list ap;
  va_start(ap, _msg);
  vsprintf(buf, _msg, ap);

  if (s_AppDebugOutRedirect)
  {
    NetLockMutex lock(s_appDebugOutMutex);

    FILE* file = fopen(s_AppDebugOutRedirect, "a");
    if (!file)
    {
      // recursion without termination is not good for stack :)
      // I changed order so that AppDebugOut goes last
      delete s_AppDebugOutRedirect;
      s_AppDebugOutRedirect = nullptr;
      OutputDebugStringA(buf);
      AppDebugOut("Failed to open %s for writing\n", s_AppDebugOutRedirect);
    }
    else
    {
      fprintf(file, "%s", buf);
      fclose(file);
    }
  }
  else
    OutputDebugStringA(buf);
}

void AppDebugOutData(const void* _data, int _dataLen)
{
  for (int i = 0; i < _dataLen; ++i)
  {
    if (i % 16 == 0)
      AppDebugOut("\n");
    AppDebugOut("%02x ", static_cast<const unsigned char*>(_data)[i]);
  }
  AppDebugOut("\n\n");
}

void AppDebugOutData(const int* _data, int _dataLen)
{
  for (int i = 0; i < _dataLen; ++i)
  {
    if (i % 16 == 0)
      AppDebugOut("\n");
    AppDebugOut("%d ", _data[i]);
  }
  AppDebugOut("\n\n");
}
#endif // NO_DEBUG_OUTPUT

#if !defined( NO_DEBUG_ASSERT ) && !defined( AppDebugAssert )
void AppDebugAssert(bool _condition)
{
  if (!_condition)
  {
#ifdef WIN32
    ShowCursor(true);
    _ASSERT(_condition);
#else
		abort();
#endif
  }
}
#endif // NO_DEBUG_ASSERT

void AppReleaseAssertFailed(const char* _msg, ...)
{
  char buf[512];
  va_list ap;
  va_start(ap, _msg);
  vsprintf(buf, _msg, ap);

#if defined(WIN32)
  ShowCursor(true);
  MessageBoxA(nullptr, buf, "Fatal Error", MB_OK);
#else
	fputs(buf, stderr);
#endif

#ifndef _DEBUG
	AppGenerateBlackBox("blackbox.txt",buf);
	throw;
	//exit(-1);
#else
#ifdef WIN32
  _ASSERT(false);
#else
	abort();
#endif
#endif // _DEBUG
}

void AppReleaseExit(const char* _msg, ...)
{
  char buf[512];
  va_list ap;
  va_start(ap, _msg);
  vsprintf(buf, _msg, ap);

  AppDebugOut("%s\n", buf);
#if defined(WIN32)
  ShowCursor(true);
  MessageBoxA(nullptr, buf, "Exit", MB_OK);
#else
	fputs(buf, stderr);
#endif

#ifndef _DEBUG
	AppGenerateBlackBox("blackbox.txt",buf);
	exit(-1);
#else
#ifdef WIN32
  _ASSERT(false);
#else
	abort();
#endif
#endif // _DEBUG
}

// Requires 17 bytes (with NUL)
char* HashDouble(double value, char* buffer)
{
  union
  {
    double doublePart;
    unsigned long long intPart;
  } v;

  v.doublePart = value;
  unsigned long long i = v.intPart;

  for (int j = 0; j < 16; ++j)
  {
    unsigned int val = i & 0xF;
    if (val <= 9)
      buffer[j] = '0' + val;
    else
      buffer[j] = 'a' + (val - 10);
    i >>= 4;
  }
  buffer[16] = '\0';

  return buffer;
};

// Requires 53 bytes (with NUL)
char* HashVector3(const Vector3& value, char* buffer)
{
  char* s = buffer;

  *s++ = '(';
  HashDouble(value.x, s);
  s += 16;
  *s++ = ',';
  HashDouble(value.y, s);
  s += 16;
  *s++ = ',';
  HashDouble(value.z, s);
  s += 16;
  *s++ = ')';
  *s++ = '\0';

  return buffer;
}

// Requires 214 bytes (with NUL)
char* HashMatrix34(const Matrix34& value, char* buffer)
{
  char* s = buffer;

  *s++ = '(';
  HashVector3(value.r, s);
  s += 16 * 3 + 4;
  *s++ = ',';
  HashVector3(value.u, s);
  s += 16 * 3 + 4;
  *s++ = ',';
  HashVector3(value.f, s);
  s += 16 * 3 + 4;
  *s++ = ',';
  HashVector3(value.pos, s);
  s += 16 * 3 + 4;
  *s++ = ')';
  *s++ = '\0';

  return buffer;
}
