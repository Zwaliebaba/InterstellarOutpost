#pragma once

// Save the state of the event system
bool eventSaveState(SDWORD version, uint8_t** ppBuffer, UDWORD* pFileSize);

// Load the state of the event system
bool eventLoadState(uint8_t* pBuffer, UDWORD fileSize, bool bHashed);
