#include "font.h"

#pragma comment(lib, "gdi32")
#pragma comment(lib, "dwrite")

void 
f_frame()
{
  arena_clear(f_state->frame_arena);
}

void
f_draw_string(String8 string, f32 start_x, f32 start_y)
{
  if(string.size == 0 || string.str == NULL)
  {
    return;
  }
  
  InstanceData *instance_data = (InstanceData*)arena_push(f_state->frame_arena, sizeof(InstanceData) * string.size);
  
  u32 active_atlas_id = 0;
  R_Handle active_texture;
  u32 batch_start_idx  = 0;
  u32 instance_count   = 0;
  f32 cursor_x         = start_x;
  u64 i                = 0;
  while(i < string.size)
  {
    char *ptr = string.str + i;
    u32 codepoint;
    u32 advance = f_utf8_decode(ptr, &codepoint);
    if(advance == 0)
    {
      advance += 1;
    }
    
    F_GlyphNode *node = f_insert_or_get_glyph(codepoint, NULL);
    if(instance_count > 0 && node->atlas_id != active_atlas_id)
    {
      u32 batch_size = instance_count - batch_start_idx;
      r_submit_batch(&instance_data[batch_start_idx], batch_size, active_texture);
      OutputDebugString("f_draw_string(): Flushing batch\n");
      // nb: start a new batch
      batch_start_idx = instance_count;
    }
    
    // TODO(nb): Better batching. We are currently storing
    // both the texture AND an atlas id
    active_texture = node->atlas_texture;
    active_atlas_id = node->atlas_id;
    
    F_GlyphMetrics glyph = node->glyph_metrics;
    f32 x = cursor_x + (f32)glyph.left_bearing;
    f32 y = start_y + (f32)glyph.top_bearing;
    u16 uv_w = glyph.u1 - glyph.u0;
    u16 uv_h = glyph.v1 - glyph.v0;
    
    instance_data[instance_count] = 
    (InstanceData)
    {
      {x, y},
      {(f32)glyph.width, (f32)glyph.height}, 
      {glyph.u0, glyph.v0, uv_w, uv_h},
      {0xffffffff}
    };
    
    
    instance_count++;
    cursor_x += (f32)glyph.advance;
    i += advance;
  }
  if(instance_count > batch_start_idx)
  {
    u32 batch_size = instance_count - batch_start_idx;
    r_submit_batch(&instance_data[batch_start_idx], batch_size, active_texture);
  }
  
}

