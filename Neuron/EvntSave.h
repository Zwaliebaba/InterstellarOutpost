#pragma once

// Save the state of the event system
bool eventSaveState(int32_t version, uint8_t** ppBuffer, uint32_t* pFileSize);

// Load the state of the event system
bool eventLoadState(uint8_t* pBuffer, uint32_t fileSize, bool bHashed);
