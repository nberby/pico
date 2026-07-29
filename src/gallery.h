/* date = July 20th 2026 8:00 am */

#ifndef GALLERY_H
#define GALLERY_H

/*
TODO(nb): 
1. Need a variable like neightbor_depth to know how many neighbors to load at a time.
-  When this is done, I need to populate a list of neighbors to be sent off to separate
-  threads. ID3D11Device is thread-safe (NOT DeviceContext!!!).
2. Need an eviction sytsem for images that no longer need to be loaded. Maybe this should
-  should be slightly more lenient than the neighbor_depth used for loading? Let's say
-  I load the 3 closest pictures to the current cursor, but only start evicting images
-  that are further than 5 from the cursor? Something like that.
3. Read from argv, find the picture index in the current directory and display that first.
-  If we we this, pico can finally be uesd as a normal image viewer. 
*/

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
  
  //- nb: scene context
  //String8List        file_list;
  GAL_Image          *images;
  u32                image_count;
  u32                image_idx;
  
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
