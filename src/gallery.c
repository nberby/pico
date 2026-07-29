#include "gallery.h"

#pragma comment(lib, "windowscodecs")

internal void
gal_init()
{
  Arena *arena = arena_alloc();
  gal_state = arena_push(arena, sizeof(GAL_State));
  gal_state->arena = arena;
  
  HRESULT hr = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
  hr = CoCreateInstance(&CLSID_WICImagingFactory2, 
                        NULL, 
                        CLSCTX_INPROC_SERVER, 
                        &IID_IWICImagingFactory,
                        (void**)&gal_state->wic_factory);
}

internal void
gal_destroy()
{
  SAFE_RELEASE(gal_state->wic_factory);
  CoUninitialize();
  
  for(u32 idx = 0; idx < gal_state->image_count; idx += 1)
  {
    if(gal_state->images[idx].is_loaded == 1)
    {
      r_tex2d_release(gal_state->images[idx].texture);
    }
  }
  
  arena_release(gal_state->arena);
}

internal void
gal_draw()
{
  GAL_Image *img = gal_get_current_image();
  if(img)
  {
    if(img->is_loaded == 0)
    {
      __debugbreak();
      return;
    }
    //- nb: draw the image centered
    R_Tex2D *tex2d = r_tex2d_from_handle(img->texture);
    InstanceData instance_data = 
    {
      {gal_state->current_offset.x, gal_state->current_offset.y}, 
      {gal_state->current_size.x, gal_state->current_size.y}, 
      R_UV_FULL,
      {0xffffffff}
    };
    
    // TODO(nb): linear sampler
    r_submit_batch(&instance_data, 1, img->texture);
#if 0    
    // constant buffer approach, probably way less efficient
    r_set_transform(gal_state->offset.x, gal_state->offset.y, gal_state->scale, gal_state->scale);
    r_draw_texture(gal_state->current_image->texture, 0, 0);
    r_set_transform(0, 0, 1, 1);
#endif
  }
}

internal void
gal_animate(double dt)
{
  // NOTE(nb): This is set in main loop instead.
  /*
  if (dt > 0.1f) 
  {
    dt = 0.1f;
  }
  */
  f32 decay_rate = 15.0f;
  f32 blend = 1.0f -expf(-decay_rate * (float)dt);
  
  
  // nb: error vectors
  Vec2 size_err   = vec2_sub(gal_state->target_size,   gal_state->current_size);
  Vec2 offset_err = vec2_sub(gal_state->target_offset, gal_state->current_offset);
  
  // TODO(nb): these get stuck on high zoom levels due to some float math issues,
  // resulting in is_animating not getting toggled off
  
  // nb: step vectors forward
  gal_state->current_size   = vec2_add(gal_state->current_size,   vec2_scale(size_err, blend));
  gal_state->current_offset = vec2_add(gal_state->current_offset, vec2_scale(offset_err, blend));
  
  // nb: settling check
  f32 size_dist_sq   = vec2_dot(size_err, size_err);
  f32 offset_dist_sq = vec2_dot(offset_err, offset_err);
  
  if(size_dist_sq < 0.01f && offset_dist_sq < 0.01f)
  {
    gal_state->current_size   = gal_state->target_size;
    gal_state->current_offset = gal_state->target_offset;
    
    gal_state->is_animating = 0; 
  }
  
  return;
}

internal void
gal_reset()
{
  GAL_Image *img = gal_get_current_image();
  if(!img)
  {
    return;
  }
  // TODO(nb): re-center on window size change
  
  const iVec2 win_size = (iVec2){r_state->width, r_state->height};
  const iVec2 img_size = (iVec2){(u32)img->size.x, (u32)img->size.y};
  
  f32 scale_factor = Min(((f32)win_size.x / (f32)img_size.x), ((f32)win_size.y / (f32)img_size.y));
  if (win_size.x == 0 || win_size.y == 0 || img_size.x == 0 || img_size.y == 0)
  {
    
    //- nb: safety
    gal_state->current_offset  = vec2_zero();
    gal_state->target_offset   = vec2_zero();
    gal_state->target_size     = vec2_zero();
    return;
  }
  
  if(scale_factor < 1.0)
  {
    
    //- nb: too big, scale down to fit window aspect-ratio
    gal_state->target_size.x = (f32)img_size.x * scale_factor;
    gal_state->target_size.y = (f32)img_size.y * scale_factor;
  }
  else
  {
    
    //- nb: dont scale, display at native 1:1 pixel size
    scale_factor = 1.0f;
    gal_state->target_size.x = (f32)img_size.x;
    gal_state->target_size.y = (f32)img_size.y;
  }
  
  //- nb: center the image in the window (floored to avoid sub-pixel blurring)
  gal_state->target_offset.y = floorf((win_size.y  - gal_state->target_size.y) * 0.5f);
  gal_state->target_offset.x = floorf((win_size.x  - gal_state->target_size.x) * 0.5f);
  //gal_state->current_size = gal_state->target_size;
  gal_state->is_animating = 1;
}

