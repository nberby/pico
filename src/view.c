#include "view.h"

#pragma comment(lib, "windowscodecs")

internal u64
view_now_qpc()
{
  LARGE_INTEGER now;
  QueryPerformanceCounter(&now);
  return (u64)now.QuadPart;
}

////////////////////////////////
//~ nb:Threading

#if THREADING_ENABLED
global __declspec(thread) Arena *local_arena = 0;
global __declspec(thread) IWICImagingFactory *local_wic_factory = 0;
global HANDLE threads[VIEW_NUM_THREADS];

void
view_init_threads(Arena *arena)
{
  AssertPow2(VIEW_THREAD_QUEUE_CAPACITY);
  Assert(VIEW_THREAD_QUEUE_CAPACITY > VIEW_NEIGHBOR_COUNT);
  
  View_ThreadContext *thread_context = arena_push(arena, sizeof(View_ThreadContext));
  thread_context->device = r_state->device;
  
  InitializeCriticalSectionAndSpinCount(&view_state->thread_work_queue.critical_section,   4000);
  InitializeCriticalSectionAndSpinCount(&view_state->thread_result_queue.critical_section, 4000);
  
  thread_context->work_queue   = &view_state->thread_work_queue;
  thread_context->result_queue = &view_state->thread_result_queue;
  
  // nb: counts items across both rings
  thread_context->work_queue->semaphore = CreateSemaphore(NULL,
                                                          0,
                                                          VIEW_THREAD_QUEUE_CAPACITY * 2,
                                                          NULL);
  view_state->thread_context = thread_context;
  
  for(u32 i = 0; i < VIEW_NUM_THREADS; i += 1)
  {
    threads[i] = CreateThread(NULL, 0, view_thread_proc, thread_context, 0, NULL);
  }
}

void
view_destroy_threads()
{
  
  // nb: send a poison pill to all threads
  for(u32 i = 0; i < VIEW_NUM_THREADS; i += 1)
  {
    view_push_work(view_state->thread_context->work_queue, 0, String(""), 0, 1);
  }
  
  // nb: wait for threads and close theem
  WaitForMultipleObjects(VIEW_NUM_THREADS, threads, TRUE, INFINITE);
  for(u32 i = 0; i < VIEW_NUM_THREADS; i += 1)
  {
    CloseHandle(threads[i]);
  }
  CloseHandle(view_state->thread_context->work_queue->semaphore);
  OutputDebugString("[Info] Killed all threads\n");
  
  // nb: Free the remaining textures that have been fetched by the threads.
  // This is essentially a lite version of view_poll_result that does not
  // allocate memory for a Tex2D. We just want to destroy the D3D11
  // texture data.
  View_ThreadResultQueue *queue = view_state->thread_context->result_queue;
  while(queue->head != queue->tail) 
  {
    View_ThreadWorkResult res = queue->items[IndexMask(queue->head, VIEW_THREAD_QUEUE_CAPACITY)];
    if(res.generation == view_state->dir_generation && !res.is_thumb)
    {
      View_Image *img = &view_state->images[res.idx];
      img->is_loaded = 0;
      img->is_processing = 0;
    }
    SafeRelease(res.texture);
    SafeRelease(res.view);
    if(res.anim)
    {
      view_anim_frames_free(res.anim);
    }
    queue->head++;
  }
}

