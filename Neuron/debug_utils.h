#ifndef DEBUG_UTILS_H
#define DEBUG_UTILS_H

#include "vector3.h"

char* HashDouble(float value, char* buffer);
char* HashVector3(const Vector3& value, char* buffer);

#endif