internal void
gal_load_image(u32 idx)
{
  if(idx >= gal_state->image_count)
  {
    return;
  }
  GAL_Image img = gal_state->images[idx];
  if(img.is_loaded == 0)
  {
    img.texture = gal_image_from_file_raw(gal_state->arena, img.filename);
    R_Tex2D *tex2d = r_tex2d_from_handle(img.texture);
    img.size = (Vec2){(f32)tex2d->width, (f32)tex2d->height};
    img.is_loaded = 1;
    gal_state->images[idx] = img;
  }
}

internal String8List
gal_get_images_in_directory()
{
  String8List result = {0};
  
  //- nb: accepted files
  const String8 extensions[] =
  {
    String(".png"),
    String(".jpeg"),
    String(".jpg"),
    String(".bmp"),
    String(".tiff"),
    String(".ico"),
    String(".gif"),
  };
  WIN32_FIND_DATAW find_data;
  HANDLE find_handle = FindFirstFileW(L"*", &find_data);
  do
  {
    
    // nb: skip directory heading ('.' and '..')
    if(find_data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) 
    {
      continue;
    }
    u64 len = wcslen(find_data.cFileName);
    String8 string8 = str8_from_16_cstr(gal_state->arena, find_data.cFileName, len);
    
    //- nb: filter images
    for(u32 i = 0; i < ArraySize(extensions); i+=1)
    {
      if(str8_ends_with(string8, extensions[i], 1))
      {
        str8_list_push(gal_state->arena, &result, string8);
        break;
      }
    }
    
  }while (FindNextFileW(find_handle, &find_data) != 0);
  
  
  //- nb: load images
  // TODO(nb): dont load every image, load adjacent images only
  gal_state->images = arena_push_zero(gal_state->arena, sizeof(GAL_Image) * result.count);
  gal_state->image_count = (u32)result.count;
  
  // Populate images
  u32 image_idx = 0;
  String8Node *node = result.first;
  for(; image_idx < gal_state->image_count; image_idx += 1)
  {
    //GAL_Image img = gal_image_from_file(arena, node->string);
    GAL_Image img  = {0};
    img.filename = node->string;
    gal_state->images[image_idx] = img;
    node = node->next;
  }
  
  gal_load_image(0);
  FindClose(find_handle);
  return result;
}

internal GAL_Image
gal_image_from_file(Arena *arena, String8 filename)
{
  GAL_Image img = {0};
  {
    img.filename = filename;
  }
  
  img.texture = gal_image_from_file_raw(arena, filename);
  R_Tex2D *tex2d = r_tex2d_from_handle(img.texture);
  img.size = (Vec2){(f32)tex2d->width, (f32)tex2d->height};
  return img;
}

