#include "loader.h"

#if THREADING_ENABLED
global __declspec(thread) Arena *local_arena = 0;
global __declspec(thread) IWICImagingFactory *local_wic_factory = 0;

internal void
loader_init(Arena *arena, ID3D11Device3 *device)
{
  AssertPow2(LOADER_QUEUE_CAPACITY);

  loader_state = arena_push_zero(arena, sizeof(Loader_State));
  loader_state->device = device;

  InitializeCriticalSectionAndSpinCount(&loader_state->work_queue.critical_section,   4000);
  InitializeCriticalSectionAndSpinCount(&loader_state->result_queue.critical_section, 4000);

  // nb: counts items across both rings
  loader_state->work_queue.semaphore = CreateSemaphore(NULL, 0, LOADER_QUEUE_CAPACITY * 2, NULL);
  loader_state->result_event = CreateEvent(NULL, FALSE, FALSE, NULL); // nb: auto-reset

  for(u32 i = 0; i < LOADER_NUM_THREADS; i += 1)
  {
    loader_state->threads[i] = CreateThread(NULL, 0, loader_thread_proc, NULL, 0, NULL);
  }
}

internal void
loader_destroy(void)
{
  // nb: send a poison pill to all threads
  for(u32 i = 0; i < LOADER_NUM_THREADS; i += 1)
  {
    Loader_Job kill = {0};
    kill.should_kill = 1;
    loader_push_job(kill);
  }

  // nb: wait for threads and close them
  WaitForMultipleObjects(LOADER_NUM_THREADS, loader_state->threads, TRUE, INFINITE);
  for(u32 i = 0; i < LOADER_NUM_THREADS; i += 1)
  {
    CloseHandle(loader_state->threads[i]);
  }
  CloseHandle(loader_state->work_queue.semaphore);
  CloseHandle(loader_state->result_event);
  OutputDebugString("[Info] Killed all threads\n");

  // nb: free results nobody popped
  Loader_ResultQueue *queue = &loader_state->result_queue;
  while(queue->head != queue->tail)
  {
    loader_result_release(&queue->items[IndexMask(queue->head, LOADER_QUEUE_CAPACITY)]);
    queue->head += 1;
  }
  DeleteCriticalSection(&loader_state->work_queue.critical_section);
  DeleteCriticalSection(&loader_state->result_queue.critical_section);
}

internal void
loader_result_release(Loader_Result *result)
{
  SafeRelease(result->view);
  SafeRelease(result->texture);
  if(result->anim)
  {
    decode_anim_frames_free(result->anim);
    result->anim = NULL;
  }
}

internal DWORD WINAPI
loader_thread_proc(LPVOID param)
{
  UNREFERENCED_PARAMETER(param);

  //- nb: thread local memory setup
  if(!local_arena)
  {
    local_arena = arena_alloc_reserve(Megabytes(64));
  }
  if(!local_wic_factory)
  {
    HRESULT hr = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    hr = CoCreateInstance(&CLSID_WICImagingFactory2,
                          NULL,
                          CLSCTX_INPROC_SERVER,
                          &IID_IWICImagingFactory,
                          (void**)&local_wic_factory);
    if(FAILED(hr))
    {
      OutputDebugString("[Error][Thread] Failed to create thread local WIC factory]\n");
    }
  }

  //- nb: thread loop
  Loader_WorkQueue   *work_queue   = &loader_state->work_queue;
  Loader_ResultQueue *result_queue = &loader_state->result_queue;
  for(;;)
  {
    // TODO(nb): use thread local scratch pool instead?
    arena_clear(local_arena);

    // nb: take the next job if there is one. If not, this worker is going idle: give back the
    // memory its decodes committed (up to ~64MB for a 12MP image with mips) before sleeping.
    // While busy it stays committed, so back-to-back jobs don't fault the pages in again.
    if(WaitForSingleObject(work_queue->semaphore, 0) == WAIT_TIMEOUT)
    {
      arena_decommit_unused(local_arena);
      WaitForSingleObject(work_queue->semaphore, INFINITE);
    }

    //- nb: pop job
    Loader_Job job;
    String8 filename = {0};
    b32 is_stale = 0;
    EnterCriticalSection(&work_queue->critical_section);
    // nb: full images take priority over thumbnails
    if(work_queue->head != work_queue->tail)
    {
      job = work_queue->items[IndexMask(work_queue->head, LOADER_QUEUE_CAPACITY)];
      work_queue->head++;
    }
    else
    {
      job = work_queue->thumb_items[IndexMask(work_queue->thumb_head, LOADER_QUEUE_CAPACITY)];
      work_queue->thumb_head++;
    }
    // nb: the filename belongs to the caller, who may free it once the generation changes.
    // The generation is bumped under this lock, so copying here is safe as long as it isn't stale.
    is_stale = job.generation != loader_state->generation;
    if(!is_stale && !job.should_kill)
    {
      filename = str8_cpy(local_arena, job.filename);
    }
    LeaveCriticalSection(&work_queue->critical_section);

    // nb: kill thread
    if(job.should_kill != 0)
    {
      break;
    }

    // nb: generation changed since this was queued, skip it
    if(is_stale)
    {
      continue;
    }

    Loader_Result result = {0};
    result.idx        = job.idx;
    result.generation = job.generation;
    result.is_thumb   = job.thumb_size > 0;

    ////////////////////////////////
    //- nb: decode and upload
    ID3D11Device3 *device = loader_state->device;
    u32 width  = 0;
    u32 height = 0;
    u32 source_width  = 0;
    u32 source_height = 0;
    // nb: animated GIFs get all their frames, thumbnails and single-frame GIFs fall through
    if(!result.is_thumb && str8_ends_with(filename, String(".gif"), 1))
    {
      result.anim = decode_gif(local_arena, local_wic_factory, device, filename, &width, &height);
      source_width  = width;
      source_height = height;
    }
    if(!result.anim)
    {
      u8 *pixels = decode_image(local_arena, local_wic_factory, filename, job.thumb_size, &width, &height,
                                &source_width, &source_height);
      if(pixels && result.is_thumb)
      {
        // nb: thumbnails are always drawn 1:1, no mips needed
        r_create_gpu_texture(device, width, height, pixels, &result.texture, &result.view);
      }
      else if(pixels)
      {
        r_create_gpu_texture_mipped(device, local_arena, width, height, pixels, &result.texture, &result.view);
      }
    }
    result.width         = width;
    result.height        = height;
    result.source_width  = source_width;
    result.source_height = source_height;
    ////////////////////////////////

    //- nb: push to result queue
    EnterCriticalSection(&result_queue->critical_section);
    result_queue->items[IndexMask(result_queue->tail, LOADER_QUEUE_CAPACITY)] = result;
    result_queue->tail++;
    LeaveCriticalSection(&result_queue->critical_section);
    SetEvent(loader_state->result_event); // nb: wake the main thread
  }

  SafeRelease(local_wic_factory);
  arena_release(local_arena);
  CoUninitialize();
  return 0;
}

