/* date = July 20th 2026 8:00 am */

#ifndef VIEW_H
#define VIEW_H

/*TODO(nb):
1. Need an eviction system for images that no longer need to be loaded. Maybe this should
-  should be slightly more lenient than the neighbor_depth used for loading? Let's say
-  I load the 3 closest pictures to the current cursor, but only start evicting images
-  that are further than 3*2 from the cursor? Something like that.

2. Overflow buffer: If the queue is full, add to a linked list.
-  After polling, read the list and add to the queue. This ensures
 -  that even if the queue is small/full, iamge loading logic does not halt.

3. Read from argv, find the picture index in the current directory and display that first.
-  If we we this, pico can finally be uesd as a normal image viewer. 

4. Load thumbnails in the background
*/

#include <wincodec.h>

#define VIEW_NEIGHBOR_COUNT  5
#define VIEW_KEEP_COUNT      VIEW_NEIGHBOR_COUNT * 3

#define THREADING_ENABLED          1
#if THREADING_ENABLED
#define VIEW_THREAD_QUEUE_CAPACITY 128
#define VIEW_NUM_THREADS           4


////////////////////////////////
//~ nb: Threading
typedef struct View_ThreadWorkItem View_ThreadWorkItem;
struct View_ThreadWorkItem
{
  String8 filename;
  u32     idx;
  b32     should_kill;
};

typedef struct View_ThreadWorkResult View_ThreadWorkResult;
struct View_ThreadWorkResult
{
  ID3D11Texture2D          *texture;
  ID3D11ShaderResourceView *view;
  
  u32                      idx;
  u32                      width;
  u32                      height;
};

typedef struct View_ThreadWorkQueue View_ThreadWorkQueue;
struct View_ThreadWorkQueue
{
  View_ThreadWorkItem items[VIEW_THREAD_QUEUE_CAPACITY];
  CRITICAL_SECTION critical_section;
  HANDLE semaphore;
  //__declspec(align(64)) 
  u32 tail;
  //__declspec(align(64)) 
  u32 head;
};

typedef struct View_ThreadResultQueue View_ThreadResultQueue;
struct View_ThreadResultQueue
{
  View_ThreadWorkResult items[VIEW_THREAD_QUEUE_CAPACITY];
  CRITICAL_SECTION critical_section;
  HANDLE event; // nb: signaled when a result is pushed, wakes the main thread
  //__declspec(align(64)) 
  u32 head;
  //__declspec(align(64)) 
  u32 tail;
};

typedef struct View_ThreadContext View_ThreadContext;
struct View_ThreadContext
{
  View_ThreadWorkQueue   *work_queue;
  View_ThreadResultQueue *result_queue;
  ID3D11Device3         *device;
};

void view_init_threads();
void view_destroy_threads();
DWORD WINAPI view_thread_proc(LPVOID *param);
b32 view_push_work(View_ThreadWorkQueue *queue, u32 idx, String8 filename, b32 should_kill);
void view_poll_result(View_ThreadResultQueue *queue);
#endif //THREADING_ENABLED

////////////////////////////////
typedef struct View_Image View_Image;
struct View_Image
{
  String8           filename;
  R_Handle          texture;
  Vec2              size;
  b32               is_loaded;
  b32               is_processing; // so threads dont attempt to load the same image multiple times
};

typedef struct View_State View_State;
struct View_State
{
  Arena              *dir_arena;
  IWICImagingFactory *wic_factory;
  String8             current_dir;
  
  //- nb: scene context
  //String8List        file_list;
  View_Image         *images;
  u32                 image_count;
  u32                 image_idx;
  
#if THREADING_ENABLED
  //- nb: threading
  View_ThreadContext     *thread_context;
  View_ThreadWorkQueue    thread_work_queue;
  View_ThreadResultQueue  thread_result_queue;
#endif
  
  //- nb: display data
  Vec2               current_offset;
  Vec2               current_size;
  Vec2               target_offset;
  Vec2               target_size;
  b32                is_animating;
  ////////////////////////////////
};

// TODO(nb): a cleanup function for when loading a different folder than theone the process spawned in

internal void view_init(Arena *arena);
internal void view_destroy();
internal void view_draw();
internal b32  view_animate();
internal void view_reset_image();
internal void view_reset_dir();

internal void *view_load_file(Arena *arena, IWICImagingFactory *factory, String8 filename, u32 *out_width, u32 *out_height);

internal void view_load_image(u32 idx);
internal void view_unload_image(u32 idx);
internal String8 view_strip_to_directory(String8 str);
internal void view_parse_argv(Arena *arena, String8 str);
internal void view_get_images_in_directory(Arena *arena, String8 path);
internal b32  view_get_idx_from_filename(String8 filename, u32 *idx);

// nb: sets the active image 
internal void view_set_image(u32 idx);
internal iVec2 view_get_image_size(View_Image *image);
internal View_Image *view_get_current_image();

internal void view_image_next();
internal void view_image_previous();

// TODO(nb): better interface for these
internal void view_zoom(i16 delta, iVec2 anchor);
internal void view_pan(Vec2 vel);

global View_State *view_state = 0;

#endif //VIEW_H
