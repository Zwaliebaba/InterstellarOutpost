#include "pch.h"
#include "netplay.h"

#define			ENCRYPTSTRENGTH 16		// 32=ample, 16=sufficient, 8=maybe ok, good dispersion after 6.
#define			NIBBLELENGTH	8		// bytes done per encrypt step.

// make a hash value from an exe name.
uint32_t NEThashFile(char* pFileName)
{
  uint32_t c;
  char fileName[255];

  uint8_t inBuff[2048];		// must be multiple of 4 bytes.

  strcpy(fileName, pFileName);

  uint32_t hashval = 0;

  DebugTrace("NEThashFile: Hashing File\n");

  // open the file.
  FILE* pFileHandle = fopen(fileName, "rb");									// check file exists
  if (pFileHandle == nullptr)
  {
    DebugTrace("NEThashFile: Failed\n");
    return 0;															// failed
  }

  // multibyte/buff version
  while (fread(&inBuff, sizeof(inBuff), 1, pFileHandle) == 1)				// get number of droids in force	
    for (c = 0; c < 2048; c += 4)
    {
      uint32_t* val = (uint32_t*)&inBuff[c];
      hashval = hashval ^ *val;
    }

#if 0 // 1 byte version
	// xor the file with it's self.
	while((c=getc(pFileHandle))!=EOF)
	{
		hashval = hashval ^ c;
	}
	fclose(pFileHandle);
#endif

  DebugTrace("NEThashFile: Hash Complete :   *****  {}  ***** is todays magic number.\n", hashval);
  //	DBERROR(("%d",hashval));

  return hashval;
}

// return a hash from a data buffer.

uint32_t NEThashBuffer(const uint8_t* pData, uint32_t size)
{
  uint32_t hashval = 0;
  uint32_t pt = 0;

  while (pt < size)
  {
    uint32_t* val = (uint32_t*)(pData + pt);
    hashval = hashval ^ *val;
    pt += 4;
  }

  return hashval;
}

// return a ubyte hash from a UDWORD value.
uint8_t NEThashVal(uint32_t value) { return (value ^ 13416564) % 246; }

// set the key for the encrypter.
bool NETsetKey(uint32_t c1, uint32_t c2, uint32_t c3, uint32_t c4)
{
  if (c1)
    NetPlay.cryptKey[0] = c1;
  if (c2)
    NetPlay.cryptKey[1] = c2;
  if (c3)
    NetPlay.cryptKey[2] = c3;
  if (c4)
    NetPlay.cryptKey[3] = c4;
  return true;
}

// encrypt a byte sequence of nibblelength 
static bool mangle(long* v, long* w)
{
  unsigned long y = v[0], z = v[1], sum = 0, delta = 0x9E3779B9, n = ENCRYPTSTRENGTH;
  while (n-- > 0)
  {
    sum += delta;
    y += (z << 4) + NetPlay.cryptKey[0] ^ z + sum ^ (z >> 5) + NetPlay.cryptKey[1];
    z += (y << 4) + NetPlay.cryptKey[2] ^ y + sum ^ (y >> 5) + NetPlay.cryptKey[3];
  }
  w[0] = y;
  w[1] = z;
  return true;
}

// decrypt a byte sequence of nibblelength 
static bool unmangle(long* v, long* w)
{
  unsigned long y = v[0], z = v[1], delta = 0x9E3779B9, n = ENCRYPTSTRENGTH;

  unsigned long sum = delta * n;/* (generally sum =delta*n )*/
  while (n-- > 0)
  {
    z -= (y << 4) + NetPlay.cryptKey[2] ^ y + sum ^ (y >> 5) + NetPlay.cryptKey[3];
    y -= (z << 4) + NetPlay.cryptKey[0] ^ z + sum ^ (z >> 5) + NetPlay.cryptKey[1];
    sum -= delta;
  }
  w[0] = y;
  w[1] = z;
  return true;
}

// encrypt a netplay packet

NETMSG* NETmanglePacket(NETMSG* msg)
{
  NETMSG result;
  uint32_t pos = 0;

#if 0
	return msg;
#endif

  if (msg->size > MaxMsgSize - NIBBLELENGTH)
  {
    Fatal("NETmanglePacket: can't encrypt huge packets. returning unencrypted packet");
    return msg;
  }

  msg->paddedBytes = 0;
  while (msg->size % NIBBLELENGTH != 0)	//need to pad out msg.
  {
    msg->body[msg->size] = 0;
    msg->size++;
    msg->paddedBytes++;
  }

  result.type = msg->type + ENCRYPTFLAG;
  result.size = msg->size;
  result.paddedBytes = msg->paddedBytes;

  while (msg->size)
  {
    mangle((long*)&msg->body[pos], (long*)&result.body[pos]);
    pos += NIBBLELENGTH;
    msg->size -= NIBBLELENGTH;
  }

  memcpy(msg, &result, sizeof(NETMSG));
  return msg;
}

// decrypt a netplay packet
// messages SHOULD be 8byte multiples, not required tho. will return padded out..

void NETunmanglePacket(NETMSG* msg)
{
  NETMSG result;
  uint32_t pos = 0;

  if (msg->size % NIBBLELENGTH != 0)
  {
    Fatal("NETunmanglePacket: Incoming msg wrong length");
    NETlogEntry("NETunmanglePacket failure", msg->type, msg->size);
    return;
  }

  result.type = msg->type - ENCRYPTFLAG;
  result.size = 0;
  result.paddedBytes = msg->paddedBytes;

  while (msg->size)
  {
    unmangle((LONG*)&msg->body[pos], (long*)&result.body[pos]);
    pos += NIBBLELENGTH;
    msg->size -= NIBBLELENGTH;
    result.size += NIBBLELENGTH;
  }
  result.size -= msg->paddedBytes;

  memcpy(msg, &result, sizeof(NETMSG));
}

// encrypt any datastream.
bool NETmangleData(long* input, long* result, uint32_t dataSize)
{
  long offset = 0;

  if (dataSize % 8 != 0)		//if message not multiple of 8 bytes,
  {
    Fatal("NETmangleData: msg not a multiple of 8 bytes");
    return false;
  }

  //  /4's are long form. since nibblelength is in char form
  while (offset != static_cast<long>(dataSize / 4))
  {
    mangle((input + offset), (result + offset));
    offset += NIBBLELENGTH / 4;
  }
  return true;
}

// decrypt any datastream.
bool NETunmangleData(long* input, long* result, uint32_t dataSize)
{
  memset(result, 0, dataSize);
  long offset = 0;

  if (dataSize % 8 != 0)		//if message not multiple of 8 bytes,
  {
    Fatal("NETunmangleData: msg not a multiple of 8 bytes");
    return false;
  }

  //  /4's are long form. since nibblelength is in char form
  while (offset != static_cast<long>(dataSize / 4))
  {
    unmangle((input + offset), (result + offset));
    offset += NIBBLELENGTH / 4;
  }
  return true;
}
