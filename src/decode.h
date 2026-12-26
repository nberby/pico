/* date = October 17th 2026 */

#ifndef DECODE_H
#define DECODE_H

////////////////////////////////
//~ nb: Decode
// Image files to pixels (or GPU textures, for GIFs) through WIC. No global state, so
// everything here is safe to call from worker threads, each with its own WIC factory.

#include <wincodec.h>

#define DECODE_GIF_MAX_BYTES (256ull * 1024 * 1024) // nb: VRAM budget per GIF, later frames are dropped

// nb: decoded GIF frames, one fully composited canvas per frame. One heap allocation,
// since it's made on a worker thread and freed on the main thread.
typedef struct Decode_AnimFrames Decode_AnimFrames;
struct Decode_AnimFrames
{
  ID3D11Texture2D          **textures;
  ID3D11ShaderResourceView **views;
  u32                       *delays_ms;
  u32                        frame_count;
};

// nb: RGBA pixels in arena, NULL on failure. max_dim > 0 scales the image down to fit
// a max_dim x max_dim box while decoding. out_width/height is the decoded (maybe scaled)
// size, out_source_width/height the size of the image in the file. Both optional.
internal void *decode_image(Arena *arena, IWICImagingFactory *factory, String8 filename, u32 max_dim, u32 *out_width, u32 *out_height,
                            u32 *out_source_width, u32 *out_source_height);

// nb: every frame of an animated GIF as a mipmapped texture. NULL for single-frame or
// broken GIFs, so the caller can fall back to decode_image().
internal Decode_AnimFrames *decode_gif(Arena *arena, IWICImagingFactory *factory, ID3D11Device3 *device, String8 filename, u32 *out_width, u32 *out_height);
internal void decode_anim_frames_free(Decode_AnimFrames *frames);

internal u32 decode_wic_meta_u32(IWICMetadataQueryReader *reader, WCHAR *name, u32 fallback);

#endif //DECODE_H
