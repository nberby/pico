/* date = July 9th 2026 11:05 am */

#ifndef FONT_H
#define FONT_H

#include <dwrite_3.h>

typedef struct F_GlyphMetrics F_GlyphMetrics;
struct F_GlyphMetrics
{
  f32 u0, v0, u1, v1; // uv
  u32 width;
  u32 height;
  s32 left_bearing;
  s32 top_bearing;
  s32 offset_x;
  s32 offset_y;
  s32 advance;
};

typedef struct F_FontFace F_FontFace;
struct F_FontFace
{
  
};

typedef struct F_State F_State;
struct F_State
{
  Arena                     *arena;
  Arena                     *frame_arena;
  IDWriteFactory            *factory;
  IDWriteRenderingParams    *base_rendering_params;
  IDWriteGdiInterop         *gdi_interop;
  XMINT2                    bitmap_render_target_dim;
  IDWriteBitmapRenderTarget *bitmap_render_target;
  
  // TODO(nb): create a system to allow for more than one font face
  IDWriteFontFace           *font_face;
  // TODO(nb): create a system to chain atlas textures
  R_Handle                  atlas;
  R_Handle                  ascii_atlas;
};

void f_init();
void f_destroy();
void f_frame();

F_GlyphMetrics f_glyph_metrics[128];

global F_State *f_state = {};
// TODO(nb): hash map of glyph metrics

#endif //FONT_H
