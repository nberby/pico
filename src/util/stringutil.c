#include "stringutil.h"

internal String8Node *
str8_list_push(Arena *arena, String8List *list, String8 string)
{
  String8Node *node = arena_push_zero(arena, sizeof(String8Node));
  node->string = string;
  if(list->first == NULL)
  {
    list->first = node;
    list->last = node;
  }
  else
  {
    list->last->next = node;
    list->last = node;
  }
  list->count++;
  list->total_size += string.size;
  return node;
}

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

internal String32
str32_from_8(Arena *arena, String8 str8)
{
  u32 *buffer = arena_push(arena, str8.size * sizeof(u32));
  u64 count = 0;
  
  u8 *ptr = (u8*)str8.str;
  u8 *opl = (u8*)str8.str + str8.size;
  while(ptr < opl)
  {
    UnicodeDecode decode = utf8_decode(ptr, (u64)(opl - ptr));
    buffer[count] = decode.codepoint;
    count += 1;
    ptr += decode.increment;
  }
  
  String32 result = {buffer, (u32)count};
  return result;
}

internal String16
str16_from_8(Arena *arena, String8 str8)
{
  String16 result = {0};
  if (str8.size == 0 || !str8.str)
  {
    return result;
  }
  
  u32 needed_chars = MultiByteToWideChar(CP_UTF8, 0, str8.str, (u32)str8.size, NULL, 0);
  if (needed_chars <= 0)
  {
    return result;
  }
  
  result.str = arena_push(arena, (needed_chars + 1) * sizeof(u16));
  result.size = needed_chars;
  
  MultiByteToWideChar(CP_UTF8, 0, str8.str, (u32)str8.size, result.str, needed_chars);
  result.str[needed_chars] = L'\0';
  
  return result;
}

internal String8
str8_from_16(Arena *arena, String16 str16)
{
  String8 result = {0};
  if(str16.size == 0 || !str16.str)
  {
    return result;
  }
  
  u32 needed_bytes = WideCharToMultiByte(CP_UTF8, 0, str16.str, (u32)str16.size, NULL, 0, NULL, NULL);
  if(needed_bytes <= 0)
  {
    return result;
  }
  
  result.str = arena_push(arena, needed_bytes + 1);
  result.size = (u64)needed_bytes;
  
  WideCharToMultiByte(CP_UTF8, 0, str16.str, (u32)str16.size, result.str, needed_bytes, NULL, NULL);
  result.str[needed_bytes] = '\0';
  
  return result;
}

internal b32
str8_match(String8 a, String8 b, b32 ignore_case)
{
  b32 result = 0;
  if(a.size == b.size)
  {
    if(ignore_case)
    {
      result = 1;
      for(u64 i = 0; i < a.size; i+=1)
      {
        u8 c1 = char_to_lower(a.str[i]);
        u8 c2 = char_to_lower(b.str[i]);
        if(c1 != c2)
        {
          result = 0;
          break;
        }
      }
    }
    else
    {
      result = (memcmp(a.str, b.str, b.size)) == 0;
    }
  }
  return result;
}

internal String8
str8_cpy(Arena *arena, String8 src)
{
  String8 result = {0};
  result.str = arena_push(arena,  src.size);
  result.size = src.size;
  CopyMemory(result.str, src.str, src.size);
  return result;
}

internal String8
str8_cat(Arena *arena, String8 a, String8 b)
{
  String8 result = {0};
  u64 size = a.size + b.size;
  result.size = size;
  result.str = arena_push(arena, size);
  CopyMemory(result.str, a.str, a.size);
  CopyMemory(result.str + a.size, b.str, b.size);
  return result;
}

internal String8
str8_strip_to_last_slash(String8 str)
{
  String8 result = str;
  
  // nb: strip trailing wildcard '*' (e.g. "C:/dir/*" -> "C:/dir/")
  if(result.size > 0 && result.str[result.size - 1] == '*')
  {
    result.size -= 1;
  }
  
  // nb: if it already ends with a slash, return it (e.g. "C:/dir/")
  if(result.size > 0 && (result.str[result.size - 1] == '/' || result.str[result.size - 1] == '\\'))
  {
    return result;
  }
  
  // nb: find the last slash to isolate the directory prefix
  u64 last_slash_index = result.size;
  for(u64 i = result.size; i > 0; i -= 1)
  {
    u8 c = result.str[i - 1];
    if(c == '/' || c == '\\')
    {
      last_slash_index = i - 1;
      break;
    }
  }
  
  if (last_slash_index < result.size)
  {
    // nb: slice including the slash (e.g. "C:/dir/file" -> "C:/dir/")
    result.size = last_slash_index + 1;
  }
  else
  {
    // nb: no slash found
    result.size = 0;
    result.str = 0;
  }
  
  return result;
}


internal b32 
str8_starts_with(String8 str, String8 prefix, b32 ignore_case)
{
  str.size = ClampTop(prefix.size, str.size);
  return str8_match(str, prefix, ignore_case);
}

internal b32 
str8_ends_with(String8 str, String8 suffix, b32 ignore_case)
{
  u64 offset = str.size;
  str.size = ClampTop(suffix.size, str.size);
  str.str = (str.str + offset) - suffix.size;
  return str8_match(str, suffix, ignore_case);
}

internal b32
char_is_upper(u8 c)
{
  return ('A' <= c && c <= 'Z');
}

internal b32
char_is_lower(u8 c)
{
  return ('a' <= c && c <= 'a');
}

internal b32
char_is_space(u8 c)
{
  return (c == ' ' || c == '\n' || c == '\t' || c == '\r' || c == '\f' || c == '\v');
}

internal u8
char_to_upper(u8 c)
{
  if(char_is_lower(c))
  {
    c += (u8)('A' - 'a');
  }
  return c;
}

internal u8
char_to_lower(u8 c)
{
  if(char_is_upper(c))
  {
    c += (u8)('a' - 'A');
  }
  return c;
}