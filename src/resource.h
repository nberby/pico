/* date = July 20th 2026 8:00 am */

#ifndef RESOURCE_H
#define RESOURCE_H

#include <wincodec.h>

typedef struct RES_State RES_State;
struct RES_State
{
  Arena              *arena;
  IWICImagingFactory *wic_factory;
};

internal void res_init();
internal void res_destroy();
internal String8List res_get_images_in_directory(Arena *arena);
internal R_Handle res_load_image_from_file(Arena *arena, u16 *filename);

global RES_State *res_state = 0;

#endif //RESOURCE_H
