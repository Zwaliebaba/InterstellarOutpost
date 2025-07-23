#include "crc.h"

unsigned int CRCTab[256];

void InitCRC()
{
  for (int I=0;I<256;I++)
  {
    unsigned int C=I;
    for (int J=0;J<8;J++)
      C=(C & 1) ? (C>>1)^0xEDB88320L : (C>>1);
    CRCTab[I]=C;
  }
}


unsigned int CRC(unsigned int StartCRC,void *Addr,unsigned int Size)
{
  if (CRCTab[1]==0)
    InitCRC();
  unsigned char *Data=(unsigned char *)Addr;

  for (int I=0;I<Size;I++)
    StartCRC=CRCTab[(unsigned char)(StartCRC^Data[I])]^(StartCRC>>8);
  return(StartCRC);
}