DWORD WINAPI 
view_thread_proc(LPVOID *param)
{
  
  //- nb: thread local memory setup
  if(!local_arena)
  {
    local_arena = arena_alloc_reserve(Megabytes(64));
  }
  if(!local_wic_factory)
  {
    HRESULT hr = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    hr = CoCreateInstance(&CLSID_WICImagingFactory2, 
                          NULL, 
                          CLSCTX_INPROC_SERVER, 
                          &IID_IWICImagingFactory,
                          (void**)&local_wic_factory);
    if(FAILED(hr))
    {
      OutputDebugString("[Error][Thread] Failed to create thread local WIC factory]\n");
    }
  }
  
  //- nb: thread loop
  View_ThreadContext *ctx = (View_ThreadContext*)param;
  for(;;)
  {
    // TODO(nb): use thread local scratch pool instead?
    arena_clear(local_arena);
    WaitForSingleObject(ctx->work_queue->semaphore, INFINITE);
    
    //- nb: pop work item
    View_ThreadWorkItem item;
    String8 filename = {0};
    b32 is_stale = 0;
    EnterCriticalSection(&ctx->work_queue->critical_section);
    // nb: full images take priority over thumbnails
    if(ctx->work_queue->head != ctx->work_queue->tail)
    {
      item = ctx->work_queue->items[IndexMask(ctx->work_queue->head, VIEW_THREAD_QUEUE_CAPACITY)];
      ctx->work_queue->head++;
    }
    else
    {
      item = ctx->work_queue->thumb_items[IndexMask(ctx->work_queue->thumb_head, VIEW_THREAD_QUEUE_CAPACITY)];
      ctx->work_queue->thumb_head++;
    }
    // nb: item.filename lives in dir_arena, which is cleared on folder switch. The generation is
    // bumped under this lock before clearing, so copying here is safe as long as it isn't stale.
    is_stale = item.generation != view_state->dir_generation;
    if(!is_stale && !item.should_kill)
    {
      filename = str8_cpy(local_arena, item.filename);
    }
    LeaveCriticalSection(&ctx->work_queue->critical_section);

    // nb: kill thread
    if(item.should_kill != 0)
    {
      break;
    }

    // nb: folder changed since this was queued, skip it
    if(is_stale)
    {
      continue;
    }

    View_ThreadWorkResult result = {0};
    result.idx = item.idx;
    result.generation = item.generation;
    result.is_thumb = item.is_thumb;

    ////////////////////////////////
    //- nb: load image and set data
    u32 width = 0;
    u32 height = 0;
    // nb: animated GIFs get all their frames, thumbnails and single-frame GIFs fall through
    if(!item.is_thumb && str8_ends_with(filename, String(".gif"), 1))
    {
      result.anim = view_load_gif(local_arena, local_wic_factory, ctx->device, filename, &width, &height);
    }
    if(!result.anim)
    {
      u32 max_dim = item.is_thumb ? VIEW_THUMB_SIZE : 0;
      u8 *pixels = view_load_file(local_arena, local_wic_factory, filename, max_dim, &width, &height);
      if(pixels && item.is_thumb)
      {
        // nb: thumbnails are always drawn 1:1, no mips needed
        r_create_gpu_texture(ctx->device, width, height, pixels, &result.texture, &result.view);
      }
      else if(pixels)
      {
        r_create_gpu_texture_mipped(ctx->device, local_arena, width, height, pixels, &result.texture, &result.view);
      }
    }
    result.width = width;
    result.height = height;
    ////////////////////////////////
    
    /*char buffer[64];
    sprintf_s(buffer, 128, "[Thread] Loading index %d\n", item.idx);
    OutputDebugString(buffer);*/
    
    //- nb: push to result queue
    EnterCriticalSection(&ctx->result_queue->critical_section);
    ctx->result_queue->items[IndexMask(ctx->result_queue->tail, VIEW_THREAD_QUEUE_CAPACITY)] = result;
    ctx->result_queue->tail++;
    LeaveCriticalSection(&ctx->result_queue->critical_section);
  }
  
  SafeRelease(local_wic_factory);
  arena_release(local_arena);
  CoUninitialize();
  return 0;
}

b32
view_push_work(View_ThreadWorkQueue *queue, u32 idx, String8 filename, b32 is_thumb, b32 should_kill)
{
  EnterCriticalSection(&queue->critical_section);
  u32 *tail = is_thumb ? &queue->thumb_tail : &queue->tail;
  u32 *head = is_thumb ? &queue->thumb_head : &queue->head;
  View_ThreadWorkItem *items = is_thumb ? queue->thumb_items : queue->items;

  // nb: return 0 if the queue is full
  if((*tail - *head) >= VIEW_THREAD_QUEUE_CAPACITY)
  {
    LeaveCriticalSection(&queue->critical_section);
    return 0;
  }

  View_ThreadWorkItem* item = &items[IndexMask(*tail, VIEW_THREAD_QUEUE_CAPACITY)];
  *tail += 1;
  item->idx = idx;
  item->generation = view_state->dir_generation;
  item->is_thumb = is_thumb;
  item->should_kill = should_kill;
  item->filename = filename; 
  LeaveCriticalSection(&queue->critical_section);
  ReleaseSemaphore(queue->semaphore, 1, NULL);
  return 1;
}

