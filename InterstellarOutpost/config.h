#pragma once

BOOL loadConfig(BOOL bResourceAvailable);
BOOL loadRenderMode(void);
BOOL saveConfig(void);
BOOL getWarzoneKeyNumeric(const char* pName, DWORD* val);
BOOL setWarzoneKeyNumeric(const char* pName, DWORD val);

extern BOOL bAllowSubtitles;
