#pragma once

extern BOOL loadConfig(BOOL bResourceAvailable);
extern BOOL loadRenderMode(void);
extern BOOL saveConfig(void);
extern BOOL getWarzoneKeyNumeric(const STRING* pName, DWORD* val);
extern BOOL setWarzoneKeyNumeric(const STRING* pName, DWORD val);

extern BOOL bAllowSubtitles;
