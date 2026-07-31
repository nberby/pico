#include "view.h"

#pragma comment(lib, "windowscodecs")

////////////////////////////////
//~ nb:Threading

#if THREADING_ENABLED
global __declspec(thread) Arena *local_arena = 0;
global __declspec(thread) IWICImagingFactory *local_wic_factory = 0;
global HANDLE threads[VIEW_NUM_THREADS];

void
view_init_threads()
{
  AssertPow2(VIEW_THREAD_QUEUE_CAPACITY);
  Assert(VIEW_THREAD_QUEUE_CAPACITY > VIEW_NEIGHBOR_COUNT);
  
  View_ThreadContext *thread_context = arena_push(view_state->arena, sizeof(View_ThreadContext));
  thread_context->device = r_state->device;
  
  InitializeCriticalSectionAndSpinCount(&view_state->thread_work_queue.critical_section,   4000);
  InitializeCriticalSectionAndSpinCount(&view_state->thread_result_queue.critical_section, 4000);
  
  thread_context->work_queue   = &view_state->thread_work_queue;
  thread_context->result_queue = &view_state->thread_result_queue;
  
  thread_context->work_queue->semaphore = CreateSemaphore(NULL,
                                                          0,
                                                          VIEW_THREAD_QUEUE_CAPACITY,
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
    view_push_work(view_state->thread_context->work_queue, 0, String(""), 1);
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
    View_Image *img = &view_state->images[res.idx];
    img->is_loaded = 0;
    img->is_processing = 0;
    SAFE_RELEASE(res.texture);
    SAFE_RELEASE(res.view);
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
    EnterCriticalSection(&ctx->work_queue->critical_section);
    item = ctx->work_queue->items[IndexMask(ctx->work_queue->head, VIEW_THREAD_QUEUE_CAPACITY)];
    ctx->work_queue->head++;
    LeaveCriticalSection(&ctx->work_queue->critical_section);
    
    // nb: kill thread
    if(item.should_kill != 0)
    {
      break;
    }
    
    View_ThreadWorkResult result = {0};
    result.idx = item.idx;
    
    ////////////////////////////////
    String16 str16 = str16_from_8(local_arena, item.filename);
    u32 width;
    u32 height;
    void *pixels = view_wic_load(local_arena, local_wic_factory, item.filename, &width, &height);
    
    D3D11_SUBRESOURCE_DATA initial_data = {0};
    {
      initial_data.pSysMem = pixels;
      initial_data.SysMemPitch = width * 4;
      // TODO(nb): more formats?
      //initial_data->SysMemPitch = r_tex2d_format_bytes_per_pixel_table[format] * size.x;
    }
    
    //- nb: create texture
    D3D11_TEXTURE2D_DESC texture_desc = {0};
    {
      texture_desc.Width              = width;
      texture_desc.Height             = height;
      texture_desc.MipLevels          = 1;
      texture_desc.ArraySize          = 1;
      texture_desc.Format             = DXGI_FORMAT_R8G8B8A8_UNORM;
      texture_desc.SampleDesc.Count   = 1;
      texture_desc.Usage              = D3D11_USAGE_DEFAULT;
      texture_desc.BindFlags          = D3D11_BIND_SHADER_RESOURCE;
    }
    
    ctx->device->lpVtbl->CreateTexture2D(ctx->device, &texture_desc, &initial_data, &result.texture);
    ctx->device->lpVtbl->CreateShaderResourceView(ctx->device, 
                                                  (ID3D11Resource *)result.texture, 
                                                  0, 
                                                  &result.view);
    
    // TODO(nb): add more info: format, resource kind etc
    
    result.width = width;
    result.height = height;
    ////////////////////////////////
    
    char buffer[64];
    sprintf_s(buffer, 128, "[Thread] Loading index %d\n", item.idx);
    OutputDebugString(buffer);
    
    //- nb: push to result queue
    EnterCriticalSection(&ctx->result_queue->critical_section);
    ctx->result_queue->items[IndexMask(ctx->result_queue->tail, VIEW_THREAD_QUEUE_CAPACITY)] = result;
    ctx->result_queue->tail++;
    LeaveCriticalSection(&ctx->result_queue->critical_section);
  }
  
  SAFE_RELEASE(local_wic_factory);
  arena_release(local_arena);
  CoUninitialize();
  return 0;
}

