#pragma once

extern FILE* audp_in;

extern void IncludeFile(char szFileName[]);

BOOL ParseFile(char szFileName[]);

extern void parserSetInputBuffer(UBYTE* pBuffer, UDWORD size);
extern BOOL ParseResourceFile(UBYTE* pData, UDWORD fileSize);
extern BOOL ParsingBuffer(void);
extern void parseGetErrorData(int* pLine, char** ppText);
