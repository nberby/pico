#include "gallery.h"

#pragma comment(lib, "windowscodecs")

////////////////////////////////
//~ nb:Threading

#if THREADING_ENABLED
static __declspec(thread) Arena *local_arena = 0;
static __declspec(thread) IWICImagingFactory *local_wic_factory = 0;
static HANDLE threads[GAL_NUM_THREADS];

void
gal_init_threads()
{
  GAL_ThreadContext *thread_context = arena_push(gal_state->arena, sizeof(GAL_ThreadContext));
  thread_context->device = r_state->device;
  
  InitializeCriticalSectionAndSpinCount(&gal_state->thread_work_queue.critical_section,   4000);
  InitializeCriticalSectionAndSpinCount(&gal_state->thread_result_queue.critical_section, 4000);
  
  thread_context->work_queue   = &gal_state->thread_work_queue;
  thread_context->result_queue = &gal_state->thread_result_queue;
  
  thread_context->work_queue->semaphore = CreateSemaphore(NULL,
                                                          0,
                                                          GAL_THREAD_QUEUE_CAPACITY,
                                                          NULL);
  gal_state->thread_context = thread_context;
  
  for(u32 i = 0; i < GAL_NUM_THREADS; i += 1)
  {
    threads[i] = CreateThread(NULL, 0, gal_thread_proc, thread_context, 0, NULL);
  }
}

void
gal_destroy_threads()
{
  
  // nb: send a poison pill to all threads
  for(u32 i = 0; i < GAL_NUM_THREADS; i += 1)
  {
    gal_push_work(gal_state->thread_context->work_queue, 0, String(""), 1);
  }
  
  // nb: wait for threads and close theem
  WaitForMultipleObjects(GAL_NUM_THREADS, threads, TRUE, INFINITE);
  for(u32 i = 0; i < GAL_NUM_THREADS; i += 1)
  {
    CloseHandle(threads[i]);
  }
  OutputDebugString("[Info] Killed all threads\n");
  
  // nb: Free the remaining textures that have been fetched by the threads.
  // This is essentially a lite version of gal_poll_result that does not
  // allocate memory for a Tex2D. We just want to destroy the D3D11
  // texture data.
  GAL_ThreadResultQueue *queue = gal_state->thread_context->result_queue;
  while(queue->head != queue->tail) 
  {
    GAL_ThreadWorkResult res = queue->items[queue->head % GAL_THREAD_QUEUE_CAPACITY];
    GAL_Image *img = &gal_state->images[res.idx];
    img->is_loaded = 0;
    img->is_processing = 0;
    SAFE_RELEASE(res.texture);
    SAFE_RELEASE(res.view);
    queue->head++;
  }
}

DWORD WINAPI 
gal_thread_proc(LPVOID *param)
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
  GAL_ThreadContext *ctx = (GAL_ThreadContext*)param;
  for(;;)
  {
    arena_clear(local_arena);
    WaitForSingleObject(ctx->work_queue->semaphore, INFINITE);
    
    //- nb: pop work item
    GAL_ThreadWorkItem item;
    EnterCriticalSection(&ctx->work_queue->critical_section);
    item = ctx->work_queue->items[ctx->work_queue->head % GAL_THREAD_QUEUE_CAPACITY];
    ctx->work_queue->head++;
    LeaveCriticalSection(&ctx->work_queue->critical_section);
    
    // nb: kill thread
    if(item.should_kill != 0)
    {
      break;
    }
    
    GAL_ThreadWorkResult result = {0};
    result.idx = item.idx;
    
    
    ////////////////////////////////
    String16 str16 = str16_from_8(local_arena, item.filename);
    u32 width;
    u32 height;
    void *pixels = gal_wic_load(local_arena, local_wic_factory, item.filename, &width, &height);
    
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
    ctx->result_queue->items[ctx->result_queue->tail % GAL_THREAD_QUEUE_CAPACITY] = result;
    ctx->result_queue->tail++;
    LeaveCriticalSection(&ctx->result_queue->critical_section);
  }
  
  //OutputDebugString("[Thread] Killing thread\n");
  SAFE_RELEASE(local_wic_factory);
  arena_release(local_arena);
  CoUninitialize();
  return 0;
}

void gal_push_work(GAL_ThreadWorkQueue *queue, u32 idx, String8 filename, b32 should_kill)
{
  EnterCriticalSection(&queue->critical_section);
  GAL_ThreadWorkItem* item = &queue->items[queue->tail % GAL_THREAD_QUEUE_CAPACITY];
  item->idx = idx;
  item->should_kill = should_kill;
  item->filename = filename; 
  queue->tail++;
  LeaveCriticalSection(&queue->critical_section);
  ReleaseSemaphore(queue->semaphore, 1, NULL);
}

