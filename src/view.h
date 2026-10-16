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
*/

#include <wincodec.h>

#define VIEW_NEIGHBOR_COUNT  5
#define VIEW_KEEP_COUNT      VIEW_NEIGHBOR_COUNT * 3

//- nb: zoom limits
#define VIEW_MAX_ZOOM              64.0f  // nb: one image pixel at most 64 screen pixels
#define VIEW_MIN_ZOOM_PX           32.0f  // nb: longest side never smaller than this, unless the image already is

//- nb: thumbnail strip
#define VIEW_THUMB_SIZE            72  // nb: thumbnails are decoded to fit this, drawn 1:1
#define VIEW_THUMB_PAD             8
#define VIEW_THUMB_CELL            (VIEW_THUMB_SIZE + VIEW_THUMB_PAD)
#define VIEW_STRIP_HEIGHT          (VIEW_THUMB_SIZE + VIEW_THUMB_PAD * 2)
#define VIEW_MAX_THUMBS_IN_FLIGHT  8   // nb: keeps scrolling past thumbnails from flooding the queue

//- nb: animated GIFs
#define VIEW_GIF_MAX_BYTES         (256ull * 1024 * 1024) // nb: VRAM budget per GIF, later frames are dropped

// nb: an animated image, every frame is a fully composited canvas
typedef struct View_Anim View_Anim;
struct View_Anim
{
  R_Handle *frames;
  u32      *frame_end_ms; // nb: cumulative, frame i is shown until frame_end_ms[i]
  u32       frame_count;
  u32       total_ms;
};

#define THREADING_ENABLED          1
#if THREADING_ENABLED
#define VIEW_THREAD_QUEUE_CAPACITY 128
#define VIEW_NUM_THREADS           4

// nb: decoded GIF frames handed from a worker to the main thread. One heap
// allocation (the worker can't touch dir_arena), freed by the main thread.
typedef struct View_AnimFrames View_AnimFrames;
struct View_AnimFrames
{
  ID3D11Texture2D          **textures;
  ID3D11ShaderResourceView **views;
  u32                       *delays_ms;
  u32                        frame_count;
};


////////////////////////////////
//~ nb: Threading
typedef struct View_ThreadWorkItem View_ThreadWorkItem;
struct View_ThreadWorkItem
{
  String8 filename;
  u32     idx;
  u32     generation; // nb: dir_generation at push time, stale if it no longer matches
  b32     is_thumb;
  b32     should_kill;
};

typedef struct View_ThreadWorkResult View_ThreadWorkResult;
struct View_ThreadWorkResult
{
  ID3D11Texture2D          *texture;
  ID3D11ShaderResourceView *view;
  View_AnimFrames          *anim; // nb: set instead of texture/view for animated GIFs

  u32                      idx;
  u32                      generation;
  b32                      is_thumb;
  u32                      width;
  u32                      height;
};

// nb: two rings sharing one lock and semaphore. Workers drain full images
// first, so thumbnails never delay the image the user is looking at.
typedef struct View_ThreadWorkQueue View_ThreadWorkQueue;
struct View_ThreadWorkQueue
{
  View_ThreadWorkItem items[VIEW_THREAD_QUEUE_CAPACITY];
  View_ThreadWorkItem thumb_items[VIEW_THREAD_QUEUE_CAPACITY];
  CRITICAL_SECTION critical_section;
  HANDLE semaphore;
  //__declspec(align(64))
  u32 tail;
  //__declspec(align(64))
  u32 head;
  u32 thumb_tail;
  u32 thumb_head;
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
b32 view_push_work(View_ThreadWorkQueue *queue, u32 idx, String8 filename, b32 is_thumb, b32 should_kill);
void view_poll_result(View_ThreadResultQueue *queue);
internal View_AnimFrames *view_load_gif(Arena *arena, IWICImagingFactory *factory, ID3D11Device3 *device, String8 filename, u32 *out_width, u32 *out_height);
internal void view_anim_frames_free(View_AnimFrames *frames);
#endif //THREADING_ENABLED

////////////////////////////////
typedef struct View_Image View_Image;
struct View_Image
{
  String8           filename;
  R_Handle          texture; // nb: first frame for animations
  View_Anim         *anim;   // nb: NULL for still images
  Vec2              size;
  u64               file_size; // nb: bytes, queried lazily by the info panel, 0 = unknown
  b32               is_loaded;
  b32               is_processing; // so threads dont attempt to load the same image multiple times

  //- nb: thumbnail, kept for the lifetime of the folder
  R_Handle          thumb;
  Vec2              thumb_size;
  b32               thumb_loaded;
  b32               thumb_processing;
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
  u32                     dir_generation; // nb: bumped on folder switch, guarded by the work queue lock
  u32                     thumbs_in_flight;
#endif
  u32                     work_in_flight; // nb: pushed jobs whose results haven't been polled yet

  //- nb: display data
  Vec2               current_offset;
  Vec2               current_size;
  Vec2               target_offset;
  Vec2               target_size;
  b32                is_animating;
  u64                anim_start_qpc; // nb: when the current image started playing

  //- nb: thumbnail strip, horizontal scroll in pixels
  f32                strip_current_scroll;
  f32                strip_target_scroll;
  ////////////////////////////////
};

// TODO(nb): a cleanup function for when loading a different folder than theone the process spawned in

internal void view_init(Arena *arena);
internal void view_destroy();
internal void view_draw();
internal b32  view_animate();
internal void view_reset_image();
internal void view_reset_dir();

// nb: max_dim > 0 scales the image down to fit a max_dim x max_dim box while decoding
internal void *view_load_file(Arena *arena, IWICImagingFactory *factory, String8 filename, u32 max_dim, u32 *out_width, u32 *out_height);

internal void view_load_image(u32 idx);
internal void view_load_thumb(u32 idx);
internal void view_release_image_textures(View_Image *img);

//- nb: animation playback
internal u32  view_anim_frame(View_Anim *anim, u32 *out_ms_until_next);
internal u32  view_ms_until_redraw(); // nb: INFINITE if nothing is playing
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

//- nb: thumbnail strip
internal f32  view_strip_max_scroll();
internal void view_strip_draw();
internal b32  view_strip_contains(iVec2 pos);
internal void view_strip_scroll(i16 delta);
internal void view_strip_click(iVec2 pos);
internal void view_strip_center_on_current();

global View_State *view_state = 0;

#endif //VIEW_H
