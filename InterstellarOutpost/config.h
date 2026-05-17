#pragma once

bool loadConfig(bool bResourceAvailable);
bool loadRenderMode(void);
bool saveConfig(void);
bool getWarzoneKeyNumeric(const char* pName, DWORD* val);
bool setWarzoneKeyNumeric(const char* pName, DWORD val);

extern bool bAllowSubtitles;
