// Precompiled header for the tests: WindowsHeaders.h first, so the one owner of the Windows macros (AGENTS.md §4) is
// seen before the test framework or anything else pulls in <windows.h>.
#pragma once

#include "WindowsHeaders.h"

#include "CppUnitTest.h"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>
