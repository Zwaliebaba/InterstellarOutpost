#pragma once

#define NO_META_KEY				9999
#define KEYFUNC_TOGGLE_RADAR	20

using KEY_ACTION = enum
{
  KEYMAP_DOWN,
  KEYMAP_PRESSED,
  KEYMAP_RELEASED
};

using KEY_STATUS = enum
{
  KEYMAP__DEBUG,
  KEYMAP_ALWAYS,
  KEYMAP_ASSIGNABLE,
  KEYMAP_ALWAYS_PROCESS,
  KEYMAP___HIDE
};

#define KEY_IGNORE	(KEY_CODE)5190

struct KEY_MAPPING
{
  void (*function)(void);
  bool active;
  KEY_STATUS status;
  uint32_t lastCalled;
  KEY_CODE metaKeyCode;
  KEY_CODE altMetaKeyCode;
  KEY_CODE subKeyCode;
  KEY_ACTION action;
  char* pName;
  struct KEY_MAPPING* psNext;
};

KEY_MAPPING* keyAddMapping(KEY_STATUS status, KEY_CODE metaCode, KEY_CODE subcode, KEY_ACTION action, void (*pKeyMapFunc)(void),
                                  const char* name);
bool keyRemoveMapping(KEY_CODE metaCode, KEY_CODE subCode);
KEY_MAPPING* keyGetMappingFromFunction(void* function);
bool keyRemoveMappingPt(KEY_MAPPING* psToRemove);
KEY_MAPPING* keyFindMapping(KEY_CODE metaCode, KEY_CODE subCode);
void keyClearMappings(void);
void keyProcessMappings(bool bExclude);
void keyInitMappings(bool bForceDefaults);
uint32_t getNumMappings(void);
KEY_CODE getLastSubKey(void);
KEY_CODE getLastMetaKey(void);
KEY_MAPPING* getLastMapping(void);
void keyEnableProcessing(bool val);
void keyStatusAllInactive(void);
void keyAllMappingsActive(void);
void keySetMappingStatus(KEY_MAPPING* psMapping, bool state);
void processDebugMappings(bool val);
bool getDebugMappingStatus(void);
bool keyReAssignMappingName(const char* pName, KEY_CODE newMetaCode, KEY_CODE newSubCode);

bool keyReAssignMapping(KEY_CODE origMetaCode, KEY_CODE origSubCode, KEY_CODE newMetaCode, KEY_CODE newSubCode);
KEY_MAPPING* getKeyMapFromName(const char* pName);

KEY_CODE getQwertyKey(void);

uint32_t asciiKeyCodeToTable(KEY_CODE code);
uint32_t getMarkerX(KEY_CODE code);
uint32_t getMarkerY(KEY_CODE code);
int32_t getMarkerSpin(KEY_CODE code);

// for keymap editor.
using _keymapsave = void(*)(void);
extern _keymapsave keyMapSaveTable[];
extern KEY_MAPPING* keyMappings;

//remove this one below
void keyShowMappings(void);
