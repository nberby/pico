/* date = July 20th 2026 8:00 am */

#ifndef VIEW_H
#define VIEW_H

////////////////////////////////
//~ nb: View
// The image list of the current folder, which images are loaded (current plus neighbors),
// the zoom/pan camera and animation playback. Loading itself happens in the loader.

#define VIEW_NEIGHBOR_COUNT  5                         // nb: loaded on each side of the current image
#define VIEW_KEEP_COUNT      (VIEW_NEIGHBOR_COUNT * 3) // nb: full images further away than this are unloaded

//- nb: zoom limits
#define VIEW_MAX_ZOOM              64.0f  // nb: one image pixel at most 64 screen pixels
#define VIEW_MIN_ZOOM_PX           32.0f  // nb: longest side never smaller than this, unless the image already is

// nb: an animated image, every frame is a fully composited canvas
typedef struct View_Anim View_Anim;
struct View_Anim
{
  R_Handle *frames;
  u32      *frame_end_ms; // nb: cumulative, frame i is shown until frame_end_ms[i]
  u32       frame_count;
  u32       total_ms;
};

////////////////////////////////
typedef struct View_Image View_Image;
struct View_Image
{
  String8           filename;
  R_Handle          texture; // nb: first frame for animations
  View_Anim         *anim;   // nb: NULL for still images. One heap block, freed with the textures
  Vec2              size;      // nb: real size in pixels, known from the thumbnail before the full load. 0 = unknown
  u64               file_size; // nb: bytes, queried lazily by the info panel, 0 = unknown
  b32               is_loaded;
  b32               is_processing; // so threads dont attempt to load the same image multiple times

  //- nb: thumbnail, kept for the lifetime of the folder. Requested by the strip.
  R_Handle          thumb;
  Vec2              thumb_size;
  b32               thumb_loaded;
  b32               thumb_processing;
};

typedef struct View_State View_State;
struct View_State
{
  Arena              *dir_arena;
  IWICImagingFactory *wic_factory; // nb: only used to load on the main thread without THREADING_ENABLED
  String8             current_dir;
  u32                 dir_serial;  // nb: bumped every time a folder is loaded

  //- nb: scene context
  View_Image         *images;
  u32                 image_count;
  u32                 image_idx;

  //- nb: display data
  f32                bottom_inset;   // nb: pixels at the bottom of the window covered by other UI
  Vec2               current_offset;
  Vec2               current_size;
  Vec2               target_offset;
  Vec2               target_size;
  b32                is_animating;
  u64                anim_start_qpc; // nb: when the current image started playing
  R_Handle           last_drawn_texture; // nb: what is on screen, see view_frame_due()
};

// TODO(nb): a cleanup function for when loading a different folder than the one the process spawned in

internal void view_init(Arena *arena);
internal void view_destroy(void);
internal void view_draw(void);
internal b32  view_animate(f64 dt); // nb: returns 1 while the view still needs redrawing
internal void view_reset_image(void);
internal b32  view_poll_results(void); // nb: applies everything the loader has finished, 1 if anything was
internal b32  view_image_is_ready(View_Image *img); // nb: full image on the GPU, not just the thumbnail
internal R_Handle view_current_texture(b32 *out_is_placeholder);
internal b32  view_frame_due(void);    // nb: the image on screen is outdated (next GIF frame, image finished loading)

internal void view_load_image(u32 idx);
internal void view_unload_image(u32 idx);
internal void view_release_image_textures(View_Image *img);

//- nb: animation playback
internal u32  view_anim_frame(View_Anim *anim, u32 *out_ms_until_next);
internal u32  view_ms_until_redraw(void); // nb: INFINITE if nothing is playing

//- nb: folders
internal void view_parse_argv(Arena *arena, String8 str);
internal void view_get_images_in_directory(Arena *arena, String8 path);
internal b32  view_get_idx_from_filename(String8 filename, u32 *idx);

// nb: sets the active image
internal void view_set_image(u32 idx);
internal b32  view_is_in_keep_window(u32 idx);
internal View_Image *view_get_current_image(void);

internal void view_image_next(void);
internal void view_image_previous(void);

// TODO(nb): better interface for these
internal void view_zoom(i16 delta, iVec2 anchor);
internal void view_pan(Vec2 delta, b32 animate); // nb: animate = 0 moves right away

internal u64  view_now_qpc(void);

global View_State *view_state = 0;

#endif //VIEW_H
