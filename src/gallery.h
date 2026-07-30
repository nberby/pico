/* date = July 20th 2026 8:00 am */

#ifndef GALLERY_H
#define GALLERY_H

/*
TODO(nb): 
1. If a thread is still busy when you shut down, program will hang. Figure out why.

2. Need an eviction sytsem for images that no longer need to be loaded. Maybe this should
-  should be slightly more lenient than the neighbor_depth used for loading? Let's say
-  I load the 3 closest pictures to the current cursor, but only start evicting images
-  that are further than 5 from the cursor? Something like that.

3. Read from argv, find the picture index in the current directory and display that first.
-  If we we this, pico can finally be uesd as a normal image viewer. 

4. Load thumbnails in the background
*/

#include <wincodec.h>

#define GAL_NEIGHBOR_COUNT 4

#define THREADING_ENABLED 1
#if THREADING_ENABLED
#define GAL_THREAD_QUEUE_CAPACITY 256
#define GAL_NUM_THREADS 4


////////////////////////////////
//~ nb: Threading
typedef struct GAL_ThreadWorkItem GAL_ThreadWorkItem;
struct GAL_ThreadWorkItem
{
  u32     idx;
  b32     should_kill;
  String8 filename;
};

typedef struct GAL_ThreadWorkResult GAL_ThreadWorkResult;
struct GAL_ThreadWorkResult
{
  u32                      idx;
  
  u32                      width;
  u32                      height;
  ID3D11Texture2D          *texture;
  ID3D11ShaderResourceView *view;
};

typedef struct GAL_ThreadWorkQueue GAL_ThreadWorkQueue;
struct GAL_ThreadWorkQueue
{
  GAL_ThreadWorkItem items[GAL_THREAD_QUEUE_CAPACITY];
  CRITICAL_SECTION critical_section;
  HANDLE semaphore;
  //__declspec(align(64)) 
  u32 tail;
  //__declspec(align(64)) 
  u32 head;
};

typedef struct GAL_ThreadResultQueue GAL_ThreadResultQueue;
struct GAL_ThreadResultQueue
{
  GAL_ThreadWorkResult items[GAL_THREAD_QUEUE_CAPACITY];
  CRITICAL_SECTION critical_section;
  //__declspec(align(64)) 
  u32 head;
  //__declspec(align(64)) 
  u32 tail;
};

typedef struct GAL_ThreadContext GAL_ThreadContext;
struct GAL_ThreadContext
{
  GAL_ThreadWorkQueue   *work_queue;
  GAL_ThreadResultQueue *result_queue;
  ID3D11Device3         *device;
};

void gal_init_threads();
void gal_destroy_threads();
DWORD WINAPI gal_thread_proc(LPVOID *param);
void gal_push_work(GAL_ThreadWorkQueue *queue, u32 idx, String8 filename, b32 should_kill);
void gal_poll_result(GAL_ThreadResultQueue *queue);
#endif

////////////////////////////////
typedef struct GAL_Image GAL_Image;
struct GAL_Image
{
  String8           filename;
  R_Handle          texture;
  Vec2              size;
  b32               is_loaded;
  b32               is_processing; // so threads dont attempt to load the same image multiple times
};

typedef struct GAL_State GAL_State;
struct GAL_State
{
  Arena              *arena;
  IWICImagingFactory *wic_factory;
  
  //- nb: scene context
  //String8List        file_list;
  GAL_Image          *images;
  u32                image_count;
  u32                image_idx;
  
#if THREADING_ENABLED
  //- nb: threading
  GAL_ThreadContext     *thread_context;
  GAL_ThreadWorkQueue   thread_work_queue;
  GAL_ThreadResultQueue thread_result_queue;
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

internal void gal_init();
internal void gal_destroy();
internal void gal_draw();
internal void gal_animate();
internal void gal_reset();

internal void *gal_wic_load(Arena *arena, IWICImagingFactory *factory, String8 filename, u32 *out_width, u32 *out_height);
internal R_Handle gal_image_from_file_raw(Arena *arena, String8 filename);

internal void gal_load_image(u32 idx);
internal void gal_get_images_in_directory();
// nb: sets the active image 
internal void gal_set_image(u32 idx);
internal iVec2 gal_get_image_size(GAL_Image *image);
internal GAL_Image *gal_get_current_image();

internal void gal_image_next();
internal void gal_image_previous();

// TODO(nb): better interface for these
internal void gal_zoom(i16 delta, iVec2 anchor);
internal void gal_pan(Vec2 vel);

global GAL_State *gal_state = 0;

#endif //GALLERY_H
