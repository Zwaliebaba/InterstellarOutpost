#pragma once

extern BOOL NETsetupModem(LPVOID* addr, char* Phoneno, UDWORD modemToUse);
extern BOOL NETsetupTCPIP(LPVOID* addr, char* machine);
extern BOOL NETsetupIPX(LPVOID* addr);
extern BOOL NETsetupSerial(LPVOID* addr, DWORD ComPort, DWORD BaudRate, DWORD StopBits, DWORD Parity, DWORD FlowControl);
