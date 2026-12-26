#include "view.h"

internal u64
view_now_qpc(void)
{
  LARGE_INTEGER now;
  QueryPerformanceCounter(&now);
  return (u64)now.QuadPart;
}

#if THREADING_ENABLED
internal b32
view_poll_results(void)
{
  b32 applied = 0;
  Loader_Result res;
  while(loader_pop_result(&res))
  {
    applied = 1;
    u32 idx = res.idx;
    View_Image *img = &view_state->images[idx];

    //- nb: the user moved on while this was decoding (e.g. two quick jumps in the strip).
    // Unloading only touches loaded images, so applying it would keep it loaded far outside
    // the keep window for good. Thumbnails are always kept.
    if(!res.is_thumb && !view_is_in_keep_window(idx))
    {
      loader_result_release(&res);
      img->is_processing = 0;
      continue;
    }

    //- nb: animated GIF, wrap every frame in a Tex2D
    if(res.anim)
    {
      Decode_AnimFrames *src = res.anim;
      // nb: one heap block for the struct and both arrays, freed when the image is unloaded.
      // Not dir_arena: that is only cleared on folder switch, so every reload would grow it.
      u64 alloc_size = sizeof(View_Anim) + src->frame_count * (sizeof(R_Handle) + sizeof(u32));
      View_Anim *anim = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, alloc_size);
      anim->frame_count  = src->frame_count;
      anim->frames       = (R_Handle *)(anim + 1);
      anim->frame_end_ms = (u32 *)(anim->frames + src->frame_count);
      for(u32 i = 0; i < src->frame_count; i += 1)
      {
        R_Tex2D *frame_tex = r_get_first_free_tex2d();
        frame_tex->width   = res.width;
        frame_tex->height  = res.height;
        frame_tex->texture = src->textures[i];
        frame_tex->view    = src->views[i];
        anim->frames[i]    = r_handle_from_tex2d(frame_tex);
        anim->total_ms    += src->delays_ms[i];
        anim->frame_end_ms[i] = anim->total_ms;
      }
      // nb: ownership of the D3D objects moved to the Tex2Ds, only free the allocation
      HeapFree(GetProcessHeap(), 0, src);

      img->anim = anim;
    }

    // nb: get a texture pointer from the pool
    R_Handle handle = {0};
    if(res.anim)
    {
      handle = img->anim->frames[0];
    }
    else
    {
      R_Tex2D *texture = r_get_first_free_tex2d();
      texture->width   = res.width;
      texture->height  = res.height;
      texture->texture = res.texture;
      texture->view    = res.view;
      handle = r_handle_from_tex2d(texture);
    }

    if(res.is_thumb)
    {
      img->thumb = handle;
      img->thumb_loaded = 1;
      img->thumb_processing = 0;
      img->thumb_size = (Vec2){(f32)res.width, (f32)res.height};

      // nb: the thumbnail also tells the real size, so the camera can be fitted (and the
      // thumbnail shown as a placeholder) before the full image is decoded
      if(img->size.x == 0.0f && res.source_width > 0)
      {
        img->size = (Vec2){(f32)res.source_width, (f32)res.source_height};
        if(view_state->image_idx == idx)
        {
          view_reset_image();
        }
      }
      continue;
    }

    img->texture = handle;
    img->is_loaded = 1;
    img->is_processing = 0;

    // nb: keep the size from the thumbnail if the decode failed
    Vec2 old_size = img->size;
    if(res.width > 0)
    {
      img->size = (Vec2){(f32)res.width, (f32)res.height};
    }

    if(view_state->image_idx == idx)
    {
      // nb: usually the placeholder already fitted the camera to this size, and refitting
      // would undo zooming done in the meantime. Only refit if the size is new or differs
      // (e.g. a GIF whose first frame is smaller than its canvas).
      if(old_size.x != img->size.x || old_size.y != img->size.y)
      {
        view_reset_image();
      }
      view_state->anim_start_qpc = view_now_qpc(); // nb: play from the first frame once it shows up
    }
  }

  // nb: a thumbnail or neighbor may be on screen, redraw once for the whole batch
  if(applied)
  {
    r_request_frame();
  }
  return applied;
}
#endif

