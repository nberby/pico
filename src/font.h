/* date = July 9th 2026 11:05 am */

#ifndef FONT_H
#define FONT_H

#include <dwrite_3.h>

// nb: Constants
#define F_ATLAS_SIZE     512
#define F_GLYPH_MAP_SIZE 256
#define F_FONT_SIZE      24 * 96.0f / 72.0f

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
typedef struct F_GlyphNode F_GlyphNode;
struct F_GlyphNode
{
  // NOTE(nb): Need a system to bake the same codepoint in multiple locations
  // (think font size, weight, italics etc).
  F_GlyphNode       *next;
  F_GlyphMetrics    glyph_metrics;
  u32               codepoint;     //key
  
  R_Handle          atlas_texture;
  u32               atlas_idx;
};

typedef struct F_Atlas F_Atlas;
struct F_Atlas
{
  F_Atlas  *next;
  R_Handle texture;
  u8       *cpu_buffer;
  u32      shelf_x;
  u32      shelf_y;
  u32      shelf_h;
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
  
  ////////////////////////////////
  //- nb: Atlas
  // TODO(nb): create a system to chain atlas textures
  F_Atlas                   *atlas;
  u32                       atlas_count;  // current atlas count
  // TODO(nb): atlas_idx for when wiping glyphs
  R_Handle                  ascii_atlas;
  F_GlyphNode               *glyph_map;
};

void f_init();
void f_destroy();
void f_frame();

void f_draw_string(String8 string, f32 x, f32 y);

F_GlyphMetrics f_glyph_metrics[128];

global F_State *f_state = {};
global F_GlyphNode f_glyph_node_nil = {&f_glyph_node_nil};

internal F_Atlas *f_atlas_alloc();
internal u32 f_utf8_decode(const char *ptr, u32 *out_codepoint);
internal void f_bake_string(String8 string);
internal F_GlyphNode *f_bake_codepoint(u32 codepoint);
internal F_GlyphNode *f_get_glyph_node(u32 codepoint);
internal F_GlyphMetrics f_get_glyph_metrics(u32 codepoint);
#endif //FONT_H
