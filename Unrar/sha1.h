#pragma once

#include <cstdint>

#define HW 5

using hash_context = struct
{
  uint32_t state[5];
  uint32_t count[2];
  unsigned char buffer[64];
};

void hash_initial(hash_context* c);
void hash_process(hash_context* c, unsigned char* data, unsigned len);
void hash_final(hash_context* c, uint32_t [HW]);