////////////////////////////////
internal void
view_init(Arena *arena)
{
  view_state = arena_push(arena, sizeof(View_State));
  view_state->dir_arena = arena_alloc();
  
  HRESULT hr = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
  hr = CoCreateInstance(&CLSID_WICImagingFactory2, 
                        NULL, 
                        CLSCTX_INPROC_SERVER, 
                        &IID_IWICImagingFactory,
                        (void**)&view_state->wic_factory);
  
#if THREADING_ENABLED
  // nb: room for the current image and all of its neighbors
  Assert(LOADER_QUEUE_CAPACITY > VIEW_NEIGHBOR_COUNT * 2 + 1);
  loader_init(arena, r_state->device);
#endif
}

internal void
view_destroy(void)
{

#if THREADING_ENABLED
  loader_destroy();
#endif
  
  SafeRelease(view_state->wic_factory);
  CoUninitialize();
  
  for(u32 idx = 0; idx < view_state->image_count; idx += 1)
  {
    if(view_state->images[idx].is_loaded == 1)
    {
      view_release_image_textures(&view_state->images[idx]);
    }
    if(view_state->images[idx].thumb_loaded == 1)
    {
      r_tex2d_release(view_state->images[idx].thumb);
    }
  }

  arena_release(view_state->dir_arena);
}

// nb: the full image (or GIF frame) once it's on the GPU
internal b32
view_image_is_ready(View_Image *img)
{
  if(!img->is_loaded)
  {
    return 0;
  }
  R_Handle texture = img->anim ? img->anim->frames[0] : img->texture;
  return r_tex2d_from_handle(texture)->view != NULL; // nb: NULL if the texture couldn't be created
}

// nb: the texture view_draw() shows right now: the current GIF frame for animations, or the
// thumbnail stretched to size while the full image is still loading
internal R_Handle
view_current_texture(b32 *out_is_placeholder)
{
  R_Handle texture = {0};
  b32 is_placeholder = 0;
  View_Image *img = view_get_current_image();
  if(img && view_image_is_ready(img))
  {
    texture = img->texture;
    if(img->anim)
    {
      texture = img->anim->frames[view_anim_frame(img->anim, NULL)];
    }
  }
  else if(img && img->thumb_loaded)
  {
    texture = img->thumb;
    is_placeholder = 1;
  }
  if(out_is_placeholder)
  {
    *out_is_placeholder = is_placeholder;
  }
  return texture;
}

internal b32
view_frame_due(void)
{
  R_Handle current = view_current_texture(NULL);
  return current.U64[0] != view_state->last_drawn_texture.U64[0];
}

internal void
view_draw(void)
{
  b32 is_placeholder = 0;
  R_Handle texture = view_current_texture(&is_placeholder);
  view_state->last_drawn_texture = texture;
  if(view_get_current_image())
  {
    //- nb: draw the image centered. A stretched thumbnail would look blocky with the default
    // sampler (nearest when enlarging), so the placeholder always uses linear filtering.
    R_SamplerKind sampler = is_placeholder ? R_SamplerKind_Linear : r_state->sampler_kind;
    r_draw_quad_sampled(view_state->current_offset.x, view_state->current_offset.y,
                        view_state->current_size.x, view_state->current_size.y,
                        0, 0, 65535, 65535, 0xffffffff, texture, sampler);
  }
}

// nb: which frame to show now, based on wall-clock time since the image started playing.
// Not driven by the frame dt, since that is reset after the main loop idles.
internal u32
view_anim_frame(View_Anim *anim, u32 *out_ms_until_next)
{
  LARGE_INTEGER freq;
  QueryPerformanceFrequency(&freq);
  f64 elapsed_ms = (f64)(view_now_qpc() - view_state->anim_start_qpc) * 1000.0 / (f64)freq.QuadPart;
  u32 t = (u32)fmod(elapsed_ms, (f64)anim->total_ms);

  u32 idx = 0;
  while(idx + 1 < anim->frame_count && t >= anim->frame_end_ms[idx])
  {
    idx += 1;
  }
  if(out_ms_until_next)
  {
    *out_ms_until_next = anim->frame_end_ms[idx] - t;
  }
  return idx;
}

