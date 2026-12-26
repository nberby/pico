#include "arenautil.h"

////////////////////////////////
//~ nb: Arena functions
internal Arena *
arena_alloc()
{
  return arena_alloc_reserve(RESERVE_SIZE);
}

internal Arena *
arena_alloc_reserve(u64 capacity)
{
  u64 reserve = RESERVE_SIZE;
  if(capacity > reserve)
  {
    reserve = capacity;
  }
  
  void *ptr = VirtualAlloc(0, reserve, MEM_RESERVE, PAGE_NOACCESS);
  VirtualAlloc(ptr, COMMIT_SIZE, MEM_COMMIT, PAGE_READWRITE);
  Arena *arena = ptr;
  {
    arena->prev         = 0;
    arena->current      = arena;
    arena->pos          = AlignPow2(sizeof(Arena), 16);
    arena->base_pos     = 0;
    arena->reserved     = reserve;
    arena->reserve_size = reserve;
    arena->committed    = COMMIT_SIZE;
    arena->commit_size  = COMMIT_SIZE;
  }
  return arena;
}

internal void 
arena_release(Arena *arena)
{
  if (!arena) 
  {
    return;
  }
  Arena *curr = arena->current;
  Arena *root = arena;
  while(curr)
  {
    Arena *prev = curr->prev;
    if(curr != root)
    {
      VirtualFree(curr, 0, MEM_RELEASE);
    }
    curr = prev;
  }
  
  VirtualFree(root, 0, MEM_RELEASE);
}

internal void *
arena_push(Arena *arena, u64 size)
{
  Arena *current = arena->current;
  u64 pos_pre = AlignPow2(current->pos, 16);
  u64 pos_pst = pos_pre + size;
  
  //- (nb): chain another block
  if(pos_pst > current->reserved)
  {
    u64 header_size = AlignPow2(sizeof(Arena), 16);
    u64 needed_size = size + header_size;
    
    Arena *new_block = arena_alloc_reserve(needed_size);
    
    new_block->prev = current;
    new_block->base_pos = current->base_pos + current->pos;
    
    current = new_block;
    arena->current = current;
    
    pos_pre = AlignPow2(current->pos, 16);
    pos_pst = pos_pre + size;
  }
  
  //- nb: commit new pages
  if(current->committed < pos_pst)
  {
    u64 cmt_pst_aligned = pos_pst + current->commit_size - 1;
    cmt_pst_aligned -= cmt_pst_aligned % current->commit_size;
    u64 cmt_pst_clamped = ClampTop(cmt_pst_aligned, current->reserved);
    u64 cmt_size = cmt_pst_clamped - current->committed;
    u8 *cmt_ptr = (u8 *)current + current->committed;
    VirtualAlloc(cmt_ptr, cmt_size, MEM_COMMIT, PAGE_READWRITE);
    current->committed = cmt_pst_clamped;
  }
  
  //- nb: return the start of the allocation, then update the cursor
  void *result = (u8*)current + pos_pre;
  current->pos = pos_pst;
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
  /*
  u64 new_pos = big_pos - arena->base_pos;
  Assert(new_pos <= arena->pos);
  arena->pos = new_pos;*/
  
  Arena *current = arena->current;
  // nb: free chained arenas
  for(Arena *prev = 0; current->base_pos >= big_pos; current = prev)
  {
    // TODO(nb): add to chained list to reuse arenas?
    prev = current->prev;
    VirtualFree(current, 0, MEM_RELEASE);
  }
  arena->current = current;
  u64 new_pos = big_pos - current->base_pos;
  Assert(new_pos <= current->pos);
  current->pos = new_pos;
}

internal void
arena_clear(Arena *arena)
{
  arena_pop_to(arena, 0);
}

internal void
arena_decommit_unused(Arena *arena)
{
  // nb: only the current block can have committed pages past its position, blocks before
  // it are full. Keep the page range the position is in, rounded up to commit_size.
  Arena *current = arena->current;
  u64 keep = AlignPow2(current->pos, current->commit_size);
  if(current->committed > keep)
  {
    VirtualFree((u8 *)current + keep, current->committed - keep, MEM_DECOMMIT);
    current->committed = keep;
  }
}

////////////////////////////////
//~ nb: Helper functions
internal ArenaStats
arena_get_stats(Arena *arena)
{
  ArenaStats stats = {0};
  if (arena)
  {
    for(Arena *curr = arena->current; curr; curr = curr->prev)
    {
      stats.used      += curr->pos;
      stats.committed += curr->committed;
      stats.reserved  += curr->reserved;
      stats.blocks    += 1;
    }
  }
  return stats;
}

////////////////////////////////
//~ nb: Temp functions
internal Temp 
temp_begin(Arena *arena)
{
  Temp temp = {0};
  temp.arena = arena;
  temp.pos = arena->current->base_pos + arena->current->pos;
  return temp;
}

internal void 
temp_end(Temp temp)
{
  arena_pop_to(temp.arena, temp.pos);
}