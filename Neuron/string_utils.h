#ifndef __STRING_UTILS_H
#define __STRING_UTILS_H

#include <string>

void StrToLower(char* _string);											// Lowercase the string
void StrToLower(std::string& _string);

void StrToLower(wchar_t* _string);
void StrToUpper(wchar_t* _string);

#include <sstream>

template <class T>
std::string ToString(const T& x)
{
  std::ostringstream s;
  s << x;
  return s.str();
}

#include <vector>

#ifdef TRACK_MEMORY_LEAKS
char    *newStr         ( const char *_file, int _line, const char *s);             // Make a copy of s, use delete[] to reclaim storage
wchar_t *newStr         ( const char *_file, int _line, const wchar_t *s);
#define newStr( x )		newStr( __FILE__, __LINE__, x )
#else
char* newStr(const char* s);											// Make a copy of s, use delete[] to reclaim storage
wchar_t* newStr(const wchar_t* s);
#endif

// replace target with string in subject

// Removes dangerous characters like %, replaces with safe characters

// Removes trailing /n, /r, space

#ifdef TARGET_OS_LINUX
#ifndef stricmp
#define stricmp strcasecmp
#endif
#endif // TARGET_OS_LINUX

#endif // __STRING_UTILS_H