internal u32
view_ms_until_redraw()
{
  u32 result = INFINITE;
  View_Image *img = view_get_current_image();
  if(img && img->anim)
  {
    view_anim_frame(img->anim, &result);
    result = Max(result, 1);
  }
  return result;
}

internal b32
view_animate(f64 dt)
{
  b32 need_redraw = 1;
  
  f32 decay_rate = 15.0f;
  f32 blend = 1.0f -expf(-decay_rate * (float)dt);
  
  
  // nb: error vectors
  Vec2 size_err   = vec2_sub(view_state->target_size,   view_state->current_size);
  Vec2 offset_err = vec2_sub(view_state->target_offset, view_state->current_offset);
  
  // nb: step vectors forward
  view_state->current_size   = vec2_add(view_state->current_size,   vec2_scale(size_err, blend));
  view_state->current_offset = vec2_add(view_state->current_offset, vec2_scale(offset_err, blend));

  // nb: settling check
  f32 size_dist_sq   = vec2_dot(size_err, size_err);
  f32 offset_dist_sq = vec2_dot(offset_err, offset_err);

  // nb: settle within half a pixel, anything smaller isn't visible
  if(size_dist_sq < 0.25f && offset_dist_sq < 0.25f)
  {
    view_state->current_size   = view_state->target_size;
    view_state->current_offset = view_state->target_offset;

    view_state->is_animating = 0; 
    need_redraw = 0;
  }
  
  return need_redraw;
}

internal void
view_reset_image()
{
  View_Image *img = view_get_current_image();
  if(!img)
  {
    return;
  }
  // nb: fit into the area not covered by other UI
  const iVec2 win_size = (iVec2){r_state->width, Max((i32)r_state->height - (i32)view_state->bottom_inset, 1)};
  const iVec2 img_size = (iVec2){(u32)img->size.x, (u32)img->size.y};
  
  f32 scale_factor = Min(((f32)win_size.x / (f32)img_size.x), ((f32)win_size.y / (f32)img_size.y));
  if (win_size.x == 0 || win_size.y == 0 || img_size.x == 0 || img_size.y == 0)
  {
    
    //- nb: safety
    view_state->current_offset  = vec2_zero();
    view_state->target_offset   = vec2_zero();
    view_state->target_size     = vec2_zero();
    return;
  }
  
  if(scale_factor < 1.0)
  {
    
    //- nb: too big, scale down to fit window aspect-ratio
    view_state->target_size.x = (f32)img_size.x * scale_factor;
    view_state->target_size.y = (f32)img_size.y * scale_factor;
  }
  else
  {
    
    //- nb: dont scale, display at native 1:1 pixel size
    scale_factor = 1.0f;
    view_state->target_size.x = (f32)img_size.x;
    view_state->target_size.y = (f32)img_size.y;
  }
  
  //- nb: center the image in the window (floored to avoid sub-pixel blurring)
  view_state->target_offset.y = floorf((win_size.y  - view_state->target_size.y) * 0.5f);
  view_state->target_offset.x = floorf((win_size.x  - view_state->target_size.x) * 0.5f);

  //- nb: nothing displayed yet (first load), grow out of the window center instead of (0,0)
  if(view_state->current_size.x == 0.0f || view_state->current_size.y == 0.0f)
  {
    view_state->current_offset = vec2_add(view_state->target_offset, vec2_scale(view_state->target_size, 0.5f));
  }
  view_state->is_animating = 1;
}

