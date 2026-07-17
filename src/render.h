/* date = July 8th 2026 7:55 am */

#ifndef RENDER_H
#define RENDER_H

#include <d3d11_3.h>
#include <DirectXMath.h>
#include <directxpackedvector.h>

using DirectX::XMFLOAT2;
using DirectX::XMFLOAT3;
using DirectX::XMFLOAT4;
using DirectX::XMINT2;
using DirectX::XMUINT2;
using DirectX::XMMATRIX;

#define R_MAX_INSTANCE_DATA_COUNT 2048

#pragma pack(push, 1)
typedef struct InstanceData InstanceData;
struct InstanceData
{
  XMFLOAT2  ipos;     // instance position in pixels
  XMFLOAT2  isize;    // size in pixels, scales the quad
  u16       iuv_rect[4];
  u32       iuv_col;  // color 0xAABBGGRR
};
#pragma pack(pop)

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
  XMUINT2                    size;
};

typedef struct R_State R_State;
struct R_State
{
  Arena                   *arena;
  HWND                     hwnd;
  R_Tex2D                 *first_free_tex2d;
  
  //- nb: Window
  IDXGISwapChain1         *swapchain;
  ID3D11Texture2D         *framebuffer;
  ID3D11RenderTargetView  *framebuffer_rtv;
  u32                     width;
  u32                     height;
  D3D11_VIEWPORT          viewport;
  ////////////////////////////////
  XMMATRIX                projection;
  XMMATRIX                translation;
  XMMATRIX                scale;
  XMMATRIX                world;
  XMMATRIX                final_transform;
  ////////////////////////////////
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
  ID3D11BlendState        *no_blend_state;
  ID3D11SamplerState      *point_sampler;
  ID3D11SamplerState      *linear_sampler;
  ID3D11DepthStencilState *noop_depth_stencil;
  ID3D11DepthStencilState *plain_depth_stencil;
  ////////////////////////////////
  //- nb: Shaders
  ID3D11VertexShader      *vertex_shaders[1];
  ID3D11InputLayout       *input_layouts[1];
  ID3D11PixelShader       *pixel_shaders[1];
  ID3D11Buffer            *constant_buffers[1];
  ID3D11Buffer            *vertex_buffer;
  ID3D11Buffer            *index_buffer;
  ID3D11Buffer            *instance_buffer;
};

void r_init();
void r_destroy();
void r_create_device_resources();
void r_create_size_dependent_resources();
void r_set_window(void *handle, u32 width, u32 height);
void r_window_size_changed(u32 width, u32 height);
void r_handle_device_lost();

void r_set_transform(f32 x, f32 y, f32 scale_x, f32 scale_y);
void r_submit_batch(const InstanceData *data, u32 data_len, R_Handle texture);
void r_draw_texture(R_Handle texture, f32 x, f32 y);
void r_clear(const float *color);
void r_present();

R_Handle r_tex2d_alloc(XMUINT2 size, void *data);
void r_update_subregion(R_Handle, u32 x, u32 y, u32 w, u32 h, void *data);
// nb: converts 4 floats to 4 shorts, for use as UV rects
void r_pack_uv_rect_simd(const f32 *uv_in, u16 *uv_out);

////////////////////////////////
//~ nb: Helper functions
internal R_Tex2D *r_tex2d_from_handle(R_Handle handle);
internal R_Handle r_handle_from_tex2d(R_Tex2D *texture);

global R_State *r_state = {};
global R_Tex2D r_d3d11_tex2d_nil = {&r_d3d11_tex2d_nil};

#endif //RENDER_H