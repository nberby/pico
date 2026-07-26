/* date = July 20th 2026 8:00 am */

#ifndef GALLERY_H
#define GALLERY_H

#include <wincodec.h>


typedef enum GAL_Extension GAL_Extension;
enum GAL_Extension
{
  GAL_JPG,
  GAL_JPEG,
  GAL_PNG,
  GAL_BMP,
  GAL_GIF,
  GAL_TIFF,
  GAL_ICO
};

typedef struct GAL_AnimationInfo GAL_AnimationInfo;
struct GAL_AnimationInfo
{
  u32 frame;
  u32 frame_count;
  u32 fps;
};

typedef struct GAL_Image GAL_Image;
struct GAL_Image
{
  GAL_Image         *next;
  GAL_Image         *previous;
  
  //- nb: GIF
  GAL_AnimationInfo animation_info;
  
  String8           filename;
  b32               is_loaded;
  R_Handle          handle;
};

typedef struct GAL_State GAL_State;
struct GAL_State
{
  Arena              *arena;
  IWICImagingFactory *wic_factory;
  
  //- nb: Scene context
  String8List        file_list;
  GAL_Image          *current_image;
  u32                cursor;
  
  Vec2               current_offset;
  Vec2               target_offset;
  f32                scale;
  
  iVec2              original_size;
  Vec2               current_size;
  Vec2               target_size;
  //Vec2               scaled_size;
  
  b32                is_animating;
  ////////////////////////////////
};

internal void gal_init();
internal void gal_destroy();
internal void gal_draw();
internal void gal_animate();
internal void gal_reset();

internal String8List gal_get_images_in_directory(Arena *arena);

internal GAL_Image *gal_image_from_file(Arena *arena, String8 filename);
internal R_Handle gal_image_from_file_raw(Arena *arena, String8 filename);


// nb: sets the active image 
internal void gal_image_set(GAL_Image *image);
internal iVec2 gal_image_get_size(GAL_Image *image);
internal void gal_image_next();
internal void gal_image_previous();

internal void gal_zoom(i16 delta, iVec2 anchor);

global GAL_State *gal_state = 0;

#endif //GALLERY_H