internal void
view_load_image(u32 idx)
{
  View_Image *img = &view_state->images[idx];
  if(img->is_loaded == 0 && img->is_processing == 0)
  {
#if THREADING_ENABLED
    if(loader_push_image(idx, img->filename))
    {
      img->is_processing = 1;
    }
#else
    Temp temp = scratch_begin();
    u32 width;
    u32 height;
    void *pixels = decode_image(temp.arena,
                                  view_state->wic_factory,
                                  img->filename,
                                  0,
                                  &width,
                                  &height,
                                  NULL,
                                  NULL);
    // TODO(nb): don't rely on this arena
    R_Handle texture = r_tex2d_alloc(width, height, pixels);
    temp_end(temp);
    img->texture = texture;
    img->size = (Vec2){(f32)width, (f32)height};
    img->is_loaded = 1;
    // TODO(nb): this is multithreaded only actually
    img->is_processing = 0;
#endif
  }
}

internal void
view_unload_image(u32 idx)
{
  View_Image *img = &view_state->images[idx];
  if(img->is_loaded == 1)
  {
    view_release_image_textures(img);
    img->texture = (R_Handle){0};
    img->is_loaded = 0;
    img->is_processing = 0;
  }
}

// nb: releases the full image (every frame and the View_Anim for animations), not the thumbnail
internal void
view_release_image_textures(View_Image *img)
{
  if(img->anim)
  {
    for(u32 i = 0; i < img->anim->frame_count; i += 1)
    {
      r_tex2d_release(img->anim->frames[i]);
    }
    HeapFree(GetProcessHeap(), 0, img->anim);
    img->anim = NULL;
  }
  else
  {
    r_tex2d_release(img->texture);
  }
}

internal void
view_parse_argv(Arena *arena, String8 str)
{
  if(str.size == 0)
  {
    view_get_images_in_directory(arena, String("*"));
    return;
  }
  Temp temp = scratch_begin();
  String16 str16 = str16_from_8(temp.arena, str);
  DWORD attribs = GetFileAttributesW(str16.str);
  scratch_end(temp);
  
  if(attribs == INVALID_FILE_ATTRIBUTES)
  {
    OutputDebugString("[Error] Startup path does not exist\n");
    view_get_images_in_directory(arena, String("*"));
    return;
  }
  
  if(attribs & FILE_ATTRIBUTE_DIRECTORY)
  {
    // nb: path is a directory
    view_get_images_in_directory(arena, str);
    view_set_image(0);
  }
  else
  {
    // nb: path is a file
    String8 dir_path = str8_strip_to_last_slash(str);
    view_get_images_in_directory(arena, dir_path);
    u32 idx = 0;
    view_get_idx_from_filename(str, &idx);
    view_set_image(idx);
  }
  
}