b32
view_push_work(View_ThreadWorkQueue *queue, u32 idx, String8 filename, b32 should_kill)
{
  EnterCriticalSection(&queue->critical_section);
  // nb: return 0 if the queue is full
  if((queue->tail - queue->head) >= VIEW_THREAD_QUEUE_CAPACITY) 
  {
    LeaveCriticalSection(&queue->critical_section);
    return 0;
  }
  
  View_ThreadWorkItem* item = &queue->items[IndexMask(queue->tail, VIEW_THREAD_QUEUE_CAPACITY)];
  u32 size = sizeof(View_ThreadWorkItem);
  u32 size2 = sizeof(View_ThreadWorkResult);
  queue->tail++;
  item->idx = idx;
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
    
    // nb: get a texture pointer from the pool
    R_Tex2D *texture = r_get_first_free_tex2d(r_state->arena);
    
    texture->width  = res.width;
    texture->height = res.height;
    texture->texture = res.texture;
    texture->view = res.view;
    
    R_Handle handle = r_handle_from_tex2d(texture);
    View_Image *img = &view_state->images[idx];
    img->texture = handle;
    img->is_loaded = 1;
    img->is_processing = 0;
    img->size = (Vec2){(f32)res.width, (f32)res.height};
    
    
    // NOTE(nb): We need this to set the canvas on the first load.
    if(view_state->image_idx == idx)
    {
      view_reset();
    }
    
    queue->head++;
  }
  LeaveCriticalSection(&queue->critical_section);
}
#endif


////////////////////////////////
internal void
view_init()
{
  Arena *arena = arena_alloc();
  view_state = arena_push(arena, sizeof(View_State));
  view_state->arena = arena;
  
  HRESULT hr = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
  hr = CoCreateInstance(&CLSID_WICImagingFactory2, 
                        NULL, 
                        CLSCTX_INPROC_SERVER, 
                        &IID_IWICImagingFactory,
                        (void**)&view_state->wic_factory);
  
#if THREADING_ENABLED
  view_init_threads();
#endif
}

internal void
view_destroy()
{
  
#if THREADING_ENABLED
  view_destroy_threads();
#endif
  
  SAFE_RELEASE(view_state->wic_factory);
  CoUninitialize();
  
  for(u32 idx = 0; idx < view_state->image_count; idx += 1)
  {
    if(view_state->images[idx].is_loaded == 1)
    {
      r_tex2d_release(view_state->images[idx].texture);
    }
  }
  
  arena_release(view_state->arena);
}

internal void
view_draw()
{
  View_Image *img = view_get_current_image();
  if(img)
  {
    //- nb: draw the image centered
    R_Tex2D *tex2d = r_tex2d_from_handle(img->texture);
    InstanceData instance_data = 
    {
      {view_state->current_offset.x, view_state->current_offset.y}, 
      {view_state->current_size.x, view_state->current_size.y}, 
      R_UV_FULL,
      {0xffffffff}
    };
    
    r_submit_batch(&instance_data, 1, img->texture);
#if 0    
    // constant buffer approach, probably way less efficient
    r_set_transform(view_state->offset.x, view_state->offset.y, view_state->scale, view_state->scale);
    r_draw_texture(view_state->current_image->texture, 0, 0);
    r_set_transform(0, 0, 1, 1);
#endif
  }
}

