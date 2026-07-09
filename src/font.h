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
  
  IDWriteFontFace           *font_face;
  R_Handle                  atlas;
};

void f_init();
void f_destroy();

global F_State *f_state = {};
// TODO(nb): hash map of glyph metrics

#endif //FONT_H