void
view_poll_result(View_ThreadResultQueue *queue)
{
  EnterCriticalSection(&queue->critical_section);
  while(queue->head != queue->tail) 
  {
    View_ThreadWorkResult res = queue->items[IndexMask(queue->head, VIEW_THREAD_QUEUE_CAPACITY)];
    u32 idx = res.idx;
    queue->head++;

    // nb: loaded from a previous folder, idx doesn't refer to the current image list
    if(res.generation != view_state->dir_generation)
    {
      SafeRelease(res.view);
      SafeRelease(res.texture);
      if(res.anim)
      {
        view_anim_frames_free(res.anim);
      }
      continue;
    }

    View_Image *img = &view_state->images[idx];
    view_state->work_in_flight -= 1;

    //- nb: animated GIF, wrap every frame in a Tex2D
    if(res.anim)
    {
      View_AnimFrames *src = res.anim;
      View_Anim *anim = arena_push_zero(view_state->dir_arena, sizeof(View_Anim));
      anim->frame_count  = src->frame_count;
      anim->frames       = arena_push(view_state->dir_arena, sizeof(R_Handle) * src->frame_count);
      anim->frame_end_ms = arena_push(view_state->dir_arena, sizeof(u32) * src->frame_count);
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
      view_state->thumbs_in_flight -= 1;
      img->thumb = handle;
      img->thumb_loaded = 1;
      img->thumb_processing = 0;
      img->thumb_size = (Vec2){(f32)res.width, (f32)res.height};
      continue;
    }

    img->texture = handle;
    img->is_loaded = 1;
    img->is_processing = 0;
    img->size = (Vec2){(f32)res.width, (f32)res.height};
    
    
    // NOTE(nb): We need this to set the canvas on the first load.
    if(view_state->image_idx == idx)
    {
      view_reset_image();
      view_state->anim_start_qpc = view_now_qpc(); // nb: play from the first frame once it shows up
    }
  }
  LeaveCriticalSection(&queue->critical_section);
}

////////////////////////////////
//~ nb: GIF decoding (worker threads)

// nb: reads an integer metadata field, e.g. L"/imgdesc/Left"
internal u32
view_wic_meta_u32(IWICMetadataQueryReader *reader, WCHAR *name, u32 fallback)
{
  u32 result = fallback;
  PROPVARIANT var;
  PropVariantInit(&var);
  if(reader && SUCCEEDED(reader->lpVtbl->GetMetadataByName(reader, name, &var)))
  {
    if(var.vt == VT_UI1)      result = var.bVal;
    else if(var.vt == VT_UI2) result = var.uiVal;
    else if(var.vt == VT_UI4) result = var.ulVal;
  }
  PropVariantClear(&var);
  return result;
}

internal void
view_anim_frames_free(View_AnimFrames *frames)
{
  for(u32 i = 0; i < frames->frame_count; i += 1)
  {
    SafeRelease(frames->views[i]);
    SafeRelease(frames->textures[i]);
  }
  HeapFree(GetProcessHeap(), 0, frames);
}