// TODO(nb): CJK support
void 
f_init()
{
  AssertPow2(F_GLYPH_MAP_SIZE);
  Arena *arena = arena_alloc();
  f_state = (F_State*)arena_push(arena, sizeof(F_State));
  f_state->arena = arena;
  f_state->frame_arena = arena_alloc();
  // NOTE(nb): separate arena for the glyphs?
  f_state->glyph_map = (F_GlyphNode**)arena_push(arena, sizeof(F_GlyphNode*) * F_GLYPH_MAP_SIZE);
  
  //- nb: Create factory
  HRESULT hr = DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED,
                                   &IID_IDWriteFactory2,
                                   (IUnknown**)(&f_state->factory));
  if(FAILED(hr))
    __debugbreak();
  
  //- nb: make base rendering params
  IDWriteFactory_CreateRenderingParams(f_state->factory, &f_state->base_rendering_params);
  
  // TODO(nb): use these?
  f32 default_gamma = 1.5f;
  f32 default_contrast = 1.0f;
  
  //- nb: make sharp-hinted rendering params
  {
    f32 gamma = IDWriteRenderingParams_GetGamma(f_state->base_rendering_params);
    f32 enhanced_contrast = IDWriteRenderingParams_GetEnhancedContrast(f_state->base_rendering_params);
    IDWriteFactory2_CreateCustomRenderingParams2((IDWriteFactory2*)f_state->factory,
                                                 gamma,
                                                 enhanced_contrast,
                                                 enhanced_contrast,
                                                 0.0f,
                                                 DWRITE_PIXEL_GEOMETRY_FLAT,
                                                 DWRITE_RENDERING_MODE_GDI_NATURAL,
                                                 DWRITE_GRID_FIT_MODE_ENABLED,
                                                 (IDWriteRenderingParams2 **)&f_state->rendering_params_sharp_hinted);
  }
  
  //- nb: make sharp-unhinted rendering params
  {
    f32 gamma = IDWriteRenderingParams_GetGamma(f_state->base_rendering_params);
    f32 enhanced_contrast = IDWriteRenderingParams_GetEnhancedContrast(f_state->base_rendering_params);
    IDWriteFactory2_CreateCustomRenderingParams2((IDWriteFactory2*)f_state->factory,
                                                 gamma,
                                                 enhanced_contrast,
                                                 enhanced_contrast,
                                                 0.0f,
                                                 DWRITE_PIXEL_GEOMETRY_FLAT,
                                                 DWRITE_RENDERING_MODE_GDI_NATURAL,
                                                 DWRITE_GRID_FIT_MODE_DISABLED,
                                                 (IDWriteRenderingParams2 **)&f_state->rendering_params_sharp_unhinted);
  }
  
  //- nb: make smooth-hinted rendering params
  {
    f32 gamma = IDWriteRenderingParams_GetGamma(f_state->base_rendering_params);
    f32 enhanced_contrast = IDWriteRenderingParams_GetEnhancedContrast(f_state->base_rendering_params);
    IDWriteFactory2_CreateCustomRenderingParams2((IDWriteFactory2*)f_state->factory,
                                                 gamma,
                                                 enhanced_contrast,
                                                 enhanced_contrast,
                                                 0.0f,
                                                 DWRITE_PIXEL_GEOMETRY_FLAT,
                                                 DWRITE_RENDERING_MODE_NATURAL_SYMMETRIC,
                                                 DWRITE_GRID_FIT_MODE_ENABLED,
                                                 (IDWriteRenderingParams2 **)&f_state->rendering_params_smooth_hinted);
  }
  
  //- nb: make smooth-unhinted rendering params
  {
    f32 gamma = IDWriteRenderingParams_GetGamma(f_state->base_rendering_params);
    f32 enhanced_contrast = IDWriteRenderingParams_GetEnhancedContrast(f_state->base_rendering_params);
    IDWriteFactory2_CreateCustomRenderingParams2((IDWriteFactory2*)f_state->factory,
                                                 gamma,
                                                 enhanced_contrast,
                                                 enhanced_contrast,
                                                 0.0f,
                                                 DWRITE_PIXEL_GEOMETRY_FLAT,
                                                 DWRITE_RENDERING_MODE_NATURAL_SYMMETRIC,
                                                 DWRITE_GRID_FIT_MODE_DISABLED,
                                                 (IDWriteRenderingParams2 **)&f_state->rendering_params_smooth_unhinted);
  }
  
  
  //- nb: make gdi interop
  IDWriteFactory_GetGdiInterop(f_state->factory, &f_state->gdi_interop);;
  f_state->bitmap_render_target_dim = (iVec2){256, 256};
  IDWriteGdiInterop_CreateBitmapRenderTarget(f_state->gdi_interop,
                                             0,
                                             f_state->bitmap_render_target_dim.x,
                                             f_state->bitmap_render_target_dim.y,
                                             &f_state->bitmap_render_target);
  IDWriteBitmapRenderTarget_SetPixelsPerDip(f_state->bitmap_render_target, 1.0);
  
  
  //- nb: get font
  IDWriteFontCollection* system_collection = NULL;
  IDWriteFactory_GetSystemFontCollection(f_state->factory, &system_collection, FALSE);
  uint32_t index = 0;
  BOOL exists = FALSE;
  IDWriteFontCollection_FindFamilyName(system_collection, L"Segoe UI", &index, &exists);
  
  //- nb: font fallback
  if(!exists) 
  {
    OutputDebugString("f_init(): Using fallback font\n");
    index = 0; 
  }
  
  IDWriteFontFamily* family = NULL;
  IDWriteFontCollection_GetFontFamily(system_collection, index, &family);
  IDWriteFont* font = NULL;
  IDWriteFontFamily_GetFirstMatchingFont(family,
                                         DWRITE_FONT_WEIGHT_NORMAL, 
                                         DWRITE_FONT_STRETCH_NORMAL, 
                                         DWRITE_FONT_STYLE_NORMAL, 
                                         &font);
  
  //- nb: create font face
  IDWriteFontFace* font_face = NULL;
  IDWriteFont_CreateFontFace(font, &font_face);
  f_state->font_face = font_face;
  
  ////////////////////////////////
  IDWriteFont_Release(font);
  IDWriteFontFamily_Release(family);
  IDWriteFontCollection_Release(system_collection);
  f_atlas_alloc();
}

