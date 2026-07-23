#include "arenautil.h"

////////////////////////////////
//~ nb: Arena functions
internal Arena *
arena_alloc()
{
  void *ptr = VirtualAlloc(0, RESERVE_SIZE, MEM_RESERVE, PAGE_READWRITE);
  VirtualAlloc(ptr, COMMIT_SIZE, MEM_COMMIT, PAGE_READWRITE);
  Arena *arena = (Arena*)ptr;
  {
    arena->pos          = AlignPow2(sizeof(Arena), 16);
    arena->base_pos     = 0;
    arena->reserved     = RESERVE_SIZE;
    arena->reserve_size = RESERVE_SIZE;
    arena->committed    = COMMIT_SIZE;
    arena->commit_size  = COMMIT_SIZE;
  }
  return arena;
}

internal void 
arena_release(Arena *arena)
{
  VirtualFree(arena, 0, MEM_RELEASE);
}

internal void *
arena_push(Arena *arena, u64 size)
{
  u64 pos_pre = AlignPow2(arena->pos, 16);
  u64 pos_pst = pos_pre + size;
  
  // TODO(nb): chain more arenas
  if(pos_pst > arena->reserved)
  {
    __debugbreak();
  }
  
  // nb: commit new pages
  if(arena->committed < pos_pst)
  {
    //__debugbreak();
    u64 cmt_pst_aligned = pos_pst + arena->commit_size - 1;
    cmt_pst_aligned -= cmt_pst_aligned % arena->commit_size;
    u64 cmt_pst_clamped = ClampTop(cmt_pst_aligned, arena->reserved);
    u64 cmt_size = cmt_pst_clamped - arena->committed;
    u8 *cmt_ptr = (u8 *)arena + arena->committed;
    VirtualAlloc(cmt_ptr, cmt_size, MEM_COMMIT, PAGE_READWRITE);
    arena->committed = cmt_pst_clamped;
  }
  
  // nb: return the start of the allocation, then update the cursor
  void *result = (u8*)arena + pos_pre;
  arena->pos = pos_pst;
  return result;
}

internal void *
arena_push_zero(Arena *arena, u64 size)
{
  void *result = arena_push(arena, size);
  ZeroMemory(result, size);
  return result;
}

internal void 
arena_pop_to(Arena *arena, u64 pos)
{
  u64 big_pos = ClampBot(AlignPow2(sizeof(Arena), 16), pos);
  u64 new_pos = big_pos - arena->base_pos;
  Assert(new_pos <= arena->pos);
  arena->pos = new_pos;
}

internal void 
arena_clear(Arena *arena)
{
  arena_pop_to(arena, 0);
}

////////////////////////////////
//~ nb: Temp functions
internal Temp 
temp_begin(Arena *arena)
{
  Temp temp = {0};
  temp.arena = arena;
  temp.pos = arena->pos;
  return temp;
}

internal void 
temp_end(Temp temp)
{
  arena_pop_to(temp.arena, temp.pos);
}