// nb: Decodes every frame of an animated GIF and composites it onto the logical screen,
// since GIF frames are often just the sub-rectangle that changed. Creates one GPU texture
// per composited frame. Returns NULL for single-frame or broken GIFs, so the caller can
// fall back to loading it as a still image.
internal View_AnimFrames *
view_load_gif(Arena *arena, IWICImagingFactory *factory, ID3D11Device3 *device, String8 filename, u32 *out_width, u32 *out_height)
{
  String16 str16 = str16_from_8(arena, filename);
  IWICBitmapDecoder *decoder = NULL;
  if(FAILED(factory->lpVtbl->CreateDecoderFromFilename(factory, str16.str, NULL, GENERIC_READ,
                                                       WICDecodeMetadataCacheOnDemand, &decoder)))
  {
    return NULL;
  }

  u32 frame_count = 0;
  decoder->lpVtbl->GetFrameCount(decoder, &frame_count);

  //- nb: logical screen size, every frame is drawn into this
  IWICMetadataQueryReader *global_meta = NULL;
  decoder->lpVtbl->GetMetadataQueryReader(decoder, &global_meta);
  u32 canvas_w = view_wic_meta_u32(global_meta, L"/logscrdesc/Width",  0);
  u32 canvas_h = view_wic_meta_u32(global_meta, L"/logscrdesc/Height", 0);
  SafeRelease(global_meta);

  u64 canvas_bytes = (u64)canvas_w * canvas_h * 4;
  u64 frame_vram   = canvas_bytes * 4 / 3; // nb: + mip chain
  u32 max_frames   = canvas_bytes ? (u32)Min(frame_count, VIEW_GIF_MAX_BYTES / frame_vram) : 0;
  if(max_frames < 2)
  {
    decoder->lpVtbl->Release(decoder);
    return NULL;
  }

  //- nb: one allocation for the struct and its three arrays
  u64 alloc_size = sizeof(View_AnimFrames) + max_frames * (sizeof(ID3D11Texture2D *) +
                                                           sizeof(ID3D11ShaderResourceView *) +
                                                           sizeof(u32));
  View_AnimFrames *result = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, alloc_size);
  result->textures  = (ID3D11Texture2D **)(result + 1);
  result->views     = (ID3D11ShaderResourceView **)(result->textures + max_frames);
  result->delays_ms = (u32 *)(result->views + max_frames);

  // nb: transparent background, like browsers do
  u8 *canvas = arena_push_zero(arena, canvas_bytes);
  u8 *saved  = arena_push(arena, canvas_bytes); // nb: for disposal 3 (restore previous)

  for(u32 i = 0; i < max_frames; i += 1)
  {
    IWICBitmapFrameDecode *frame = NULL;
    if(FAILED(decoder->lpVtbl->GetFrame(decoder, i, &frame)))
    {
      break;
    }

    //- nb: frame placement, timing and disposal
    IWICMetadataQueryReader *meta = NULL;
    frame->lpVtbl->GetMetadataQueryReader(frame, &meta);
    u32 left     = view_wic_meta_u32(meta, L"/imgdesc/Left",       0);
    u32 top      = view_wic_meta_u32(meta, L"/imgdesc/Top",        0);
    u32 delay_cs = view_wic_meta_u32(meta, L"/grctlext/Delay",     0);
    u32 disposal = view_wic_meta_u32(meta, L"/grctlext/Disposal",  0);
    SafeRelease(meta);

    u32 frame_w = 0;
    u32 frame_h = 0;
    frame->lpVtbl->GetSize(frame, &frame_w, &frame_h);

    if(disposal == 3)
    {
      CopyMemory(saved, canvas, canvas_bytes);
    }

    //- nb: decode the frame to RGBA and draw it onto the canvas
    Temp temp = temp_begin(arena);
    {
      u32 frame_bytes = frame_w * frame_h * 4;
      u8 *pixels = arena_push(temp.arena, frame_bytes);
      IWICFormatConverter *converter = NULL;
      b32 decoded = SUCCEEDED(factory->lpVtbl->CreateFormatConverter(factory, &converter)) &&
        SUCCEEDED(converter->lpVtbl->Initialize(converter, (IWICBitmapSource *)frame,
                                                &GUID_WICPixelFormat32bppRGBA,
                                                WICBitmapDitherTypeNone, NULL, 0.0f,
                                                WICBitmapPaletteTypeCustom)) &&
        SUCCEEDED(converter->lpVtbl->CopyPixels(converter, NULL, frame_w * 4, frame_bytes, pixels));
      SafeRelease(converter);

      // nb: GIF transparency is 1-bit, a pixel either replaces the canvas or leaves it alone
      for(u32 y = 0; decoded && y < frame_h && top + y < canvas_h; y += 1)
      {
        u32 *src = (u32 *)pixels + y * frame_w;
        u32 *dst = (u32 *)canvas + (top + y) * canvas_w + left;
        for(u32 x = 0; x < frame_w && left + x < canvas_w; x += 1)
        {
          if(src[x] >> 24)
          {
            dst[x] = src[x];
          }
        }
      }
    }
    temp_end(temp);
    frame->lpVtbl->Release(frame);

    //- nb: snapshot the canvas as this frame
    u32 n = result->frame_count;
    r_create_gpu_texture_mipped(device, arena, canvas_w, canvas_h, canvas, &result->textures[n], &result->views[n]);
    // nb: browsers bump near-zero delays (common in GIFs) to 100ms
    result->delays_ms[n] = (delay_cs < 2) ? 100 : delay_cs * 10;
    result->frame_count += 1;

    //- nb: dispose before the next frame
    if(disposal == 2)
    {
      // nb: restore to background, i.e. clear the frame's rect
      for(u32 y = top; y < top + frame_h && y < canvas_h; y += 1)
      {
        u32 *row = (u32 *)canvas + y * canvas_w;
        for(u32 x = left; x < left + frame_w && x < canvas_w; x += 1)
        {
          row[x] = 0;
        }
      }
    }
    else if(disposal == 3)
    {
      CopyMemory(canvas, saved, canvas_bytes);
    }
  }
  decoder->lpVtbl->Release(decoder);

  if(result->frame_count < 2)
  {
    view_anim_frames_free(result);
    return NULL;
  }

  *out_width  = canvas_w;
  *out_height = canvas_h;
  return result;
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
  view_init_threads(arena);
