/* date = July 21st 2026 8:10 am */

#ifndef STRINGUTIL_H
#define STRINGUTIL_H

////////////////////////////////
//~ nb: String8
typedef struct String8 String8;
struct String8
{
  char *str;
  u64  size;
};
#define str8_lit(str) (String8){str, sizeof(str) - 1}
#define String(str) str8_lit(str)

typedef struct String8Node String8Node;
struct String8Node
{
  String8Node *next;
  String8 string;
};

typedef struct String8List String8List;
struct String8List
{
  String8Node *first;
  String8Node *last;
  u64 count;
  u64 total_size;
};

////////////////////////////////
//~ nb: String16
typedef struct String16 String16;
struct String16
{
  u16 *str;
  u64 size;
};

////////////////////////////////
//~ nb: String32
typedef struct String32 String32;
struct String32
{
  u32 *str;
  u64 size;
};

////////////////////////////////
//~ nb: Decoding types
typedef struct UnicodeDecode UnicodeDecode;
struct UnicodeDecode
{
  u32 increment;
  u32 codepoint;
};

////////////////////////////////
//~ nb: List functions
internal String8Node *str8_list_push(Arena *arena, String8List *list, String8 string);

////////////////////////////////
//~ nb: UTF8 decoding functions
internal UnicodeDecode utf8_decode(u8 *ptr, u64 max_bytes);

////////////////////////////////
//~ nb: String conversion functions
internal String32 str32_from_8(Arena *arena, String8 str8);
internal String16 str16_from_8(Arena *arena, String8 str8);
internal String8 str8_from_16(Arena *arena, String16 str16);

////////////////////////////////
//~ nb: String filtering functions
internal b32 str8_starts_with(String8 str, String8 prefix, b32 ignore_case);
internal b32 str8_ends_with(String8 str, String8 suffix, b32 ignore_case);
internal b32 str8_contains(String8 str, String8 substring, b32 ignore_case);

internal b32 str8_match(String8 a, String8 b, b32 ignore_case);

internal String8 str8_cpy(Arena *arena, String8 src);
internal String8 str8_cat(Arena *arena, String8 a, String8 b);
internal String8 str8_strip_to_last_slash(String8 str);

////////////////////////////////
//~ nb: Character functions
internal b32 char_is_upper(u8 c); 
internal b32 char_is_lower(u8 c); 
internal b32 char_is_space(u8 c);
internal u8 char_to_upper(u8 c);
internal u8 char_to_lower(u8 c);

#endif //STRINGUTIL_H