internal b32
loader_push_job(Loader_Job job)
{
  Loader_WorkQueue *queue = &loader_state->work_queue;
  b32 is_thumb = job.thumb_size > 0;

  EnterCriticalSection(&queue->critical_section);
  u32 *tail = is_thumb ? &queue->thumb_tail : &queue->tail;
  u32 *head = is_thumb ? &queue->thumb_head : &queue->head;
  Loader_Job *items = is_thumb ? queue->thumb_items : queue->items;

  // nb: return 0 if the queue is full
  if((*tail - *head) >= LOADER_QUEUE_CAPACITY)
  {
    LeaveCriticalSection(&queue->critical_section);
    return 0;
  }

  job.generation = loader_state->generation;
  items[IndexMask(*tail, LOADER_QUEUE_CAPACITY)] = job;
  *tail += 1;
  LeaveCriticalSection(&queue->critical_section);
  ReleaseSemaphore(queue->semaphore, 1, NULL);
  return 1;
}

internal b32
loader_push_image(u32 idx, String8 filename)
{
  Loader_Job job = {0};
  job.filename = filename;
  job.idx      = idx;
  b32 pushed = loader_push_job(job);
  if(pushed)
  {
    loader_state->jobs_in_flight += 1;
  }
  return pushed;
}

internal b32
loader_push_thumb(u32 idx, String8 filename, u32 thumb_size)
{
  Assert(thumb_size > 0);
  Loader_Job job = {0};
  job.filename   = filename;
  job.idx        = idx;
  job.thumb_size = thumb_size;
  b32 pushed = loader_push_job(job);
  if(pushed)
  {
    loader_state->jobs_in_flight   += 1;
    loader_state->thumbs_in_flight += 1;
  }
  return pushed;
}

internal b32
loader_pop_result(Loader_Result *out)
{
  Loader_ResultQueue *queue = &loader_state->result_queue;
  b32 found = 0;

  EnterCriticalSection(&queue->critical_section);
  while(!found && queue->head != queue->tail)
  {
    Loader_Result res = queue->items[IndexMask(queue->head, LOADER_QUEUE_CAPACITY)];
    queue->head += 1;

    // nb: queued before the last generation change, its idx means nothing anymore
    if(res.generation != loader_state->generation)
    {
      loader_result_release(&res);
      continue;
    }

    loader_state->jobs_in_flight -= 1;
    if(res.is_thumb)
    {
      loader_state->thumbs_in_flight -= 1;
    }
    *out  = res;
    found = 1;
  }
  LeaveCriticalSection(&queue->critical_section);
  return found;
}

internal void
loader_new_generation(void)
{
  // nb: under the work queue lock, see loader_thread_proc()
  EnterCriticalSection(&loader_state->work_queue.critical_section);
  loader_state->generation += 1;
  LeaveCriticalSection(&loader_state->work_queue.critical_section);

  // nb: old jobs are now stale and are dropped without being counted down
  loader_state->jobs_in_flight   = 0;
  loader_state->thumbs_in_flight = 0;
}

internal b32
loader_is_busy(void)
{
  return loader_state->jobs_in_flight > 0;
}

internal HANDLE
loader_wait_handle(void)
{
  return loader_state->result_event;
}
#endif //THREADING_ENABLED
