/* date = July 23rd 2026 11:39 am */

#ifndef ARENAUTIL_H
#define ARENAUTIL_H

#define RESERVE_SIZE Megabytes(64)
#define COMMIT_SIZE  Kilobytes(64)
#define PAGE_SIZE 4096

typedef struct ArenaStats ArenaStats;
struct ArenaStats
{
  u64 used;
  u64 committed;
  u64 reserved;
  u32 blocks;
};

////////////////////////////////
//~ nb: Arena struct
typedef struct Arena Arena;
struct Arena
{
  // nb: for chaining
  Arena *prev;
  Arena *current;
  ////////////////////////////////
  
  // nb: block-specific info
  u64    base_pos; // 0 for root
  u64    reserved;
  u64    committed;
  u64    pos;
  
  // nb: constants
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
internal Arena *arena_alloc_reserve(u64 capacity);
internal void arena_release(Arena *arena);
internal void *arena_push(Arena *arena, u64 size);
internal void *arena_push_zero(Arena *arena, u64 size);
internal void arena_pop_to(Arena *arena, u64 pos);
internal void arena_clear(Arena *arena);
// nb: gives committed pages past the current position back to the OS. Popping and clearing
// keep them committed, so an arena otherwise holds on to its high-water mark.
internal void arena_decommit_unused(Arena *arena);

////////////////////////////////
//~ nb: Helper functions
internal ArenaStats arena_get_stats(Arena *arena);

////////////////////////////////
//~ nb: Temp functions
internal Temp temp_begin(Arena *arena);
internal void temp_end(Temp temp);

#endif //ARENAUTIL_H
