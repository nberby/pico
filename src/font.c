#include "font.h"

#include "vendor/xxhash/xxhash.c"

#pragma comment(lib, "gdi32")
#pragma comment(lib, "dwrite")

local_persist u64 counter = 0;

internal void 
f_frame()
{
  arena_clear(f_state->frame_arena);
  counter = 0;
}


internal void
f_draw_string(F_FontInstance *instance, String8 string, f32 start_x, f32 start_y, u32 color)
{
  if(!instance)
  {
    instance = f_state->fallback_font_instance;
  }
  
  if(string.size == 0 || string.str == NULL)
  {
    return;
  }
  
  R_QuadInstance *instance_data = arena_push(f_state->frame_arena, sizeof(R_QuadInstance) * string.size);
  
  u32 active_atlas_id = 0;
  R_Handle active_texture = {0};
  u32 batch_start_idx  = 0;
  u32 instance_count   = 0;
  f32 cursor_x         = start_x;
  
  Temp temp = scratch_begin();
  String32 str32 = str32_from_8(temp.arena, string);
  
  while(instance_count < str32.size)
  {
    F_GlyphNode *node = f_get_or_insert_glyph(instance, str32.str[instance_count], NULL);
    if(instance_count > 0 && node->atlas_id != active_atlas_id)
    {
      u32 batch_size = instance_count - batch_start_idx;
      r_submit_batch(&instance_data[batch_start_idx], batch_size, active_texture);
      OutputDebugString("[Info] f_draw_string(): Flushing batch\n");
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
    (R_QuadInstance)
    {
      {x, y},
      {(f32)glyph.width, (f32)glyph.height}, 
      {glyph.u0, glyph.v0, uv_w, uv_h},
      {color}
    };
    instance_count++;
    cursor_x += (f32)glyph.advance;
  }
  if(instance_count > batch_start_idx)
  {
    u32 batch_size = instance_count - batch_start_idx;
    counter += instance_count;
    r_submit_batch(&instance_data[batch_start_idx], batch_size, active_texture);
  }
  
  scratch_end(temp);
}

internal void
f_draw_string_fallback(String8 string, f32 x, f32 y, u32 color)
{
  f_draw_string(f_state->fallback_font_instance, string, x, y, color);
}

// TODO(nb): CJK support
internal void 
f_init()
{
  AssertPow2(F_GLYPH_MAP_SIZE);
  AssertPow2(F_FONT_FACE_MAP_SIZE);
  AssertPow2(F_FONT_INSTANCE_MAP_SIZE);
  
  Arena *arena = arena_alloc();
  f_state = arena_push(arena, sizeof(F_State));
  f_state->arena = arena;
  f_state->frame_arena = arena_alloc();
  
  f_state->font_face_map     = arena_push(arena, sizeof(F_FontFaceNode*)     * F_FONT_FACE_MAP_SIZE);
  f_state->font_instance_map = arena_push(arena, sizeof(F_FontInstanceNode*) * F_FONT_INSTANCE_MAP_SIZE);
  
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
  f_state->bitmap_render_target_dim = (iVec2){2056, 256};
  IDWriteGdiInterop_CreateBitmapRenderTarget(f_state->gdi_interop,
                                             0,
                                             f_state->bitmap_render_target_dim.x,
                                             f_state->bitmap_render_target_dim.y,
                                             &f_state->bitmap_render_target);
  IDWriteBitmapRenderTarget_SetPixelsPerDip(f_state->bitmap_render_target, 1.0);
  
  
  //- nb: get system collection
  IDWriteFontCollection *system_collection = NULL;
  IDWriteFactory_GetSystemFontCollection(f_state->factory, &system_collection, FALSE);
  f_state->system_collection = system_collection;
  
  f_state->fallback_font_face = f_get_or_load_font_face(String("Segoe UI"), DWRITE_FONT_WEIGHT_REGULAR, DWRITE_FONT_STYLE_NORMAL);
  f_state->fallback_font_instance = f_get_or_load_font_instance(f_state->fallback_font_face, 16);
  Assert(f_state->fallback_font_face);
  Assert(f_state->fallback_font_instance);
  ////////////////////////////////
  f_atlas_alloc();
}

internal void
f_destroy()
{
  
  // TODO(nb): 
  for(F_FontFace *face = f_state->first_font_face_to_free; face != NULL; face = face->next_to_free)
  {
    if(face->dwrite_font_face)
    {
      OutputDebugString("[Info] Freeing font face: ");
      OutputDebugString(face->family_name.str);
      OutputDebugString("\n");
      IDWriteFontFace_Release(face->dwrite_font_face);
      face->dwrite_font_face = NULL;
    }
  }
  
  
  IDWriteFactory_Release(f_state->factory);
  IDWriteFontCollection_Release(f_state->system_collection);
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
  OutputDebugString("[Info] f_atlas_alloc(): Atlas allocated\n");
  
  F_Atlas *atlas = arena_push(f_state->arena, sizeof(F_Atlas));
  {
    atlas->next = NULL;
    atlas->texture = r_tex2d_alloc(f_state->arena, F_ATLAS_SIZE, F_ATLAS_SIZE, 0);
    atlas->cpu_buffer = arena_push(f_state->arena, F_ATLAS_SIZE * F_ATLAS_SIZE * 4);
    atlas->shelf_x = 0;
    atlas->shelf_y = 0;
    atlas->shelf_h = 0;
  }
  
  // nb: if no atlas is active
  if(f_state->atlas_count == 0)
  {
    f_state->atlas = atlas;
    
    // NOTE(nb): This needs to be a 3x3 because of linear sampling.
    // Alternatively, render UI using a point sampler. 
    // nb: reserve top left for a 3x3 grid of white pixels
    const u8 initial_texture[] = {
      0xff, 0xff, 0xff, 0xff,   0xff, 0xff, 0xff, 0xff,   0xff, 0xff, 0xff, 0xff,
      0xff, 0xff, 0xff, 0xff,   0xff, 0xff, 0xff, 0xff,   0xff, 0xff, 0xff, 0xff,
      0xff, 0xff, 0xff, 0xff,   0xff, 0xff, 0xff, 0xff,   0xff, 0xff, 0xff, 0xff
    };
    r_tex2d_update_subregion(f_state->atlas->texture, 0, 0, 3, 3, initial_texture);
    f_state->atlas->shelf_x += 3;
    //f_state->atlas->shelf_y += 3;
  }else
  {
    
    // nb: append atlas to the end of the chain
    //u32 idx;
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

internal F_GlyphNode *
f_get_or_insert_glyph(F_FontInstance *instance, u32 codepoint, BOOL *inserted)
{
  u32 bucket_idx = IndexMask(codepoint, F_GLYPH_MAP_SIZE);
  F_GlyphNode **curr = &instance->glyph_map[bucket_idx];
  
  // nb: if bucket is not empty, traverse it
  while(*curr != NULL)
  {
    if((*curr)->codepoint == codepoint)
    {
      if(inserted) 
      {
        *inserted = FALSE;
      }
      return *curr;
    }
    curr = &(*curr)->next;
  }
  
  // nb: no hits, rasterize it and insert
  F_GlyphNode *node = arena_push(f_state->arena, sizeof(F_GlyphNode));
  node->next = NULL;
  node->codepoint = codepoint;
  f_raster_glyph(instance, node);
  *curr = node;
  if(inserted != NULL)
  {
    *inserted = TRUE;
  }
  return node;
}

// TODO(nb): multiple entries per codepoint, allows for different fonts etc.
internal void
f_raster_glyph(F_FontInstance *instance, F_GlyphNode *node)
{
  IDWriteFontFace *font_face = NULL;
  if(!instance)
  {
    font_face = f_state->fallback_font_face->dwrite_font_face;
  }
  else
  {
    font_face = instance->font_face->dwrite_font_face;
  }
  
  f32 font_size = (f32)(instance->size * 96.0f / 72.0f);
  
  // nb: get index
  u16 glyph_idx;
  IDWriteFontFace_GetGlyphIndices(font_face, &node->codepoint, 1, &glyph_idx);
  if(glyph_idx == 0)
  {
    OutputDebugString("[Warning] f_raster_glyph(): Failed to get glyph index\n");
  }
  
  // nb:gGet metrics
  DWRITE_GLYPH_METRICS glyph_metrics;
  IDWriteFontFace_GetGdiCompatibleGlyphMetrics(font_face, 
                                               font_size, 
                                               1.0f, 
                                               0, 
                                               1, 
                                               &glyph_idx, 
                                               1, 
                                               &glyph_metrics, 
                                               0);
  DWRITE_FONT_METRICS font_metrics = {0};
  IDWriteFontFace_GetMetrics(font_face, &font_metrics);
  
  f32 scale   = font_size / (f32)font_metrics.designUnitsPerEm;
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
    metrics.left_bearing = (i32)roundf(lsb - padding);
    metrics.top_bearing  = (i32)roundf(tsb - padding);
    metrics.advance      = (i32)advance;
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
  {
    glyph_run.fontFace         = font_face;
    glyph_run.fontEmSize       = font_size;
    glyph_run.glyphCount       = 1;
    glyph_run.glyphIndices     = &glyph_idx;
  }
  f32 draw_x = roundf(padding - lsb);
  f32 draw_y = roundf(padding + ascent - tsb);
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
  
  Temp temp = temp_begin(f_state->arena);
  u8 *upload_buffer = arena_push(temp.arena, padded_w * padded_h * 4);
  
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
f_raster_glyphs(F_FontInstance *instance, String8 string)
{
  Temp temp = scratch_begin();
  String32 str32 = str32_from_8(temp.arena, string);
  u64 i = 0;
  while(i < str32.size)
  {
    f_get_or_insert_glyph(instance, str32.str[i], NULL);
    i++;
  }
  scratch_end(temp);
}

internal F_FontInstance *
f_get_or_load_font_instance(F_FontFace *face, u32 size)
{
  //- nb: get the font instance hash
  struct 
  { 
    F_FontFace *face; 
    u32 size; 
  } key_data = { face, size };
  u64 font_instance_hash = XXH3_64bits(&key_data, sizeof(key_data));
  
  //- nb: find the font instance in cache
  u32 bucket_idx = IndexMask(font_instance_hash, F_FONT_INSTANCE_MAP_SIZE);
  F_FontInstanceNode **curr = &f_state->font_instance_map[bucket_idx];
  while(*curr != NULL)
  {
    // nb: check collision
    if ((*curr)->key == font_instance_hash  &&
        (*curr)->font_instance.font_face == face &&
        (*curr)->font_instance.size == size)
    {
      // NOTE(nb): cache hit!!!
      return &(*curr)->font_instance;
    }
    // NOTE(nb): cache miss!!!
    curr = &(*curr)->next;
  }
  
  //- nb: no hits, load font
  F_FontInstanceNode *node = arena_push(f_state->arena, sizeof(F_FontInstanceNode));
  {
    node->key = font_instance_hash;
    node->font_instance.font_face = face;
    node->font_instance.size      = size;
    // nb: allocate buckets for the glyphs
    node->font_instance.glyph_map = arena_push(f_state->arena, sizeof(F_GlyphNode*) * F_GLYPH_MAP_SIZE);
  }
  
  *curr = node;
  return &node->font_instance;
}

internal F_FontFace *
f_get_or_load_font_face(String8 family_name, u32 weight, u32 style)
{
  //- nb: get font face hash
  XXH64_state_t hash_state;
  XXH64_reset(&hash_state, 0);
  XXH64_update(&hash_state, family_name.str, family_name.size);
  XXH64_update(&hash_state, &weight, sizeof(weight));
  XXH64_update(&hash_state, &style, sizeof(style));
  u64 font_face_hash = XXH64_digest(&hash_state);
  
  //- nb: find font face in cache
  u32 bucket_idx = IndexMask(font_face_hash, F_FONT_FACE_MAP_SIZE);
  F_FontFaceNode **curr = &f_state->font_face_map[bucket_idx];
  while(*curr != NULL)
  {
    if((*curr)->key == font_face_hash)
    {
      // nb: check collision
      if((*curr)->font_face.weight == weight &&
         (*curr)->font_face.style == style &&
         str8_match((*curr)->font_face.family_name, family_name, 0))
      {
        // NOTE(nb): cache hit!!!
        return &(*curr)->font_face;
      }
      // NOTE(nb): cache miss!!!
    }
    curr = &(*curr)->next;
  }
  
  //- nb: no hits, load font
  Temp temp = temp_begin(f_state->arena);
  String16 family_name16 = str16_from_8(temp.arena, family_name);
  u32 index = 0;
  b32 exists = FALSE;
  IDWriteFontCollection_FindFamilyName(f_state->system_collection, family_name16.str, &index, &exists);
  
  // nb: font fallback
  if(!exists) 
  {
    OutputDebugString("[Warning] f_init(): Using fallback font\n");
    // NOTE(nb): Right now, I hardcode a fallback font in f_init(). If _that_
    // font doesn't exist, I'm in trouble. I should ideally fall back to
    // index 0 here, and load that font properly. To do this, I need to 
    // get the font family info from the font at index 0 and load that font face.
    return f_state->fallback_font_face;
  }
  IDWriteFontFamily* family = NULL;
  IDWriteFontCollection_GetFontFamily(f_state->system_collection, index, &family);
  IDWriteFont* font = NULL;
  IDWriteFontFamily_GetFirstMatchingFont(family,
                                         weight, 
                                         DWRITE_FONT_STRETCH_NORMAL, 
                                         style, 
                                         &font);
  
  //- nb: create font face
  IDWriteFontFace *dwrite_font_face = NULL;
  IDWriteFont_CreateFontFace(font, &dwrite_font_face);
  
  // nb: cleanup
  temp_end(temp);
  IDWriteFont_Release(font);
  IDWriteFontFamily_Release(family);
  ////////////////////////////////
  
  // NOTE(nb): We need to copy the family name to permanent storage
  String8 family_name_copy = {0};
  {
    family_name_copy.str = arena_push(f_state->arena, family_name.size + 1);
    family_name_copy.size = family_name.size;
    CopyMemory(family_name_copy.str, family_name.str, family_name.size + 1);
  };
  
  //- nb: insert new font face node into cache
  F_FontFaceNode *node = arena_push(f_state->arena, sizeof(F_FontFaceNode));
  {
    node->font_face.family_name = family_name_copy;
    node->font_face.dwrite_font_face = dwrite_font_face;
    node->font_face.index = index;
    node->font_face.style = style;
    node->font_face.weight = weight;
    node->font_face.index = index;
    
    node->key = font_face_hash;
    node->next = NULL;
  }
  *curr = node;
  
  node->font_face.next_to_free = f_state->first_font_face_to_free;
  f_state->first_font_face_to_free = &node->font_face; 
  
  return &node->font_face;
}

// NOTE(nb): unused for now
#if 0
internal R_Handle
f_raster_string(String8 string)
{
  R_Handle result = {0};
  if(string.size == 0) 
  {
    return result;
  }
  
  Temp temp = temp_begin(f_state->frame_arena);
  String32 str32 = str32_from_8(temp.arena, string);
  
  u16 *glyph_indices = arena_push(temp.arena, str32.size * sizeof(u16));
  IDWriteFontFace_GetGlyphIndices(f_state->font_face, str32.str, (u32)str32.size, glyph_indices);
  
  DWRITE_FONT_METRICS font_metrics = {0};
  IDWriteFontFace_GetMetrics(f_state->font_face, &font_metrics);
  
  f32 scale   = F_FONT_SIZE / (float)font_metrics.designUnitsPerEm;
  f32 ascent  = font_metrics.ascent * scale;
  f32 descent = font_metrics.descent * scale;
  
  DWRITE_GLYPH_METRICS *glyph_metrics = arena_push(temp.arena, 
                                                   str32.size * sizeof(DWRITE_GLYPH_METRICS));
  IDWriteFontFace_GetGdiCompatibleGlyphMetrics(f_state->font_face, 
                                               F_FONT_SIZE, 
                                               1.0f, // pixelsPerDip
                                               0, 
                                               1, 
                                               glyph_indices, 
                                               (u32)str32.size, 
                                               glyph_metrics, 
                                               0);
  
  f32 total_advance = 0;
  for(u32 i = 0; i < str32.size; i++)
  {
    
    // nb: Even with GDI-compatible metrics, the returned values are in design units, 
    // so we still must multiply by 'scale' to get pixels
    total_advance += (f32)glyph_metrics[i].advanceWidth * scale;
  }
  
  u32 padding = 2;
  u32 padded_w = (u32)ceilf(total_advance) + (padding * 2);
  u32 padded_h = (u32)ceilf(ascent + descent) + (padding * 2);
  
  // NOTE(nb): render target needs to be large enough
  HDC dc = IDWriteBitmapRenderTarget_GetMemoryDC(f_state->bitmap_render_target);
  HBRUSH black_brush = (HBRUSH)GetStockObject(BLACK_BRUSH);
  RECT fill_rect = {0, 0, (LONG)padded_w, (LONG)padded_h};
  FillRect(dc, &fill_rect, black_brush);
  
  //- nb: glyph run
  DWRITE_GLYPH_RUN glyph_run = {0};
  {
    glyph_run.fontFace     = f_state->font_face;
    glyph_run.fontEmSize   = F_FONT_SIZE;
    glyph_run.glyphCount   = (u32)str32.size;
    glyph_run.glyphIndices = glyph_indices;
    // nb: Leave this null for automatic spacing and kerning
    //glyph_run.glyphAdvances = NULL;
  }
  
  f32 draw_x = roundf((f32)padding);
  f32 draw_y = roundf((f32)padding + ascent);
  
  RECT bounds_rect = {0};
  IDWriteBitmapRenderTarget_DrawGlyphRun(f_state->bitmap_render_target,
                                         draw_x,
                                         draw_y,
                                         DWRITE_MEASURING_MODE_NATURAL,
                                         &glyph_run,
                                         f_state->rendering_params_smooth_hinted,
                                         0xFFFFFFFF,
                                         &bounds_rect);
  
  DIBSECTION dib = {0};
  HBITMAP bitmap = (HBITMAP)GetCurrentObject(dc, OBJ_BITMAP);
  GetObject(bitmap, sizeof(dib), &dib);
  u8 *src_pixels = (u8*)dib.dsBm.bmBits;
  u32 src_pitch  = dib.dsBm.bmWidthBytes;
  
  u8 *upload_buffer = arena_push(temp.arena, padded_w * padded_h * 4);
  
  for(u32 y = 0; y < padded_h; y++)
  {
    for(u32 x = 0; x < padded_w; x++)
    {
      u8 *src_pixel = src_pixels + (y * src_pitch) + (x * 4);
      u8 intensity  = src_pixel[0]; 
      
      u32 upload_idx = (y * padded_w + x) * 4;
      upload_buffer[upload_idx + 0] = 255;
      upload_buffer[upload_idx + 1] = 255;
      upload_buffer[upload_idx + 2] = 255;
      upload_buffer[upload_idx + 3] = intensity; // write to Alpha channel
    }
  }
  
  result = r_tex2d_alloc(f_state->arena, padded_w, padded_h, upload_buffer);
  temp_end(temp);
  return result;
}
#endif