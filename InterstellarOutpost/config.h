/*
 * config.h
 * load and save favourites to the registry.
 */

extern BOOL loadConfig(BOOL bResourceAvailable);
extern BOOL loadRenderMode(void);
extern BOOL saveConfig(void);
extern BOOL getWarzoneKeyNumeric(const STRING* pName, DWORD* val);
extern BOOL openWarzoneKey(void);
extern BOOL closeWarzoneKey(void);
extern BOOL setWarzoneKeyNumeric(const STRING* pName, DWORD val);

extern BOOL bAllowSubtitles;
