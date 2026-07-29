/* date = July 20th 2026 8:00 am */

#ifndef GALLERY_H
#define GALLERY_H

#include <wincodec.h>

typedef struct GAL_Image GAL_Image;
struct GAL_Image
{
  String8           filename;
  R_Handle          texture;
  Vec2              size;
  b32               is_loaded;
};

typedef struct GAL_State GAL_State;
struct GAL_State
{
  Arena              *arena;
  IWICImagingFactory *wic_factory;
  
  //- nb: Scene context
  //String8List        file_list;
  GAL_Image          *images;
  u32                image_count;
  u32                image_idx;
  
  Vec2               current_offset;
  Vec2               current_size;
  
  Vec2               target_offset;
  Vec2               target_size;
  
  b32                is_animating;
  ////////////////////////////////
};

// TODO(nb): a cleanup function for when loading a different folder than the one the process spawned in

internal void gal_init();
internal void gal_destroy();
internal void gal_draw();
internal void gal_animate();
internal void gal_reset();

internal void gal_load_image(u32 idx);
internal String8List gal_get_images_in_directory();

// TODO(nb): rework these two
internal GAL_Image gal_image_from_file(Arena *arena, String8 filename);
internal R_Handle gal_image_from_file_raw(Arena *arena, String8 filename);

// nb: sets the active image 
internal void gal_image_set(u32 idx);
internal iVec2 gal_image_get_size(GAL_Image *image);
internal GAL_Image *gal_get_current_image();
internal void gal_image_next();
internal void gal_image_previous();

// TODO(nb): better interface for these
internal void gal_zoom(i16 delta, iVec2 anchor);
internal void gal_pan(Vec2 vel);

global GAL_State *gal_state = 0;

#endif //GALLERY_H