void gal_poll_result(GAL_ThreadResultQueue *queue)
{
  EnterCriticalSection(&queue->critical_section);
  while(queue->head != queue->tail) 
  {
    GAL_ThreadWorkResult res = queue->items[queue->head % GAL_THREAD_QUEUE_CAPACITY];
    u32 idx = res.idx;
    
    // nb: get a texture pointer from the pool
    R_Tex2D *texture = r_get_first_free_tex2d(r_state->arena);
    
    texture->width  = res.width;
    texture->height = res.height;
    texture->texture = res.texture;
    texture->view = res.view;
    
    R_Handle handle = r_handle_from_tex2d(texture);
    GAL_Image *img = &gal_state->images[idx];
    img->texture = handle;
    img->is_loaded = 1;
    img->is_processing = 0;
    img->size = (Vec2){(f32)res.width, (f32)res.height};
    
    
    // NOTE(nb): We need this to set the canvas on the first load.
    if(gal_state->image_idx == idx)
    {
      gal_reset();
    }
    
    queue->head++;
  }
  LeaveCriticalSection(&queue->critical_section);
}
#endif


////////////////////////////////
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
  
#if THREADING_ENABLED
  gal_init_threads();
#endif
}

internal void
gal_destroy()
{
  
#if THREADING_ENABLED
  gal_destroy_threads();
#endif
  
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
    //- nb: draw the image centered
    R_Tex2D *tex2d = r_tex2d_from_handle(img->texture);
    InstanceData instance_data = 
    {
      {gal_state->current_offset.x, gal_state->current_offset.y}, 
      {gal_state->current_size.x, gal_state->current_size.y}, 
      R_UV_FULL,
      {0xffffffff}
    };
    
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
  GAL_Image *img = &gal_state->images[idx];
  if(img->is_loaded == 0 && img->is_processing == 0)
  {
#if THREADING_ENABLED
    img->is_processing = 1;
    gal_push_work(gal_state->thread_context->work_queue, idx, img->filename, 0);
#else
    img.texture = gal_image_from_file_raw(r_state->arena, img-?filename);
    R_Tex2D *tex2d = r_tex2d_from_handle(img.texture);
    img->size = (Vec2){(f32)tex2d->width, (f32)tex2d->height};
    img->is_loaded = 1;
    // TODO(nb): this is multithreaded only actually
    img->is_processing = 0;
#endif
  }
}

internal void
gal_get_images_in_directory()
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
    String8 string8 = str8_from_16_cstr(gal_state->arena, find_data.cFileName, len);
    
    //- nb: filter images
    for(u32 i = 0; i < ArraySize(extensions); i+=1)
    {
      if(str8_ends_with(string8, extensions[i], 1))
      {
        str8_list_push(gal_state->arena, &list, string8);
        break;
      }
    }
    
  }while (FindNextFileW(find_handle, &find_data) != 0);
  
  
  //- nb: load images
  // TODO(nb): dont load every image, load adjacent images only
  gal_state->images = arena_push_zero(gal_state->arena, sizeof(GAL_Image) * list.count);
  gal_state->image_count = (u32)list.count;
  
  // Populate images
  u32 image_idx = 0;
  String8Node *node = list.first;
  for(; image_idx < gal_state->image_count; image_idx += 1)
  {
    GAL_Image img  = {0};
    img.filename = node->string;
    gal_state->images[image_idx] = img;
    node = node->next;
  }
  
  FindClose(find_handle);
}

internal void *
gal_wic_load(Arena *arena, IWICImagingFactory *factory, String8 filename, u32 *out_width, u32 *out_height)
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
gal_image_from_file_raw(Arena *arena, String8 filename)
{
  // TODO(nb): error checking
  HRESULT hr = S_OK;
  
  Temp temp = scratch_begin();
  u32 width, height;
  void *pixels = gal_wic_load(temp.arena, gal_state->wic_factory, filename, &width, &height);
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
gal_set_image(u32 idx)
{
  if(idx > gal_state->image_count - 1)
  {
    OutputDebugString("[Warning] gal_set_image(): Invalid image index given, defaulting to 0\n");
    idx = 0;
  }
  gal_state->image_idx = idx;
  gal_load_image(idx);
  
  // TODO(nb): load neighboring images
  
  // nb: right 
  for(u32 i = 1; i <= GAL_NEIGHBOR_COUNT; i++)
  {
    u32 neighbor_idx = idx + i;
    if(neighbor_idx == gal_state->image_count)
    {
      break;
    }
    gal_load_image(neighbor_idx);
  }
  
  // nb: left
  if(idx > 0)
  {
    for(u32 i = 1; i <= GAL_NEIGHBOR_COUNT; i++)
    {
      if(i > idx)
      {
        break;
      }
      u32 neighbor_idx = idx - i;
      gal_load_image(neighbor_idx);
    }
  }
  
  // NOTE(nb): we need to reset on every image swap but the first. As it stands, the main thread
  // also calls gal_reset() in gal_poll_result because by the time this current
  // function is called on program launch, threads have not been polled yet,
  // so the program isn't aware of the image dimensions.
  if(gal_state->images[idx].is_loaded)
  {
    gal_reset();
  }
}

internal iVec2
gal_get_image_size(GAL_Image *img)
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
    gal_set_image(gal_state->image_idx);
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
    gal_set_image(gal_state->image_idx);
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
