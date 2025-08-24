#pragma once

BOOL NETsetupModem(LPVOID* addr, char* Phoneno, UDWORD modemToUse);
BOOL NETsetupTCPIP(LPVOID* addr, const char* machine);
BOOL NETsetupIPX(LPVOID* addr);
BOOL NETsetupSerial(LPVOID* addr, DWORD ComPort, DWORD BaudRate, DWORD StopBits, DWORD Parity, DWORD FlowControl);
