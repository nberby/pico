/* date = July 23rd 2026 11:39 am */

#ifndef ARENAUTIL_H
#define ARENAUTIL_H

////////////////////////////////
//~ nb: Arena struct
typedef struct Arena Arena;
struct Arena
{
  void   *base_ptr;
  u64    reserved;
  u64    committed;
  u64    pos;
  
  u64    base_pos;
  u64    reserve_size;
  u64    commit_size;
};

////////////////////////////////
//~ nb: Temp struct
typedef struct Temp Temp;
struct Temp
{
  Arena *arena;
  u64 pos;
};

/////////////////////////////////
//~ nb: Arena functions
internal Arena *arena_alloc();
internal void arena_release(Arena *arena);
internal void *arena_push(Arena *arena, u64 size);
internal void *arena_push_zero(Arena *arena, u64 size);
internal void arena_pop_to(Arena *arena, u64 pos);
internal void arena_clear(Arena *arena);

////////////////////////////////
//~ nb: Temp functions
internal Temp temp_begin(Arena *arena);
internal void temp_end(Temp temp);

#endif //ARENAUTIL_H