void
f_destroy()
{
  IDWriteFontFace_Release(f_state->font_face);
  IDWriteFactory_Release(f_state->factory);
  IDWriteRenderingParams_Release(f_state->base_rendering_params);
  IDWriteRenderingParams_Release(f_state->rendering_params_sharp_hinted);
  IDWriteRenderingParams_Release(f_state->rendering_params_sharp_unhinted);
  IDWriteRenderingParams_Release(f_state->rendering_params_smooth_hinted);
  IDWriteRenderingParams_Release(f_state->rendering_params_smooth_unhinted);
  IDWriteGdiInterop_Release(f_state->gdi_interop);
  IDWriteBitmapRenderTarget_Release(f_state->bitmap_render_target);
  ////////////////////////////////
  //- nb: Release atlas textures
  r_tex2d_release(f_state->ascii_atlas);
  while(f_state->atlas != NULL)
  {
    r_tex2d_release(f_state->atlas->texture);
    f_state->atlas = f_state->atlas->next;
    f_state->atlas_count--;
  }
  ////////////////////////////////
  arena_release(f_state->frame_arena);
  arena_release(f_state->arena);
}

internal F_Atlas*
f_atlas_alloc()
{
  OutputDebugString("f_atlas_alloc(): Atlas allocated\n");
  F_Atlas *atlas = (F_Atlas*)arena_push(f_state->arena, sizeof(F_Atlas));
  {
    atlas->next = NULL;
    atlas->texture = r_tex2d_alloc(F_ATLAS_SIZE, F_ATLAS_SIZE, NULL);
    atlas->cpu_buffer = (u8*)arena_push(f_state->arena, F_ATLAS_SIZE * F_ATLAS_SIZE * 4);
    atlas->shelf_x = 0;
    atlas->shelf_y = 0;
    atlas->shelf_h = 0;
  }
  
  // nb: if no atlas is active
  if(f_state->atlas_count == 0)
  {
    f_state->atlas = atlas;
  }else
  {
    
    // nb: append atlas to the end of the chain
    u32 idx;
    F_Atlas *tmp = f_state->atlas;
    while(tmp->next != NULL)
    {
      tmp = tmp->next;
    }
    tmp->next = atlas;
  }
  f_state->atlas_count++;
  return atlas;
}

// NOTE(nb): does this work for all 4 bytes?
internal u32
f_utf8_decode(const char *ptr, u32 *out_codepoint)
{
  u8 c = (u8)*ptr;
  if (c <= 0x7F) 
  {
    *out_codepoint = c;
    return 1;
  }
  else if ((c & 0xE0) == 0xC0) 
  {
    *out_codepoint = ((c & 0x1F) << 6) | ((u8)ptr[1] & 0x3F);
    return 2;
  }
  else if ((c & 0xF0) == 0xE0) 
  {
    *out_codepoint = ((c & 0x0F) << 12) | (((u8)ptr[1] & 0x3F) << 6) | ((u8)ptr[2] & 0x3F);
    return 3;
  }
  else if ((c & 0xF8) == 0xF0) 
  {
    *out_codepoint = ((c & 0x07) << 18) | (((u8)ptr[1] & 0x3F) << 12) | (((u8)ptr[2] & 0x3F) << 6) | ((u8)ptr[3] & 0x3F);
    return 4;
  }
  
  *out_codepoint = 0xFFFD; 
  return 1;
}

internal F_GlyphNode *
f_get_glyph(u32 codepoint)
{
  u32 bucket_idx = codepoint & (F_GLYPH_MAP_SIZE - 1);
  F_GlyphNode *node = f_state->glyph_map[bucket_idx];
  while(node != NULL)
  {
    if(node->codepoint == codepoint)
    {
      return node;
    }
    node = node->next;
  }
  return &f_glyph_node_nil;
}

