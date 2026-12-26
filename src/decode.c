#include "decode.h"

#pragma comment(lib, "windowscodecs")

internal void *
decode_image(Arena *arena, IWICImagingFactory *factory, String8 filename, u32 max_dim, u32 *out_width, u32 *out_height,
             u32 *out_source_width, u32 *out_source_height)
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

  // nb: before scaling, so thumbnails can tell how big the real image is
  if(out_source_width)
  {
    *out_source_width = width;
  }
  if(out_source_height)
  {
    *out_source_height = height;
  }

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

////////////////////////////////
//~ nb: GIF

// nb: reads an integer metadata field, e.g. L"/imgdesc/Left"
internal u32
decode_wic_meta_u32(IWICMetadataQueryReader *reader, WCHAR *name, u32 fallback)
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
decode_anim_frames_free(Decode_AnimFrames *frames)
{
  for(u32 i = 0; i < frames->frame_count; i += 1)
  {
    SafeRelease(frames->views[i]);
    SafeRelease(frames->textures[i]);
  }
  HeapFree(GetProcessHeap(), 0, frames);
}

// nb: Composites every frame onto the logical screen, since GIF frames are often just
// the sub-rectangle that changed, and creates one GPU texture per composited frame.
internal Decode_AnimFrames *
decode_gif(Arena *arena, IWICImagingFactory *factory, ID3D11Device3 *device, String8 filename, u32 *out_width, u32 *out_height)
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
  u32 canvas_w = decode_wic_meta_u32(global_meta, L"/logscrdesc/Width",  0);
  u32 canvas_h = decode_wic_meta_u32(global_meta, L"/logscrdesc/Height", 0);
  SafeRelease(global_meta);

  u64 canvas_bytes = (u64)canvas_w * canvas_h * 4;
  u64 frame_vram   = canvas_bytes * 4 / 3; // nb: + mip chain
  u32 max_frames   = canvas_bytes ? (u32)Min(frame_count, DECODE_GIF_MAX_BYTES / frame_vram) : 0;
  if(max_frames < 2)
  {
    decoder->lpVtbl->Release(decoder);
    return NULL;
  }

  //- nb: one allocation for the struct and its three arrays
  u64 alloc_size = sizeof(Decode_AnimFrames) + max_frames * (sizeof(ID3D11Texture2D *) +
                                                             sizeof(ID3D11ShaderResourceView *) +
                                                             sizeof(u32));
  Decode_AnimFrames *result = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, alloc_size);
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
    u32 left     = decode_wic_meta_u32(meta, L"/imgdesc/Left",       0);
    u32 top      = decode_wic_meta_u32(meta, L"/imgdesc/Top",        0);
    u32 delay_cs = decode_wic_meta_u32(meta, L"/grctlext/Delay",     0);
    u32 disposal = decode_wic_meta_u32(meta, L"/grctlext/Disposal",  0);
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
    decode_anim_frames_free(result);
    return NULL;
  }

  *out_width  = canvas_w;
  *out_height = canvas_h;
  return result;
}
