/* date = July 20th 2026 8:00 am */

#ifndef GALLERY_H
#define GALLERY_H

#include <wincodec.h>


//- nb: maintains information about the current directory
typedef struct GAL_Directory GAL_Directory;
struct GAL_Directory
{
  String8List file_list;
  R_Handle    *file_data;
  u32         cursor;
  
  Vec2        camera;
  Vec2        ratio;
};

typedef struct GAL_State GAL_State;
struct GAL_State
{
  Arena              *arena;
  IWICImagingFactory *wic_factory;
};

internal void gal_init();
internal void gal_destroy();
internal String8List gal_get_images_in_directory(Arena *arena);
internal R_Handle gal_load_image_from_file(Arena *arena, u16 *filename);

internal void gal_next_picture();
internal void gal_previous_picture();

global GAL_State *gal_state = 0;

#endif //GALLERY_H
