#include "stringutil.h"

internal UnicodeDecode
utf8_decode(u8 *ptr, u64 max_bytes)
{
  UnicodeDecode decode = {0};
  u8 increment = 0;
  u8 c = ptr[0];
  if (c <= 0x7F) 
  {
    decode.codepoint = c;
    increment = 1;
  }
  
  // nb check max_bytes before accessing ptr[1]
  else if ((c & 0xE0) == 0xC0 && max_bytes >= 2) 
  {
    decode.codepoint = ((c & 0x1F) << 6) | (ptr[1] & 0x3F);
    increment = 2;
  }
  
  // ...ptr[2]
  else if ((c & 0xF0) == 0xE0 && max_bytes >= 3) 
  {
    decode.codepoint = ((c & 0x0F) << 12) | ((ptr[1] & 0x3F) << 6) | ((ptr[2] & 0x3F));
    increment = 3;
  }
  
  // ...ptr[3]
  else if ((c & 0xF8) == 0xF0 && max_bytes >= 4) 
  {
    decode.codepoint = ((c & 0x07) << 18) | ((ptr[1] & 0x3F) << 12) | ((ptr[2] & 0x3F) << 6) | ((ptr[3] & 0x3F));
    increment = 4;
  }
  else
  {
    decode.codepoint = 0xFFFD; 
    increment = 1;
  }
  decode.increment = increment;
  return decode;
}
