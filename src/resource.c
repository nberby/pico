#include "resource.h"

#pragma comment(lib, "windowscodecs")

internal void
res_init()
{
  Arena *arena = arena_alloc();
  res_state = arena_push(arena, sizeof(RES_State));
  res_state->arena = arena;
  
  HRESULT hr = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
  hr = CoCreateInstance(&CLSID_WICImagingFactory2, 
                        NULL, 
                        CLSCTX_INPROC_SERVER, 
                        &IID_IWICImagingFactory,
                        (void**)&res_state->wic_factory);
}

internal void
res_destroy()
{
  SAFE_RELEASE(res_state->wic_factory);
  CoUninitialize();
  arena_release(res_state->arena);
}

internal String8List
res_get_files_in_directory(Arena *arena)
{
  String8List result = {0};
  WIN32_FIND_DATAW find_data;
  HANDLE find_handle = FindFirstFileW(L"*", &find_data);
  do
  {
    // nb: skip directory heading ('.' and '..')
    if(find_data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) 
    {
      continue;
    }
    u32 len = wcslen(find_data.cFileName);
    String8 string8 = str8_from_16_cstr(arena, find_data.cFileName, len);
    str8_list_push(res_state->arena, &result, string8);
  }while (FindNextFileW(find_handle, &find_data) != 0);
  
  FindClose(find_handle);
  res_filter_images(result);
  return result;
}

internal String8List
res_filter_images(String8List list)
{
  String8List result = {0};
  
  // nb: accepted files
  String8 extentions[] =
  {
    String(".png"),
    String(".jpeg"),
    String(".jpg"),
    String(".bmp"),
    String(".tiff"),
    String(".ico"),
    String(".gif"),
  };
  
  String8Node *node = list.first;
  while(node)
  {
    OutputDebugString(node->string.str);
    OutputDebugString("\n");
    node = node->next;
  }
  
  
  return result;
}

internal R_Handle
res_load_image_from_file(u16 *filename)
{
  // TODO(nb): error checking
  HRESULT hr = S_OK;
  
  // nb: create decoder
  IWICBitmapDecoder *decoder;
  hr = res_state->wic_factory->lpVtbl->CreateDecoderFromFilename(res_state->wic_factory,
                                                                 filename, 
                                                                 NULL, 
                                                                 GENERIC_READ, 
                                                                 WICDecodeMetadataCacheOnDemand, 
                                                                 &decoder);
  if(FAILED(hr))
    return r_handle_from_tex2d(&r_tex2d_nil);
  
  
  // nb: get the first frame
  IWICBitmapFrameDecode *frame;
  hr = decoder->lpVtbl->GetFrame(decoder, 0, &frame);
  
  // nb: convert to RGBA
  IWICFormatConverter *converter;
  hr = res_state->wic_factory->lpVtbl->CreateFormatConverter(res_state->wic_factory,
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
  
  Temp temp = temp_begin(res_state->arena);
  u64 arena_pos = r_state->arena->pos;
  void *pixels = arena_push(res_state->arena, buffer_size);
  hr = converter->lpVtbl->CopyPixels(converter, 
                                     NULL,
                                     stride, 
                                     buffer_size, 
                                     (BYTE*)pixels);
  
  R_Handle handle = r_tex2d_alloc(width, height, pixels);
  
  converter->lpVtbl->Release(converter);
  frame->lpVtbl->Release(frame);
  decoder->lpVtbl->Release(decoder);
  
  temp_end(temp);
  
  return handle;
}