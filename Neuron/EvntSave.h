#pragma once

// Save the state of the event system
extern BOOL eventSaveState(SDWORD version, uint8_t** ppBuffer, UDWORD* pFileSize);

// Load the state of the event system
extern BOOL eventLoadState(uint8_t* pBuffer, UDWORD fileSize, BOOL bHashed);