// nb: returns the raw handle to the image
internal R_Handle
gal_image_from_file_raw(Arena *arena, String8 filename)
{
  // TODO(nb): error checking
  HRESULT hr = S_OK;
  
  Temp temp = temp_begin(gal_state->arena);
  String16 str16 = str16_from_8(temp.arena, filename);
  
  // nb: create decoder
  IWICBitmapDecoder *decoder;
  hr = gal_state->wic_factory->lpVtbl->CreateDecoderFromFilename(gal_state->wic_factory,
                                                                 str16.str, 
                                                                 NULL, 
                                                                 GENERIC_READ, 
                                                                 WICDecodeMetadataCacheOnDemand, 
                                                                 &decoder);
  temp_end(temp);
  
  if(FAILED(hr))
  {
    return r_handle_from_tex2d(&r_tex2d_nil);
  }
  
  
  // nb: get the first frame
  IWICBitmapFrameDecode *frame;
  hr = decoder->lpVtbl->GetFrame(decoder, 0, &frame);
  
  // nb: convert to RGBA
  IWICFormatConverter *converter;
  hr = gal_state->wic_factory->lpVtbl->CreateFormatConverter(gal_state->wic_factory,
                                                             &converter);
  hr = converter->lpVtbl->Initialize(converter,
                                     (IWICBitmapSource*)frame,
                                     &GUID_WICPixelFormat32bppRGBA,
                                     WICBitmapDitherTypeNone,
                                     NULL,
                                     0.0f,
                                     WICBitmapPaletteTypeCustom);
  
  // nb: copy pixels to buffer
  UINT width, height;
  hr = converter->lpVtbl->GetSize(converter, &width, &height);
  
  UINT stride = width * 4; // 4 bytes per pixel (RGBA)
  UINT buffer_size = stride * height;
  
  void *pixels = arena_push(arena, buffer_size);
  hr = converter->lpVtbl->CopyPixels(converter, 
                                     NULL,
                                     stride, 
                                     buffer_size, 
                                     (BYTE*)pixels);
  
  R_Handle handle = r_tex2d_alloc(arena, width, height, pixels);
  
  converter->lpVtbl->Release(converter);
  frame->lpVtbl->Release(frame);
  decoder->lpVtbl->Release(decoder);
  return handle;
}

internal void
gal_image_set(u32 idx)
{
  if(idx > gal_state->image_count -1)
  {
    return;
  }
  gal_load_image(idx);
  gal_state->image_idx = idx;
  gal_reset();
}

internal iVec2
gal_image_get_size(GAL_Image *img)
{
  R_Tex2D *tex2d = r_tex2d_from_handle(img->texture);
  return (iVec2){tex2d->width, tex2d->height};
}

internal GAL_Image *
gal_get_current_image()
{
  if(gal_state->images)
  {
    return &gal_state->images[gal_state->image_idx];
  }
  return NULL;
}

internal void
gal_image_next()
{
  if(gal_state->image_idx == gal_state->image_count - 1)
  {
    // nb: no more images
    return;
  }
  else
  {
    gal_state->image_idx += 1;
    gal_image_set(gal_state->image_idx);
  }
}

internal void
gal_image_previous()
{
  if(gal_state->image_idx == 0)
  {
    // nb: at the start already
    return;
  }
  else
  {
    gal_state->image_idx -= 1;
    gal_image_set(gal_state->image_idx);
  }
}

internal void
gal_zoom(i16 delta, iVec2 mouse_pos)
{
  if (!gal_get_current_image()) 
  {
    return;
  }
  
  if (gal_state->current_size.x <= 0.0f || gal_state->current_size.y <= 0.0f) 
  {
    return;
  }
  
  // nb: find normalized image coordinates under the cursor
  f32 u = (mouse_pos.x - gal_state->target_offset.x) / gal_state->target_size.x;
  f32 v = (mouse_pos.y - gal_state->target_offset.y) / gal_state->target_size.y;
  
  // nb: get zoom factor
  const f32 zoom_step = 1.30f;
  f32 zoom_factor = (delta > 0) ? zoom_step : (1.0f / zoom_step);
  
  Vec2 new_target_size;
  new_target_size.x = gal_state->target_size.x * zoom_factor;
  new_target_size.y = gal_state->target_size.y * zoom_factor;
  
  // nb: re-anchor offset
  Vec2 new_target_offset;
  new_target_offset.x = mouse_pos.x - (u * new_target_size.x);
  new_target_offset.y = mouse_pos.y - (v * new_target_size.y);
  
  gal_state->target_size = new_target_size;
  gal_state->target_offset = new_target_offset;
  
  gal_state->is_animating = 1;
}

internal void
gal_pan(Vec2 vel)
{
  gal_state->target_offset = vec2_add(gal_state->target_offset, vel);
  gal_state->is_animating = 1;
}
