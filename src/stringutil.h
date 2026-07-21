/* date = July 21st 2026 8:10 am */

#ifndef STRINGUTIL_H
#define STRINGUTIL_H

////////////////////////////////
//- nb: String8
typedef struct String8 String8;
struct String8
{
  char *str;
  u64  size;
};
#define str8_lit(str) (String8){str, sizeof(str) - 1}
#define String(str) str8_lit(str)

////////////////////////////////
//- nb: String16
typedef struct String16 String16;
struct String16
{
  u16 *str;
  u64 size;
};
#define str16_lit(str) (String16){str, sizeof(str) - 1}

////////////////////////////////
//- nb: String32
typedef struct String32 String32;
struct String32
{
  u32 *str;
  u64 size;
};
#define str32_lit(str) (String32){str, sizeof(str) - 1}

////////////////////////////////
//- nb: Decoding types
typedef struct UnicodeDecode UnicodeDecode;
struct UnicodeDecode
{
  u32 increment;
  u32 codepoint;
};


internal String32 str32_from_8(Arena *arena, String8 str8);
internal UnicodeDecode utf8_decode(u8 *ptr, u64 max_bytes);


#endif //STRINGUTIL_H
