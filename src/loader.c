#include "loader.h"

#pragma comment(lib, "windowscodecs")

internal void
l_init()
{
  Arena *arena = arena_alloc();
  l_state = arena_push(arena, sizeof(L_State));
  l_state->arena = arena;
  l_create_wic();
}

internal void
l_destroy()
{
  SAFE_RELEASE(l_state->wic_factory);
  CoUninitialize();
  arena_release(l_state->arena);
}

internal void
l_create_wic()
{
  HRESULT hr = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
  hr = CoCreateInstance(&CLSID_WICImagingFactory2, 
                        NULL, 
                        CLSCTX_INPROC_SERVER, 
                        &IID_IWICImagingFactory,
                        (void**)&l_state->wic_factory);
}

internal R_Handle
l_load_image_from_file(String16 filename)
{
  // TODO(nb): error checking
  HRESULT hr = S_OK;
  
  // nb: create decoder
  IWICBitmapDecoder *decoder;
  hr = l_state->wic_factory->lpVtbl->CreateDecoderFromFilename(l_state->wic_factory,
                                                               filename.str, 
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
  hr = l_state->wic_factory->lpVtbl->CreateFormatConverter(l_state->wic_factory,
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
  
  Temp temp = temp_begin(l_state->arena);
  u64 arena_pos = r_state->arena->pos;
  void *pixels = arena_push(l_state->arena, buffer_size);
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