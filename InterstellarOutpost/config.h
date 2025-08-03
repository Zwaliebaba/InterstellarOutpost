#pragma once

extern BOOL loadConfig				(BOOL bResourceAvailable);
extern BOOL saveConfig				(VOID);
extern BOOL getWarzoneKeyNumeric	(const STRING *pName,DWORD *val);
extern BOOL openWarzoneKey			(VOID);
extern BOOL closeWarzoneKey			(VOID);
extern BOOL setWarzoneKeyNumeric	(const STRING *pName,DWORD val);

extern BOOL	bAllowSubtitles;
