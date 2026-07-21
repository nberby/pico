/* date = July 20th 2026 8:00 am */

#ifndef LOADER_H
#define LOADER_H

#include <wincodec.h>

typedef struct L_State L_State;
struct L_State
{
  Arena              *arena;
  IWICImagingFactory *wic_factory;
};

internal void l_init();
internal void l_destroy();
internal R_Handle l_load_image_from_file(String16 filename);

global L_State *l_state = 0;

internal void l_create_wic();

#endif //LOADER_H