internal void
view_animate(double dt)
{
  f32 decay_rate = 15.0f;
  f32 blend = 1.0f -expf(-decay_rate * (float)dt);
  
  
  // nb: error vectors
  Vec2 size_err   = vec2_sub(view_state->target_size,   view_state->current_size);
  Vec2 offset_err = vec2_sub(view_state->target_offset, view_state->current_offset);
  
  // TODO(nb): these get stuck on high zoom levels due to some float math issues,
  // resulting in is_animating not getting toggled off
  
  // nb: step vectors forward
  view_state->current_size   = vec2_add(view_state->current_size,   vec2_scale(size_err, blend));
  view_state->current_offset = vec2_add(view_state->current_offset, vec2_scale(offset_err, blend));
  
  // nb: settling check
  f32 size_dist_sq   = vec2_dot(size_err, size_err);
  f32 offset_dist_sq = vec2_dot(offset_err, offset_err);
  
  if(size_dist_sq < 0.01f && offset_dist_sq < 0.01f)
  {
    view_state->current_size   = view_state->target_size;
    view_state->current_offset = view_state->target_offset;
    
    view_state->is_animating = 0; 
  }
  
  return;
}

internal void
view_reset()
{
  View_Image *img = view_get_current_image();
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
  //view_state->current_size = view_state->target_size;
  view_state->is_animating = 1;
}

internal void
view_load_image(u32 idx)
{
  View_Image *img = &view_state->images[idx];
  if(img->is_loaded == 0 && img->is_processing == 0)
  {
#if THREADING_ENABLED
    b32 pushed = view_push_work(view_state->thread_context->work_queue, idx, img->filename, 0);
    if(pushed)
    {
      img->is_processing = 1;
    }
#else
    img->texture = view_image_from_file_raw(r_state->arena, img->filename);
    R_Tex2D *tex2d = r_tex2d_from_handle(img->texture);
    img->size = (Vec2){(f32)tex2d->width, (f32)tex2d->height};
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
    OutputDebugString("Unloading picture\n");
    r_tex2d_release(img->texture);
    img->texture = (R_Handle){0};
    img->is_loaded = 0;
    img->is_processing = 0;
  }
}

internal void
view_get_images_in_directory()
{
  String8List list = {0};
  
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
    String8 string8 = str8_from_16_cstr(view_state->arena, find_data.cFileName, len);
    
    //- nb: filter images
    for(u32 i = 0; i < ArraySize(extensions); i+=1)
    {
      if(str8_ends_with(string8, extensions[i], 1))
      {
        str8_list_push(view_state->arena, &list, string8);
        break;
      }
    }
    
  }while (FindNextFileW(find_handle, &find_data) != 0);
  
  
  //- nb: load images
  // TODO(nb): dont load every image, load adjacent images only
  view_state->images = arena_push_zero(view_state->arena, sizeof(View_Image) * list.count);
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
  
  FindClose(find_handle);
}

internal void *
view_wic_load(Arena *arena, IWICImagingFactory *factory, String8 filename, u32 *out_width, u32 *out_height)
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
  decoder->lpVtbl->GetFrame(decoder, 0, &frame);
  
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
  
  // nb: copy pixels to buffer
  u32 width; 
  u32 height;
  converter->lpVtbl->GetSize(converter, &width, &height);
  
  UINT stride = width * 4; // 4 bytes per pixel (RGBA)
  UINT buffer_size = stride * height;
  
  void *pixels = arena_push(arena, buffer_size);
  converter->lpVtbl->CopyPixels(converter, 
                                NULL,
                                stride, 
                                buffer_size, 
                                (BYTE*)pixels);
  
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

// nb: returns the raw handle to the image
internal R_Handle
view_image_from_file_raw(Arena *arena, String8 filename)
{
  // TODO(nb): error checking
  HRESULT hr = S_OK;
  
  Temp temp = scratch_begin();
  u32 width, height;
  void *pixels = view_wic_load(temp.arena, view_state->wic_factory, filename, &width, &height);
  if(!pixels)
  {
    temp_end(temp);
    return r_handle_from_tex2d(&r_tex2d_nil);
  }
  R_Handle handle = r_tex2d_alloc(arena, width, height, pixels);
  temp_end(temp);
  
  return handle;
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
      if(evict_end > VIEW_NEIGHBOR_COUNT)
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
  
  // NOTE(nb): we need to reset on every image swap but the first. As it stands, the main thread
  // also calls view_reset() in view_poll_result because by the time this current
  // function is called on program launch, threads have not been polled yet,
  // so the program isn't aware of the image dimensions.
  if(view_state->images[idx].is_loaded)
  {
    view_reset();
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
  if(view_state->images)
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
