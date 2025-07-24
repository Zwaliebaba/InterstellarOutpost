#ifndef _RAR_CRC_
#define _RAR_CRC_

extern unsigned int CRCTab[256];

unsigned int CRC(unsigned int StartCRC,void *Addr,unsigned int Size);

#endif
