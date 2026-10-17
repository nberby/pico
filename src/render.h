/* date = July 8th 2026 7:55 am */

#ifndef RENDER_H
#define RENDER_H

#include <d3d11_3.h>

// nb: vertex shader constant buffer, maps pixel coordinates to clip space
typedef struct R_TransformCB R_TransformCB;
struct R_TransformCB
{
  Mat4 transform;
};

typedef struct R_Vertex R_Vertex;
struct R_Vertex
{
  Vec3 pos;
  Vec3 tex;
};

#pragma pack(push, 1)
typedef struct R_QuadInstance R_QuadInstance;
struct R_QuadInstance
{
  Vec2 ipos;       // NOTE(nb):  instance position in pixels
  Vec2 isize;      // NOTE(nb): size in pixels, scales the quad
  u16 iuv_rect[4]; // NOTE(nb): UV rect
  u32 iuv_col;     // NOTE(nb): color 0xAABBGGRR
  f32 iradius;     // NOTE(nb):  radius
};
#pragma pack(pop)

typedef enum R_SamplerKind
{
  R_SamplerKind_Mip,    // nb: trilinear when shrinking, nearest when enlarging (default)
  R_SamplerKind_Linear,
  R_SamplerKind_Point,
  R_SamplerKind_COUNT
} R_SamplerKind;

global String8 r_sampler_kind_names[R_SamplerKind_COUNT] =
{
  {"Mipmapped", 9},
  {"Linear",    6},
  {"Nearest",   7},
};

typedef struct R_BatchState R_BatchState;
struct R_BatchState
{
  ID3D11ShaderResourceView *view;
  R_SamplerKind             sampler;
  // blend mode, scissor etc
};

typedef struct R_Batch R_Batch;
struct R_Batch
{
  R_BatchState state;
  u32 instance_offset; 
  u32 instance_count;
};

// TODO(nb): implement this
typedef union R_Handle R_Handle;
union R_Handle
{
  u64 U64[1];
  u32 U32[2];
  u16 U16[4];
};

typedef struct R_Tex2D R_Tex2D;
struct R_Tex2D
{
  R_Tex2D                    *next;
  u64                        generation;
  
  ID3D11Texture2D            *texture;
  ID3D11ShaderResourceView   *view;
  u32                        width;
  u32                        height;
};

typedef struct R_State R_State;
struct R_State
{
  Arena                  *arena;
  HWND                    hwnd;
  R_Tex2D                *first_free_tex2d;
  
  //- nb: window
  IDXGISwapChain1        *swapchain;
  ID3D11Texture2D        *framebuffer;
  ID3D11RenderTargetView *framebuffer_rtv;
  u32                     width;
  u32                     height;
  D3D11_VIEWPORT          viewport;
  Mat4                    projection;
  
  //- nb: D3D11 context
  ID3D11Device            *base_device;
  ID3D11DeviceContext     *base_context;
  ID3D11Device3           *device;
  ID3D11DeviceContext3    *context;
  
  IDXGIDevice3            *dxgi_device;
  IDXGIAdapter            *dxgi_adapter;
  IDXGIFactory3           *dxgi_factory;
  ////////////////////////////////
  ID3D11RasterizerState1  *main_rasterizer;
  ID3D11BlendState        *main_blend_state;
  ID3D11SamplerState      *point_sampler;
  ID3D11SamplerState      *linear_sampler;
  ID3D11SamplerState      *mip_sampler;    // nb: trilinear when shrinking, point when enlarging (default)
  R_SamplerKind            sampler_kind;   // nb: the user's choice, used by every draw that doesn't pick its own
  ID3D11DepthStencilState *plain_depth_stencil;
  ////////////////////////////////
  
  //- nb: on-demand rendering, see r_request_frame()
  b32                     frame_requested;

  //- nb: batching
  R_QuadInstance         *instances;
  u32                     instance_count;
  u32                     instance_capacity;
  R_Batch                *batches;
  u32                     batch_count;
  u32                     batch_capacity;
  
  //- nb: shaders
  ID3D11VertexShader      *vertex_shaders[1];
  ID3D11InputLayout       *input_layouts[1];
  ID3D11PixelShader       *pixel_shaders[1];
  ID3D11Buffer            *constant_buffers[1];
  
  //- nb: buffers
  ID3D11Buffer            *vertex_buffer;
  ID3D11Buffer            *instance_buffer_2mb;
};

internal void r_init(Arena *arena);
internal void r_destroy(void);
internal void r_create_device_resources(void);
internal void r_create_window_size_dependent_resources(void);
internal void r_set_window(void *handle, u32 width, u32 height);
internal b32  r_window_size_changed(u32 width, u32 height); // nb: returns 1 if the size actually changed
internal void r_handle_device_lost(void);

internal void r_upload_projection(void);

internal void r_begin_frame(Arena *frame_arena);
internal void r_end_frame(void);

// nb: frames are only drawn when something asks for one. Call this whenever something
// visible changed; the main loop draws a frame and clears the request.
internal void r_request_frame(void);

internal void r_render_pass(R_Batch *batches, u32 batch_count, R_QuadInstance *cpu_instances, u32 instance_count);
internal void r_push_instance(R_QuadInstance instance, R_BatchState state);
internal void r_draw_quad(f32 x, f32 y, f32 w, f32 h, u16 u, u16 v, u16 uw, u16 vh, u32 color, R_Handle texture);
// nb: same, with a sampler other than the user's choice
internal void r_draw_quad_sampled(f32 x, f32 y, f32 w, f32 h, u16 u, u16 v, u16 uw, u16 vh, u32 color, R_Handle texture, R_SamplerKind sampler);
internal void r_draw_rect(f32 x, f32 y, f32 w, f32 h, f32 radius, u32 color); // nb: solid, optionally rounded
internal void r_set_sampler(R_SamplerKind kind);

internal R_Tex2D *r_get_first_free_tex2d(void);
// nb: builds the full mip chain on the CPU, so it's safe to call from worker threads
// (no immediate context needed). arena is used for the chain and reset afterwards.
internal void r_create_gpu_texture_mipped(ID3D11Device3 *device, Arena *arena, u32 width, u32 height, u8 *data,
                                          ID3D11Texture2D **texture, ID3D11ShaderResourceView **view);
internal void r_downsample_rgba(u8 *src, u32 src_w, u32 src_h, u8 *dst, u32 dst_w, u32 dst_h);
internal void r_create_gpu_texture(ID3D11Device3 *device, u32 width, u32 height, u8 *data,
                                   ID3D11Texture2D **texture, ID3D11ShaderResourceView **view);
internal R_Handle r_tex2d_alloc(u32 w, u32 h, u8 *data);
internal void r_tex2d_release(R_Handle handle);
internal void r_tex2d_update_subregion(R_Handle handle, u32 x, u32 y, u32 w, u32 h, const void *data);

// nb: converts 4 floats to 4 shorts, for use as UV rects
internal void r_pack_uv_rect_simd(const f32 *uv_in, u16 *uv_out);

////////////////////////////////
//~ nb: Helper functions
internal R_Tex2D *r_tex2d_from_handle(R_Handle handle);
internal R_Handle r_handle_from_tex2d(R_Tex2D *texture);

global R_State *r_state = 0;

// nb: sRGB <-> linear tables for gamma-correct mip generation, filled in r_init()
// before any worker thread exists, read-only afterwards
global f32 r_srgb_to_linear[256];
global u8  r_linear_to_srgb[4096];
global R_Tex2D r_tex2d_nil = {&r_tex2d_nil};
global R_Tex2D r_tex2d_white = {&r_tex2d_nil};

#endif //RENDER_H