internal F_GlyphNode *
f_insert_or_get_glyph(u32 codepoint, BOOL *inserted)
{
  u32 bucket_idx = codepoint & (F_GLYPH_MAP_SIZE - 1);
  F_GlyphNode **curr = &f_state->glyph_map[bucket_idx];
  
  // nb: if bucket is not empty, traverse it
  while (*curr != NULL)
  {
    if ((*curr)->codepoint == codepoint)
    {
      if (inserted) 
      {
        *inserted = FALSE;
      }
      return *curr;
    }
    curr = &(*curr)->next;
  }
  
  // nb: no hits, bake it and insert
  F_GlyphNode *node = (F_GlyphNode*)arena_push(f_state->arena, sizeof(F_GlyphNode));
  node->next = NULL;
  node->codepoint = codepoint;
  f_bake_glyph(node);
  *curr = node;
  if(inserted != NULL)
  {
    *inserted = TRUE;
  }
  return node;
}

// TODO(nb): multiple entries per codepoint, allows for different fonts etc.
internal void
f_bake_glyph(F_GlyphNode *node)
{
  
  // nb: get index
  u16 glyph_idx;
  IDWriteFontFace_GetGlyphIndices(f_state->font_face, &node->codepoint, 1, &glyph_idx);
  if(glyph_idx == 0)
  {
    OutputDebugString("f_bake_glyph(): Failed to get glyph index\n");
  }
  
  // nb:gGet metrics
  DWRITE_GLYPH_METRICS glyph_metrics;
  IDWriteFontFace_GetDesignGlyphMetrics(f_state->font_face, &glyph_idx, 1, &glyph_metrics, FALSE);
  
  DWRITE_FONT_METRICS font_metrics = {0};
  IDWriteFontFace_GetMetrics(f_state->font_face, &font_metrics);
  
  f32 scale   = F_FONT_SIZE / (float)font_metrics.designUnitsPerEm;
  f32 ascent  = font_metrics.ascent * scale;
  f32 descent = font_metrics.descent * scale;
  
  u32 padding = 2;
  f32 lsb     = (f32)glyph_metrics.leftSideBearing * scale;
  f32 tsb     = (f32)glyph_metrics.topSideBearing * scale;
  f32 bsb     = (f32)glyph_metrics.bottomSideBearing * scale;
  f32 advance = (f32)glyph_metrics.advanceWidth * scale;
  f32 glyph_w = (f32)(glyph_metrics.advanceWidth - 
                      glyph_metrics.leftSideBearing - 
                      glyph_metrics.rightSideBearing) * scale;
  f32 glyph_h = (f32)(font_metrics.ascent + font_metrics.descent) * scale - tsb - bsb;
  
  u32 padded_w = (u32)ceilf(glyph_w) + (padding * 2);
  u32 padded_h = (u32)ceilf(glyph_h) + (padding * 2);
  
  F_Atlas *atlas = f_state->atlas;
  // if there are more atlases, get the latest atlas
  // TODO(nb): make more flexible?
  while(atlas->next != NULL)
  {
    atlas = atlas->next;
  }
  // nb: shelf packing logic
  if(atlas->shelf_x + padded_w > F_ATLAS_SIZE)
  {
    atlas->shelf_x = 0;
    atlas->shelf_y += atlas->shelf_h;
    atlas->shelf_h = 0;
  }
  if(atlas->shelf_y + padded_h > F_ATLAS_SIZE)
  {
    atlas = f_atlas_alloc();
  }
  if(padded_h > atlas->shelf_h)
  {
    atlas->shelf_h = padded_h;
  }
  u32 current_x = atlas->shelf_x;
  u32 current_y = atlas->shelf_y;
  
  F_GlyphMetrics metrics = {0};
  {
    const f32 uv_size    = 1.0f / F_ATLAS_SIZE;
    metrics.left_bearing = roundf(lsb - padding);
    metrics.top_bearing  = roundf(tsb - padding);
    metrics.advance      = advance;
    metrics.width        = padded_w;
    metrics.height       = padded_h;
    
    // nb: we need to convert the floats to shorts
    float raw_uvs[4] = 
    {
      (float)current_x * uv_size,
      (float)current_y * uv_size,
      (float)(current_x + padded_w) * uv_size,
      (float)(current_y + padded_h) * uv_size
    };
    
    // nb: pass the address of the first sequential element (u0, v0, u1, v1) 
    r_pack_uv_rect_simd(raw_uvs, &metrics.u0);
  }
  
  {
    // TODO(nb): better atlas count system
    node->atlas_id = f_state->atlas_count - 1;
    node->atlas_texture = atlas->texture;
    node->glyph_metrics = metrics;
  }
  
  //- nb: draw
  HDC dc = IDWriteBitmapRenderTarget_GetMemoryDC(f_state->bitmap_render_target);
  //HBRUSH black_brush = CreateSolidBrush(RGB(0, 0, 0));
  HBRUSH black_brush = (HBRUSH)GetStockObject(BLACK_BRUSH);
  RECT fill_rect = {0, 0, (LONG)padded_w, (LONG)padded_h};
  FillRect(dc, &fill_rect, black_brush);
  
  DWRITE_GLYPH_RUN glyph_run = {0};
  glyph_run.fontFace         = f_state->font_face;
  glyph_run.fontEmSize       = F_FONT_SIZE;
  glyph_run.glyphCount       = 1;
  glyph_run.glyphIndices     = &glyph_idx;
  
  f32 draw_x = padding - lsb;
  f32 draw_y = padding + ascent - tsb;
  RECT rect = {0};
  IDWriteBitmapRenderTarget_DrawGlyphRun(f_state->bitmap_render_target,
                                         draw_x,
                                         draw_y,
                                         DWRITE_MEASURING_MODE_NATURAL,
                                         &glyph_run,
                                         f_state->rendering_params_smooth_hinted,
                                         0xFFFFFFFF,
                                         &rect);
  
  DIBSECTION dib = {0};
  HBITMAP bitmap = (HBITMAP)GetCurrentObject(dc, OBJ_BITMAP);
  GetObject(bitmap, sizeof(dib), &dib);
  u8 *src_pixels = (u8*)dib.dsBm.bmBits;
  u32 src_pitch  = dib.dsBm.bmWidthBytes;
  
  Temp temp = temp_begin(f_state->frame_arena);
  u8 *upload_buffer = (u8*)arena_push(temp.arena, padded_w * padded_h * 4);
  
  for(u32 y = 0; y < padded_h; y++)
  {
    for(u32 x = 0; x < padded_w; x++)
    {
      u8 *src_pixel = src_pixels + (y * src_pitch) + (x * 4);
      u8 intensity  = src_pixel[0];
      
      // nb: write to cpu buffer
      u32 atlas_id = ((current_y + y) * F_ATLAS_SIZE + (current_x + x)) * 4;
      atlas->cpu_buffer[atlas_id + 0] = 255;
      atlas->cpu_buffer[atlas_id + 1] = 255;
      atlas->cpu_buffer[atlas_id + 2] = 255;
      atlas->cpu_buffer[atlas_id + 3] = intensity;
      
      // nb: write to buffer for GPU upload
      u32 upload_idx = (y * padded_w + x) * 4;
      upload_buffer[upload_idx + 0] = 255;
      upload_buffer[upload_idx + 1] = 255;
      upload_buffer[upload_idx + 2] = 255;
      upload_buffer[upload_idx + 3] = intensity;
    }
  }
  
  r_tex2d_update_subregion(atlas->texture, 
                           current_x, current_y, 
                           padded_w, padded_h, 
                           upload_buffer);
  
  atlas->shelf_x += padded_w;
  
  //DeleteObject(black_brush);
  temp_end(temp);
}

internal void
f_bake_string(String8 string)
{
  u64 i = 0;
  while(i < string.size)
  {
    char *ptr = string.str + i;
    
    u32 codepoint;
    u32 advance = f_utf8_decode(ptr, &codepoint);
    
    // nb: if we get an invalid advance somehow, increment by 1 to avoid 
    // getting stuck
    if(advance == 0)
    {
      advance = 1; 
    }
    f_insert_or_get_glyph(codepoint, NULL);
    i += advance;
  }
}