#endif
}

internal void
view_destroy()
{
  
#if THREADING_ENABLED
  view_destroy_threads();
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

internal void
view_draw()
{
  View_Image *img = view_get_current_image();
  if(img)
  {
    R_Handle texture = img->texture;
    if(img->anim)
    {
      texture = img->anim->frames[view_anim_frame(img->anim, NULL)];
    }

    //- nb: draw the image centered
    r_draw_quad(view_state->current_offset.x, view_state->current_offset.y,
                view_state->current_size.x, view_state->current_size.y,
                0, 0, 65535, 65535, 0xffffffff, texture);
#if 0    
    // constant buffer approach, probably way less efficient
    r_set_transform(view_state->offset.x, view_state->offset.y, view_state->scale, view_state->scale);
    r_draw_texture(view_state->current_image->texture, 0, 0);
    r_set_transform(0, 0, 1, 1);
#endif
  }
  view_strip_draw();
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
view_animate(double dt)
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

  f32 scroll_err = view_state->strip_target_scroll - view_state->strip_current_scroll;
  view_state->strip_current_scroll += scroll_err * blend;

  // nb: settling check
  f32 size_dist_sq   = vec2_dot(size_err, size_err);
  f32 offset_dist_sq = vec2_dot(offset_err, offset_err);

  // nb: settle within half a pixel, anything smaller isn't visible
  if(size_dist_sq < 0.25f && offset_dist_sq < 0.25f && fabsf(scroll_err) < 0.5f)
  {
    view_state->current_size   = view_state->target_size;
    view_state->current_offset = view_state->target_offset;
    view_state->strip_current_scroll = view_state->strip_target_scroll;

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
  // nb: fit into the area above the thumbnail strip
  const iVec2 win_size = (iVec2){r_state->width, Max((i32)r_state->height - VIEW_STRIP_HEIGHT, 1)};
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
    b32 pushed = view_push_work(view_state->thread_context->work_queue, idx, img->filename, 0, 0);
    if(pushed)
    {
      img->is_processing = 1;
      view_state->work_in_flight += 1;
    }
#else
    Temp temp = scratch_begin();
    u32 width;
    u32 height;
    void *pixels = view_load_file(temp.arena,
                                  view_state->wic_factory,
                                  img->filename,
                                  0,
                                  &width,
                                  &height);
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
view_load_thumb(u32 idx)
{
#if THREADING_ENABLED
  View_Image *img = &view_state->images[idx];
  if(img->thumb_loaded || img->thumb_processing || view_state->thumbs_in_flight >= VIEW_MAX_THUMBS_IN_FLIGHT)
  {
    return;
  }
  // nb: if the push fails the queue is full, view_strip_draw() retries next frame
  if(view_push_work(view_state->thread_context->work_queue, idx, img->filename, 1, 0))
  {
    img->thumb_processing = 1;
    view_state->thumbs_in_flight += 1;
    view_state->work_in_flight += 1;
  }
#else
  UNREFERENCED_PARAMETER(idx); // TODO(nb): thumbnails are only loaded with threading enabled
#endif
}

internal void
view_unload_image(u32 idx)
{
  View_Image *img = &view_state->images[idx];
  if(img->is_loaded == 1)
  {
    view_release_image_textures(img);
    img->texture = (R_Handle){0};
    img->anim = NULL; // NOTE(nb): the View_Anim arrays stay in dir_arena until the folder changes
    img->is_loaded = 0;
    img->is_processing = 0;
  }
}

// nb: releases the full image (every frame for animations), not the thumbnail
internal void
view_release_image_textures(View_Image *img)
{
  if(img->anim)
  {
    for(u32 i = 0; i < img->anim->frame_count; i += 1)
    {
      r_tex2d_release(img->anim->frames[i]);
    }
  }
  else
  {
    r_tex2d_release(img->texture);
  }
}

internal String8
view_strip_to_directory(String8 str)
{
  String8 result = str;
  
  if(str.size > 0)
  {
    Temp temp = scratch_begin();
    String16 arg16 = str16_from_8(temp.arena, str);
    DWORD attribs = GetFileAttributesW((WCHAR *)arg16.str);
    
    // Check if the path exists AND is NOT a directory
    if (attribs != INVALID_FILE_ATTRIBUTES && !(attribs & FILE_ATTRIBUTE_DIRECTORY))
    {
      // It's a file: strip the trailing filename to get the directory
      result = str8_strip_to_last_slash(str);
      
      // Clean up any trailing slash left behind (e.g. "C:/dir/" -> "C:/dir")
      if (result.size > 1 && (result.str[result.size - 1] == '/' || result.str[result.size - 1] == '\\'))
      {
        result.size -= 1;
      }
    }
    
    scratch_end(temp);
  }
  
  return result;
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
  // nb: invalidate queued and in-flight work for the old folder. Must happen under the
  // work queue lock and before dir_arena is cleared, since workers copy filenames from it.
  EnterCriticalSection(&view_state->thread_work_queue.critical_section);
  view_state->dir_generation += 1;
  LeaveCriticalSection(&view_state->thread_work_queue.critical_section);
  // nb: old jobs are now stale and are dropped without being counted down
  view_state->thumbs_in_flight = 0;
  view_state->work_in_flight   = 0;
#endif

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
  view_state->strip_current_scroll = 0;
  view_state->strip_target_scroll  = 0;
  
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

internal void *
view_load_file(Arena *arena, IWICImagingFactory *factory, String8 filename, u32 max_dim, u32 *out_width, u32 *out_height)
{
  String16 str16 = str16_from_8(arena, filename);
  
  // nb: create decoder
  IWICBitmapDecoder *decoder;
  HRESULT hr = factory->lpVtbl->CreateDecoderFromFilename(factory,
                                                          str16.str, 
                                                          NULL, 
                                                          GENERIC_READ, 
                                                          WICDecodeMetadataCacheOnDemand, 
                                                          &decoder);
  if(FAILED(hr))
  {
    return NULL;
  }
  
  // nb: get the first frame
  IWICBitmapFrameDecode *frame;
  hr = decoder->lpVtbl->GetFrame(decoder, 0, &frame);
  if(FAILED(hr))
  {
    decoder->lpVtbl->Release(decoder);
    return NULL;
  }

  // nb: convert to RGBA
  IWICFormatConverter *converter;
  factory->lpVtbl->CreateFormatConverter(factory, &converter);
  converter->lpVtbl->Initialize(converter,
                                (IWICBitmapSource*)frame,
                                &GUID_WICPixelFormat32bppRGBA,
                                WICBitmapDitherTypeNone,
                                NULL,
                                0.0f,
                                WICBitmapPaletteTypeCustom);

  u32 width;
  u32 height;
  converter->lpVtbl->GetSize(converter, &width, &height);
  IWICBitmapSource *source = (IWICBitmapSource *)converter;

  // nb: scale down to fit max_dim x max_dim, keeping the aspect ratio
  IWICBitmapScaler *scaler = NULL;
  IWICFormatConverter *scaled_converter = NULL;
  if(max_dim > 0 && (width > max_dim || height > max_dim))
  {
    f32 scale = Min((f32)max_dim / (f32)width, (f32)max_dim / (f32)height);
    u32 scaled_w = Max((u32)((f32)width  * scale + 0.5f), 1);
    u32 scaled_h = Max((u32)((f32)height * scale + 0.5f), 1);
    // NOTE(nb): the scaler doesn't keep the input format, it can output BGRA (red/blue swapped),
    // so convert its output back to RGBA.
    if(SUCCEEDED(factory->lpVtbl->CreateBitmapScaler(factory, &scaler)) &&
       SUCCEEDED(scaler->lpVtbl->Initialize(scaler, source, scaled_w, scaled_h, WICBitmapInterpolationModeFant)) &&
       SUCCEEDED(factory->lpVtbl->CreateFormatConverter(factory, &scaled_converter)) &&
       SUCCEEDED(scaled_converter->lpVtbl->Initialize(scaled_converter,
                                                      (IWICBitmapSource *)scaler,
                                                      &GUID_WICPixelFormat32bppRGBA,
                                                      WICBitmapDitherTypeNone,
                                                      NULL,
                                                      0.0f,
                                                      WICBitmapPaletteTypeCustom)))
    {
      source = (IWICBitmapSource *)scaled_converter;
      width  = scaled_w;
      height = scaled_h;
    }
  }

  // nb: copy pixels to buffer
  UINT stride = width * 4; // 4 bytes per pixel (RGBA)
  UINT buffer_size = stride * height;

  void *pixels = arena_push(arena, buffer_size);
  source->lpVtbl->CopyPixels(source,
                             NULL,
                             stride,
                             buffer_size,
                             (BYTE*)pixels);
  SafeRelease(scaled_converter);
  SafeRelease(scaler);
  if(out_width)
  {
    *out_width = width;
  }
  if(out_height)
  {
    *out_height = height;
  }
  converter->lpVtbl->Release(converter);
  frame->lpVtbl->Release(frame);
  decoder->lpVtbl->Release(decoder);
  return pixels;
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
  
  u32 prev_idx = view_state->image_idx;

  view_state->image_idx = idx;
  view_state->anim_start_qpc = view_now_qpc();
  view_load_image(idx);
  
  ////////////////////////////////
  //- nb: Evict images 
  // Unload images that are enough away to be of interest.
  
  // nb: clean up left side: [0, idx - VIEW_KEEP_COUNT)
  if(idx > VIEW_KEEP_COUNT)
  {
    u32 evict_end = idx - VIEW_KEEP_COUNT;
    
    // nb: determine how far back we need to sweep
    u32 evict_start;
    if(prev_idx > VIEW_KEEP_COUNT && prev_idx - VIEW_KEEP_COUNT < evict_end)
    {
      evict_start = prev_idx - VIEW_KEEP_COUNT;
    }
    else
    {
      if(evict_end > VIEW_KEEP_COUNT)
      {
        evict_start = evict_end - VIEW_KEEP_COUNT;
      }
      else
      {
        evict_start = 0;
      }
    }
    
    for (u32 i = evict_start; i < evict_end; i++)
    {
      view_unload_image(i);
    }
  }
  
  // nb: clean up right side: (idx + VIEW_KEEP_COUNT, image_count)
  u32 evict_right_start = idx + VIEW_KEEP_COUNT + 1;
  if(evict_right_start < view_state->image_count)
  {
    u32 evict_right_end = evict_right_start + VIEW_NEIGHBOR_COUNT + 1;
    if(evict_right_end > view_state->image_count)
    {
      evict_right_end = view_state->image_count;
    }
    
    for(u32 i = evict_right_start; i < evict_right_end; i++)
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
  
  view_strip_center_on_current();

  // NOTE(nb): we need to reset on every image swap but the first. As it stands, the main thread
  // also calls view_reset() in view_poll_result because by the time this current
  // function is called on program launch, threads have not been polled yet,
  // so the program isn't aware of the image dimensions.
  if(view_state->images[idx].is_loaded)
  {
    view_reset_image();
  }
}

internal iVec2
view_get_image_size(View_Image *img)
{
  R_Tex2D *tex2d = r_tex2d_from_handle(img->texture);
  return (iVec2){tex2d->width, tex2d->height};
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
view_pan(Vec2 vel)
{
  view_state->target_offset = vec2_add(view_state->target_offset, vel);
  view_state->is_animating = 1;
}

////////////////////////////////
//~ nb: Thumbnail strip

// nb: solid colored rect, samples the 3x3 white texels reserved in the first font atlas
internal void
view_draw_rect(f32 x, f32 y, f32 w, f32 h, u32 color)
{
  r_draw_quad(x, y, w, h, 127, 127, 127, 127, color, f_state->atlas->texture);
}

internal f32
view_strip_max_scroll()
{
  f32 content_w = (f32)(view_state->image_count * VIEW_THUMB_CELL + VIEW_THUMB_PAD);
  return Max(content_w - (f32)r_state->width, 0.0f);
}

internal void
view_strip_draw()
{
  if(view_state->image_count == 0)
  {
    return;
  }
  
  f32 strip_y = (f32)r_state->height - VIEW_STRIP_HEIGHT;
  f32 cell_y  = strip_y + VIEW_THUMB_PAD;
  f32 scroll  = view_state->strip_current_scroll;
  
  // nb: visible range [first, last)
  u32 first = (u32)(Max(scroll - VIEW_THUMB_PAD, 0.0f) / VIEW_THUMB_CELL);
  u32 last  = (u32)((scroll + (f32)r_state->width) / VIEW_THUMB_CELL) + 1;
  last = Min(last, view_state->image_count);
  
  //- nb: background, selection outline and placeholders. Drawn in one pass so they share a batch.
  view_draw_rect(0, strip_y, (f32)r_state->width, VIEW_STRIP_HEIGHT, 0xf0141414);
  for(u32 idx = first; idx < last; idx += 1)
  {
    f32 cell_x = floorf(VIEW_THUMB_PAD + (f32)(idx * VIEW_THUMB_CELL) - scroll);
    if(idx == view_state->image_idx)
    {
      view_draw_rect(cell_x - 2, cell_y - 2, VIEW_THUMB_SIZE + 4, VIEW_THUMB_SIZE + 4, 0xffffffff);
    }
    view_draw_rect(cell_x, cell_y, VIEW_THUMB_SIZE, VIEW_THUMB_SIZE, 0xff2a2a2a);
  }
  
  //- nb: thumbnails, centered in their cell at 1:1 so point sampling stays crisp
  for(u32 idx = first; idx < last; idx += 1)
  {
    View_Image *img = &view_state->images[idx];
    if(!img->thumb_loaded)
    {
      view_load_thumb(idx);
      continue;
    }
    f32 cell_x = floorf(VIEW_THUMB_PAD + (f32)(idx * VIEW_THUMB_CELL) - scroll);
    f32 x = cell_x + floorf((VIEW_THUMB_SIZE - img->thumb_size.x) * 0.5f);
    f32 y = cell_y + floorf((VIEW_THUMB_SIZE - img->thumb_size.y) * 0.5f);
    u32 color = (idx == view_state->image_idx) ? 0xffffffff : 0xffa0a0a0; // nb: dim the others
    r_draw_quad(x, y, img->thumb_size.x, img->thumb_size.y, 0, 0, 65535, 65535, color, img->thumb);
  }
}

internal b32
view_strip_contains(iVec2 pos)
{
  return view_state->image_count > 0 && pos.y >= (i32)r_state->height - VIEW_STRIP_HEIGHT;
}

internal void
view_strip_scroll(i16 delta)
{
  // nb: one wheel notch scrolls three thumbnails, wheel up scrolls left
  f32 target = view_state->strip_target_scroll - ((f32)delta / WHEEL_DELTA) * VIEW_THUMB_CELL * 3;
  view_state->strip_target_scroll = Clamp(0.0f, target, view_strip_max_scroll());
  view_state->is_animating = 1;
}

internal void
view_strip_click(iVec2 pos)
{
  f32 x = (f32)pos.x + view_state->strip_current_scroll - VIEW_THUMB_PAD;
  if(x < 0.0f)
  {
    return;
  }
  u32 idx = (u32)(x / VIEW_THUMB_CELL);
  
  // nb: ignore clicks in the gap between thumbnails
  b32 on_thumb = x - (f32)(idx * VIEW_THUMB_CELL) < VIEW_THUMB_SIZE;
  if(on_thumb && idx < view_state->image_count && idx != view_state->image_idx)
  {
    view_set_image(idx);
  }
}

internal void
view_strip_center_on_current()
{
  f32 thumb_center = VIEW_THUMB_PAD + (f32)(view_state->image_idx * VIEW_THUMB_CELL) + VIEW_THUMB_SIZE * 0.5f;
  view_state->strip_target_scroll = Clamp(0.0f, thumb_center - (f32)r_state->width * 0.5f, view_strip_max_scroll());
  view_state->is_animating = 1;
}
