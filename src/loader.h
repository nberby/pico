/* date = October 17th 2026 */

#ifndef LOADER_H
#define LOADER_H

////////////////////////////////
//~ nb: Loader
// Worker threads that decode images in the background. The main thread pushes jobs
// (an index plus a filename) and pops results (GPU textures). The loader knows nothing
// about the view: what an index means and where results go is up to the caller.
//
// Results are tagged with the generation they were queued in. loader_new_generation()
// (on folder switch) makes everything queued or in flight stale: workers skip stale
// jobs, and loader_pop_result() frees stale results instead of returning them.

/*TODO(nb):
1. Overflow buffer: If the queue is full, add to a linked list.
-  After polling, read the list and add to the queue. This ensures
-  that even if the queue is small/full, image loading logic does not halt.
*/

#define THREADING_ENABLED     1
#if THREADING_ENABLED
#define LOADER_QUEUE_CAPACITY 128
#define LOADER_NUM_THREADS    4

typedef struct Loader_Job Loader_Job;
struct Loader_Job
{
  String8 filename;   // nb: not owned, copied by the worker under the queue lock
  u32     idx;
  u32     generation;
  u32     thumb_size; // nb: > 0 for thumbnails: decoded to fit this box, no mips, no animation
  b32     should_kill;
};

typedef struct Loader_Result Loader_Result;
struct Loader_Result
{
  // nb: either texture/view, or anim for animated GIFs. Both NULL if decoding failed.
  ID3D11Texture2D          *texture;
  ID3D11ShaderResourceView *view;
  Decode_AnimFrames        *anim;

  u32                       idx;
  u32                       generation;
  b32                       is_thumb;
  u32                       width;         // nb: of the texture
  u32                       height;
  u32                       source_width;  // nb: of the image in the file, differs from width for thumbnails
  u32                       source_height;
};

// nb: two rings sharing one lock and semaphore. Workers drain full images
// first, so thumbnails never delay the image the user is looking at.
typedef struct Loader_WorkQueue Loader_WorkQueue;
struct Loader_WorkQueue
{
  Loader_Job       items[LOADER_QUEUE_CAPACITY];
  Loader_Job       thumb_items[LOADER_QUEUE_CAPACITY];
  CRITICAL_SECTION critical_section;
  HANDLE           semaphore;
  u32              tail;
  u32              head;
  u32              thumb_tail;
  u32              thumb_head;
};

typedef struct Loader_ResultQueue Loader_ResultQueue;
struct Loader_ResultQueue
{
  Loader_Result    items[LOADER_QUEUE_CAPACITY];
  CRITICAL_SECTION critical_section;
  u32              head;
  u32              tail;
};

typedef struct Loader_State Loader_State;
struct Loader_State
{
  ID3D11Device3      *device;
  HANDLE              threads[LOADER_NUM_THREADS];
  Loader_WorkQueue    work_queue;
  Loader_ResultQueue  result_queue;
  u32                 generation;       // nb: written under the work queue lock
  HANDLE              result_event;     // nb: auto-reset, signaled whenever a result is pushed

  //- nb: main thread only
  u32                 jobs_in_flight;   // nb: pushed, result not popped yet
  u32                 thumbs_in_flight;
};

internal void loader_init(Arena *arena, ID3D11Device3 *device);
internal void loader_destroy(void);

internal b32  loader_push_image(u32 idx, String8 filename);
internal b32  loader_push_thumb(u32 idx, String8 filename, u32 thumb_size);
internal b32  loader_pop_result(Loader_Result *out); // nb: 0 when there are no (fresh) results left
internal void loader_new_generation(void);
internal b32  loader_is_busy(void);
internal HANDLE loader_wait_handle(void); // nb: for the main loop to sleep until a result arrives

internal DWORD WINAPI loader_thread_proc(LPVOID param);
internal b32  loader_push_job(Loader_Job job);
internal void loader_result_release(Loader_Result *result);

global Loader_State *loader_state = 0;

#endif //THREADING_ENABLED
#endif //LOADER_H