internal void
view_get_images_in_directory(Arena *arena, String8 path)
{
  Temp temp = scratch_begin();
  
  // NOTE(nb): string manipulation
  if(path.size == 0)
  {
    path = String("*");
  }
  else
  {
    u8 last_char = path.str[path.size - 1];
    if(last_char == '\\' || last_char == '/')
    {
      path = str8_cat(temp.arena, path, String("*"));
    }
    else if(last_char != '*')
    {
      path = str8_cat(temp.arena, path, String("/*"));
    }
  }
  
  b32 same_directory = str8_match(path, view_state->current_dir, 0);
  if(same_directory)
  {
    OutputDebugString("[Info] view_get_images_in_directory(): Same directory as before\n");
    scratch_end(temp);
    return;
  }
  
  String16 path16 = str16_from_8(temp.arena, path);
  WIN32_FIND_DATAW find_data;
  HANDLE find_handle = FindFirstFileW(path16.str, &find_data);
  if(find_handle == INVALID_HANDLE_VALUE)
  {
    OutputDebugString("[Error] view_get_images_in_directory(): Invalid path\n");
    scratch_end(temp);
    return;
  }
  
#if THREADING_ENABLED
  // nb: invalidate queued and in-flight work for the old folder. Must happen before
  // dir_arena is cleared, since workers copy filenames from it.
  loader_new_generation();
#endif
  view_state->dir_serial += 1;

  //- nb: free old data
  for(u32 idx = 0; idx < view_state->image_count; idx += 1)
  {
    if(view_state->images[idx].is_loaded == 1)
    {
      view_release_image_textures(&view_state->images[idx]);
    }
    if(view_state->images[idx].thumb_loaded == 1)
    {
      r_tex2d_release(view_state->images[idx].thumb);
    }
  }
  arena_clear(arena);
  view_state->current_dir = str8_cpy(arena, path);
  view_state->image_count = 0;
  view_state->image_idx   = 0;
  
  //- nb: accepted files
  String8List list = {0};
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
  String8 path_prefix = str8_strip_to_last_slash(path);
  b32 more_files = 1;
  while(more_files)
  {
    // nb: if not a directory (e.g. "." and "..")
    if(!(find_data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) 
    {
      u64 len = wcslen(find_data.cFileName);
      String8 filename = str8_from_16(temp.arena, (String16){find_data.cFileName, len});
      
      //- nb: filter images
      for(u32 i = 0; i < ArraySize(extensions); i+=1)
      {
        if(str8_ends_with(filename, extensions[i], 1))
        {
          String8 full_path = str8_cat(arena, path_prefix, filename);
          str8_list_push(arena, &list, full_path);
          break;
        }
      }
    }
    more_files = FindNextFileW(find_handle, &find_data);
  }
  FindClose(find_handle);
  scratch_end(temp);
  
  //- nb: load images
  view_state->images = arena_push_zero(arena, sizeof(View_Image) * list.count);
  view_state->image_count = (u32)list.count;
  
  // nb: populate images
  u32 image_idx = 0;
  String8Node *node = list.first;
  for(; image_idx < view_state->image_count; image_idx += 1)
  {
    View_Image img  = {0};
    img.filename = node->string;
    view_state->images[image_idx] = img;
    node = node->next;
  }
}

internal b32
view_get_idx_from_filename(String8 filename, u32 *idx)
{
  b32 found = 0;
  for(u32 i = 0; i < view_state->image_count; i += 1)
  {
    if(str8_match(filename, view_state->images[i].filename, 0))
    {
      if(idx)
      {
        *idx = i;
      }
      found = 1;
      break;
    }
  }
  return found;
}

internal void
view_set_image(u32 idx)
{
  if(view_state->image_count == 0)
  {
    return;
  }
  if(idx >= view_state->image_count)
  {
    OutputDebugString("[Warning] view_set_image(): Invalid image index given, defaulting to 0\n");
    idx = 0;
  }
  
  view_state->image_idx = idx;
  view_state->anim_start_qpc = view_now_qpc();
  view_load_image(idx);

  ////////////////////////////////
  //- nb: Evict images
  // Unload every full image outside the keep window. A full scan rather than sweeping the
  // range we moved through, so jumps in any direction (e.g. from the strip) can't leave
  // anything behind. O(image_count), which is nothing next to decoding one image.
  for(u32 i = 0; i < view_state->image_count; i += 1)
  {
    if(!view_is_in_keep_window(i))
    {
      view_unload_image(i);
    }
  }

  ////////////////////////////////
  //- nb: Load images
  // Load the current index as well as neighboring images.
  view_load_image(idx);
  
  // nb: load right neighbors: [idx + 1, min(idx + VIEW_NEIGHBOR_COUNT, image_count - 1)]
  u32 right_max = idx + VIEW_NEIGHBOR_COUNT;
  if(right_max >= view_state->image_count)
  {
    right_max = view_state->image_count - 1;
  }
  
  for(u32 neighbor_idx = idx + 1; neighbor_idx <= right_max; neighbor_idx++)
  {
    view_load_image(neighbor_idx);
  }
  
  // nb: load left neighbors: [max(0, idx - VIEW_NEIGHBOR_COUNT), idx - 1]
  u32 left_min = (idx > VIEW_NEIGHBOR_COUNT) ? (idx - VIEW_NEIGHBOR_COUNT) : 0;
  for(u32 neighbor_idx = left_min; neighbor_idx < idx; neighbor_idx++)
  {
    view_load_image(neighbor_idx);
  }

  // NOTE(nb): fit the camera as soon as the size is known. That's now if the image or its
  // thumbnail has been loaded before, otherwise view_poll_results() does it once the first
  // of the two arrives.
  if(view_state->images[idx].size.x > 0.0f)
  {
    view_reset_image();
  }
}

// nb: full images further than VIEW_KEEP_COUNT from the current one get unloaded. The gap
// between VIEW_NEIGHBOR_COUNT (loaded) and VIEW_KEEP_COUNT (kept) means stepping back and
// forth doesn't reload anything.
internal b32
view_is_in_keep_window(u32 idx)
{
  u32 current  = view_state->image_idx;
  u32 distance = (idx > current) ? (idx - current) : (current - idx);
  return distance <= VIEW_KEEP_COUNT;
}

internal View_Image *
view_get_current_image()
{
  if(view_state->image_idx < view_state->image_count)
  {
    return &view_state->images[view_state->image_idx];
  }
  return NULL;
}

internal void
view_image_next()
{
  if(view_state->image_idx == view_state->image_count - 1)
  {
    // nb: no more images
    return;
  }
  else
  {
    view_state->image_idx += 1;
    view_set_image(view_state->image_idx);
  }
}

internal void
view_image_previous()
{
  if(view_state->image_idx == 0)
  {
    // nb: at the start already
    return;
  }
  else
  {
    view_state->image_idx -= 1;
    view_set_image(view_state->image_idx);
  }
}

internal void
view_zoom(i16 delta, iVec2 mouse_pos)
{
  if (!view_get_current_image()) 
  {
    return;
  }
  
  if (view_state->current_size.x <= 0.0f || view_state->current_size.y <= 0.0f) 
  {
    return;
  }
  
  // nb: find normalized image coordinates under the cursor
  f32 u = (mouse_pos.x - view_state->target_offset.x) / view_state->target_size.x;
  f32 v = (mouse_pos.y - view_state->target_offset.y) / view_state->target_size.y;
  
  // nb: get zoom factor
  const f32 zoom_step = 1.30f;
  f32 zoom_factor = (delta > 0) ? zoom_step : (1.0f / zoom_step);

  // nb: clamp zoom. Unbounded, the size grows exponentially until floats can't
  // represent sub-pixel steps and the animation never settles.
  View_Image *img = view_get_current_image();
  if(img->size.x > 0.0f)
  {
    f32 scale     = view_state->target_size.x / img->size.x;
    f32 min_scale = Min(VIEW_MIN_ZOOM_PX / Max(img->size.x, img->size.y), 1.0f);
    f32 new_scale = Clamp(min_scale, scale * zoom_factor, VIEW_MAX_ZOOM);
    zoom_factor   = new_scale / scale;
  }
  if(zoom_factor == 1.0f)
  {
    return;
  }

  Vec2 new_target_size;
  new_target_size.x = view_state->target_size.x * zoom_factor;
  new_target_size.y = view_state->target_size.y * zoom_factor;
  
  // nb: re-anchor offset
  Vec2 new_target_offset;
  new_target_offset.x = mouse_pos.x - (u * new_target_size.x);
  new_target_offset.y = mouse_pos.y - (v * new_target_size.y);
  
  view_state->target_size = new_target_size;
  view_state->target_offset = new_target_offset;
  
  view_state->is_animating = 1;
}

internal void
view_pan(Vec2 delta, b32 animate)
{
  view_state->target_offset = vec2_add(view_state->target_offset, delta);
  if(animate)
  {
    view_state->is_animating = 1;
  }
  else
  {
    // nb: follow the target exactly, e.g. the image sticks to the cursor while dragging
    view_state->current_offset = vec2_add(view_state->current_offset, delta);
  }
  r_request_frame();
}
