#include "render.h"
#include <d3dcompiler.h>
#include <strsafe.h>

#pragma comment(lib, "d3d11")
#pragma comment(lib, "dxguid")
#pragma comment(lib, "d3dcompiler")

#define SAFE_RELEASE(COM) \
do{\
if(COM != NULL) {\
(COM)->lpVtbl->Release(COM);\
COM = NULL;\
}\
}while(0)

////////////////////////////////
typedef struct TransformBuffer TransformBuffer;
struct TransformBuffer
{
  Mat4 transform;
};

typedef struct Vertex Vertex;
struct Vertex
{
  Vec3 pos;
  Vec3 tex;
};
////////////////////////////////
//~ nb: Input layout elements
D3D11_INPUT_ELEMENT_DESC r_d3d11_ilay_elements[] =
{
  // Per-vertex data
  { "POS", 0, DXGI_FORMAT_R32G32B32_FLOAT,    0,                            0, D3D11_INPUT_PER_VERTEX_DATA, 0},
  { "TEX", 0, DXGI_FORMAT_R32G32B32_FLOAT,    0, D3D11_APPEND_ALIGNED_ELEMENT, D3D11_INPUT_PER_VERTEX_DATA, 0},
  
  // Per-instance data
  { "IPOS",    0, DXGI_FORMAT_R32G32_FLOAT,       1,                            0, D3D11_INPUT_PER_INSTANCE_DATA, 1},
  { "ISIZE",   0, DXGI_FORMAT_R32G32_FLOAT,       1, D3D11_APPEND_ALIGNED_ELEMENT, D3D11_INPUT_PER_INSTANCE_DATA, 1},
  { "IUV_RECT",0, DXGI_FORMAT_R16G16B16A16_UNORM, 1, D3D11_APPEND_ALIGNED_ELEMENT, D3D11_INPUT_PER_INSTANCE_DATA, 1},
  { "ICOL", 0, DXGI_FORMAT_R8G8B8A8_UNORM, 1, D3D11_APPEND_ALIGNED_ELEMENT, D3D11_INPUT_PER_INSTANCE_DATA, 1 }
};

////////////////////////////////
//~ nb: Shader
const char hlsl[] =
"                                                           \n"
"struct VS_INPUT                                            \n"
"{                                                          \n"
"     // Per-vertex data                                    \n"
"     float3 pos   : POS;                                   \n" 
"     float3 uv    : TEX;                                   \n"
"                                                           \n"
"     // Per-instance  data                                 \n"
"     float2 ipos     : IPOS;                               \n"
"     float2 isize    : ISIZE;                              \n"
"     float4 iuv_rect : IUV_RECT;                           \n"
"     float4 icolor   : ICOL;                               \n"
"};                                                         \n"
"                                                           \n"
"struct PS_INPUT                                            \n"
"{                                                          \n"
"    float4 pos   : SV_POSITION;                            \n" 
"    float2 uv    : TEXCOORD;                               \n"
"    float4 color : COLOR;                                  \n"
"};                                                         \n"
"                                                           \n"
"cbuffer PerFrame : register(b0)                            \n" 
"{                                                          \n"
"    float4x4 projection;                                   \n"
"}                                                          \n"
"                                                           \n"
"sampler sampler0 : register(s0);                           \n" 
"Texture2D<float4> texture0 : register(t0);                 \n" 
"                                                           \n"
"PS_INPUT vs(VS_INPUT input)                                \n"
"{                                                          \n"
"    PS_INPUT output;                                       \n"
"    float2 local_pos = input.pos.xy * input.isize;         \n"
"    float2 world_pos = local_pos + input.ipos;             \n"
"    output.pos = mul(projection, float4(world_pos, input.pos.z, 1.0f)); \n"
"                                                           \n"
"    // iuv_rect.xy = offset (x ,y)                         \n"
"    // iuv_rect.zw = scale (w ,h)                          \n"
"    output.uv = (input.uv.xy * input.iuv_rect.zw) + input.iuv_rect.xy;      \n"
"                                                           \n"
"    output.color = input.icolor;                           \n"
"    return output;                                         \n"
"}                                                          \n"
"                                                           \n"
"float4 ps(PS_INPUT input) : SV_TARGET                      \n"
"{                                                          \n"
"    float4 tex = texture0.Sample(sampler0, input.uv);      \n"
"    return input.color * tex;                              \n"
"}                                                          \n";

internal void 
r_init()
{
  Arena *arena = arena_alloc();
  r_state = arena_push(arena, sizeof(R_State));
  r_state->arena = arena;
  r_create_device_resources();
}

internal void
r_destroy()
{
  if(r_state->context)
  {
    r_state->context->lpVtbl->OMSetRenderTargets(r_state->context, 0, NULL, NULL);
    r_state->context->lpVtbl->ClearState(r_state->context);
    r_state->context->lpVtbl->Flush(r_state->context);
  }
  SAFE_RELEASE(r_state->framebuffer_rtv);
  SAFE_RELEASE(r_state->framebuffer);
  SAFE_RELEASE(r_state->swapchain);
  
  //- nb: white texture
  SAFE_RELEASE(r_tex2d_white.view);
  
  //- nb: shader frees
  SAFE_RELEASE(r_state->constant_buffers[0]);
  SAFE_RELEASE(r_state->pixel_shaders[0]);
  SAFE_RELEASE(r_state->input_layouts[0]);
  SAFE_RELEASE(r_state->vertex_shaders[0]);
  
  //- nb: buffers
  SAFE_RELEASE(r_state->vertex_buffer);
  SAFE_RELEASE(r_state->index_buffer);
  SAFE_RELEASE(r_state->instance_buffer);
  
  //- nb: depth/stencil states
  SAFE_RELEASE(r_state->plain_depth_stencil);
  SAFE_RELEASE(r_state->noop_depth_stencil);
  
  //- nb: samplers
  SAFE_RELEASE(r_state->linear_sampler);
  SAFE_RELEASE(r_state->point_sampler);
  
  //- nb: blend states
  SAFE_RELEASE(r_state->no_blend_state);
  SAFE_RELEASE(r_state->main_blend_state);
  
  SAFE_RELEASE(r_state->main_rasterizer);
  
  //- nb: dxgi
  SAFE_RELEASE(r_state->dxgi_device);
  SAFE_RELEASE(r_state->dxgi_adapter);
  SAFE_RELEASE(r_state->dxgi_factory);
  
  // nb: d3d contexts
  SAFE_RELEASE(r_state->context);
  SAFE_RELEASE(r_state->device);
  SAFE_RELEASE(r_state->base_context);
  SAFE_RELEASE(r_state->base_device);
  
  arena_release(r_state->arena);
}

internal void
r_create_device_resources()
{
  OutputDebugString("r_create_device_resources()\n");
  u32 creation_flags = D3D11_CREATE_DEVICE_BGRA_SUPPORT;
#ifdef _DEBUG
  creation_flags |= D3D11_CREATE_DEVICE_DEBUG;
#endif
  
  D3D_FEATURE_LEVEL feature_levels[] = {D3D_FEATURE_LEVEL_11_0};
  D3D_DRIVER_TYPE driver_type = D3D_DRIVER_TYPE_HARDWARE;
  HRESULT hr = D3D11CreateDevice(0,
                                 driver_type,
                                 0,
                                 creation_flags,
                                 feature_levels, ARRAYSIZE(feature_levels),
                                 D3D11_SDK_VERSION,
                                 &r_state->base_device, 0, &r_state->base_context);
#ifdef _DEBUG
  // nb: enable debug break-on-error
  ID3D11InfoQueue *info = 0;
  hr = r_state->base_device->lpVtbl->QueryInterface(r_state->base_device, &IID_ID3D11InfoQueue, (void **)(&info));
  if(SUCCEEDED(hr))
  {
    hr = info->lpVtbl->SetBreakOnSeverity(info, D3D11_MESSAGE_SEVERITY_CORRUPTION, TRUE);
    hr = info->lpVtbl->SetBreakOnSeverity(info, D3D11_MESSAGE_SEVERITY_ERROR, TRUE);
    info->lpVtbl->Release(info);
  }
#endif
  // nb: get main device
  r_state->base_device->lpVtbl->QueryInterface(r_state->base_device, &IID_ID3D11Device1, (void**)(&r_state->device));
  r_state->base_context->lpVtbl->QueryInterface(r_state->base_context, &IID_ID3D11DeviceContext1, (void**)(&r_state->context));
  
  // nb: get dxgi device/adapter/factory
  r_state->device->lpVtbl->QueryInterface(r_state->device, &IID_IDXGIDevice1, (void**)(&r_state->dxgi_device));
  r_state->dxgi_device->lpVtbl->GetAdapter(r_state->dxgi_device, &r_state->dxgi_adapter);
  r_state->dxgi_adapter->lpVtbl->GetParent(r_state->dxgi_adapter, &IID_IDXGIFactory2, (void**)(&r_state->dxgi_factory));
  
  Assert(r_state->device);
  Assert(r_state->context);
  Assert(r_state->dxgi_device);
  Assert(r_state->dxgi_adapter);
  Assert(r_state->dxgi_factory);
  
  // nb: create main rasterizer
  {
    D3D11_RASTERIZER_DESC1 desc = {0};
    {
      desc.FillMode = D3D11_FILL_SOLID;
      desc.CullMode = D3D11_CULL_BACK;
      desc.ScissorEnable = 1;
    }
    r_state->device->lpVtbl->CreateRasterizerState1(r_state->device, &desc, &r_state->main_rasterizer);
  }
  
  // nb: create main blend state
  {
    D3D11_BLEND_DESC desc = {0};
    {
      desc.RenderTarget[0].BlendEnable            = 1;
      desc.RenderTarget[0].SrcBlend               = D3D11_BLEND_SRC_ALPHA;
      desc.RenderTarget[0].DestBlend              = D3D11_BLEND_INV_SRC_ALPHA; 
      desc.RenderTarget[0].BlendOp                = D3D11_BLEND_OP_ADD;
      desc.RenderTarget[0].SrcBlendAlpha          = D3D11_BLEND_ONE;
      desc.RenderTarget[0].DestBlendAlpha         = D3D11_BLEND_ZERO;
      desc.RenderTarget[0].BlendOpAlpha           = D3D11_BLEND_OP_ADD;
      desc.RenderTarget[0].RenderTargetWriteMask  = D3D11_COLOR_WRITE_ENABLE_ALL;
    }
    r_state->device->lpVtbl->CreateBlendState(r_state->device, &desc, &r_state->main_blend_state);
  };
  
  // nb: create empty blend state
  {
    D3D11_BLEND_DESC desc = {0};
    {
      desc.RenderTarget[0].BlendEnable = 0;
    }
    r_state->device->lpVtbl->CreateBlendState(r_state->device, &desc, &r_state->no_blend_state);
  }
  
  // nb: create nearest-neighbor sampler
  {
    D3D11_SAMPLER_DESC desc = {0};
    {
      desc.Filter         = D3D11_FILTER_MIN_MAG_MIP_POINT;
      desc.AddressU       = D3D11_TEXTURE_ADDRESS_WRAP;
      desc.AddressV       = D3D11_TEXTURE_ADDRESS_WRAP;
      desc.AddressW       = D3D11_TEXTURE_ADDRESS_WRAP;
      desc.ComparisonFunc = D3D11_COMPARISON_NEVER;
    }
    r_state->device->lpVtbl->CreateSamplerState(r_state->device, &desc, &r_state->point_sampler);
  }
  
  // nb: create bilinear sampler
  {
    D3D11_SAMPLER_DESC desc = {0};
    {
      desc.Filter         = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
      desc.AddressU       = D3D11_TEXTURE_ADDRESS_WRAP;
      desc.AddressV       = D3D11_TEXTURE_ADDRESS_WRAP;
      desc.AddressW       = D3D11_TEXTURE_ADDRESS_WRAP;
      desc.ComparisonFunc = D3D11_COMPARISON_NEVER;
    }
    r_state->device->lpVtbl->CreateSamplerState(r_state->device, &desc, &r_state->linear_sampler);
  }
  
  // nb: create noop depth/stencil state
  {
    D3D11_DEPTH_STENCIL_DESC desc = {0};
    {
      desc.DepthEnable    = FALSE;
      desc.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ALL;
      desc.DepthFunc      = D3D11_COMPARISON_LESS;
    }
    r_state->device->lpVtbl->CreateDepthStencilState(r_state->device, &desc, &r_state->noop_depth_stencil);
  }
  
  // nb: create plain depth/stencil state
  {
    D3D11_DEPTH_STENCIL_DESC desc = {0};
    {
      desc.DepthEnable    = TRUE;
      desc.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ALL;
      desc.DepthFunc      = D3D11_COMPARISON_LESS;
    }
    r_state->device->lpVtbl->CreateDepthStencilState(r_state->device, &desc, &r_state->plain_depth_stencil);
  }
  
  // nb: build vertex shaders and input layouts
  {
    // nb: vertex shader
    ID3DBlob *vshad_source_blob = 0;
    ID3DBlob *vshad_source_errors = 0;
    ID3D11VertexShader *vshad = 0;
    {
      hr = D3DCompile(hlsl, 
                      sizeof(hlsl),
                      0,
                      0,
                      0,
                      "vs",
                      "vs_5_0",
                      0,
                      0,
                      &vshad_source_blob,
                      &vshad_source_errors);
      if(FAILED(hr))
      {
        // error printing
        const char* error_msg = (const char*)vshad_source_errors->lpVtbl->GetBufferPointer(vshad_source_errors);
        char buffer[256];
        StringCchPrintfA(buffer, sizeof(buffer), "Vertex shader compilation failed: %s\n", error_msg);
        MessageBoxA(0,buffer, "Vertex shader compilation failure", MB_OK);
        __debugbreak();
      }
      else
      {
        r_state->device->lpVtbl->CreateVertexShader(r_state->device, 
                                                    vshad_source_blob->lpVtbl->GetBufferPointer(vshad_source_blob),
                                                    vshad_source_blob->lpVtbl->GetBufferSize(vshad_source_blob),
                                                    0,
                                                    &vshad);
      }
    }
    
    // nb: input layout
    ID3D11InputLayout *ilay = 0;
    r_state->device->lpVtbl->CreateInputLayout(r_state->device, 
                                               r_d3d11_ilay_elements,
                                               ARRAYSIZE(r_d3d11_ilay_elements),
                                               vshad_source_blob->lpVtbl->GetBufferPointer(vshad_source_blob),
                                               vshad_source_blob->lpVtbl->GetBufferSize(vshad_source_blob),
                                               &ilay);
    vshad_source_blob->lpVtbl->Release(vshad_source_blob);
    
    r_state->vertex_shaders[0] = vshad;
    r_state->input_layouts[0] = ilay;
  }
  
  // nb: build pixel shaders
  {
    ID3DBlob *pshad_source_blob = 0;
    ID3DBlob *pshad_source_errors = 0;
    ID3D11PixelShader *pshad = 0;
    {
      hr = D3DCompile(hlsl, 
                      sizeof(hlsl),
                      0,
                      0,
                      0,
                      "ps",
                      "ps_5_0",
                      0,
                      0,
                      &pshad_source_blob,
                      &pshad_source_errors);
      if(FAILED(hr))
      {
        // error printing
        const char* error_msg = (const char*)pshad_source_errors->lpVtbl->GetBufferPointer(pshad_source_errors);
        char buffer[256];
        StringCchPrintfA(buffer, sizeof(buffer), "Vertex shader compilation failed: %s\n", error_msg);
        MessageBoxA(0, buffer, "Pixel shader compilation failure", MB_OK);
        __debugbreak();
      }
      else
      {
        r_state->device->lpVtbl->CreatePixelShader(r_state->device, 
                                                   pshad_source_blob->lpVtbl->GetBufferPointer(pshad_source_blob),
                                                   pshad_source_blob->lpVtbl->GetBufferSize(pshad_source_blob),
                                                   0,
                                                   &pshad);
      }
      
      pshad_source_blob->lpVtbl->Release(pshad_source_blob);
      r_state->pixel_shaders[0] = pshad;
    }
  }
  
  // nb: build constant buffers
  {
    
    ID3D11Buffer *buffer = 0;
    {
      D3D11_BUFFER_DESC desc = {0};
      {
        desc.ByteWidth      = sizeof(TransformBuffer);
        desc.ByteWidth     += 15;
        desc.ByteWidth     -= desc.ByteWidth % 16;
        desc.Usage          = D3D11_USAGE_DYNAMIC;
        desc.BindFlags      = D3D11_BIND_CONSTANT_BUFFER;
        desc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
      }
      r_state->device->lpVtbl->CreateBuffer(r_state->device, &desc, 0, &buffer);
    }
    r_state->constant_buffers[0] = buffer;
  }
  
  // nb: build vertex buffers
  {
    // we want a basic quad 
    Vertex vertices[] =
    {
      //  Position (XYZ)          UV (UVW)
      { { 0.0f, 0.0f, 0.0f},  {0.0f, 0.0f, 0.0f}}, // Top-Left
      { { 1.0f, 0.0f, 0.0f},  {1.0f, 0.0f, 0.0f}}, // Top-Right
      { { 1.0f, 1.0f, 0.0f},  {1.0f, 1.0f, 0.0f}}, // Bottom-Right
      { { 0.0f, 1.0f, 0.0f},  {0.0f, 1.0f, 0.0f}}, // Bottom-Left
    };
    D3D11_BUFFER_DESC desc = {0};
    {
      desc.ByteWidth = sizeof(vertices);
      desc.Usage = D3D11_USAGE_IMMUTABLE;
      desc.BindFlags = D3D11_BIND_VERTEX_BUFFER;
    }
    D3D11_SUBRESOURCE_DATA data = {vertices};
    r_state->device->lpVtbl->CreateBuffer(r_state->device, &desc, &data, &r_state->vertex_buffer);
  }
  
  // nb: build index buffer
  {
    uint32_t indices[] =
    {
      0, 1, 2,
      2, 3, 0
    };
    D3D11_BUFFER_DESC desc = {0};
    {
      desc.ByteWidth = sizeof(indices);
      desc.Usage = D3D11_USAGE_IMMUTABLE;
      desc.BindFlags = D3D11_BIND_INDEX_BUFFER;
    }
    D3D11_SUBRESOURCE_DATA data= {indices};
    r_state->device->lpVtbl->CreateBuffer(r_state->device, &desc, &data, &r_state->index_buffer);
  }
  
  // nb: build instance buffer
  {
    ID3D11Buffer *buffer;
    {
      D3D11_BUFFER_DESC desc = {0};
      {
        // TODO(nb): update instance buffer size at will?
        desc.ByteWidth      = sizeof(InstanceData) * R_MAX_INSTANCE_DATA_COUNT; 
        desc.Usage          = D3D11_USAGE_DYNAMIC;
        desc.BindFlags      = D3D11_BIND_VERTEX_BUFFER;
        desc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
      }
      r_state->device->lpVtbl->CreateBuffer(r_state->device, &desc, 0, &buffer);
    }
    r_state->instance_buffer = buffer;
  }
  
  //- nb: create white texture
  r_create_white_texture();
}

internal void
r_create_window_size_dependent_resources()
{
  OutputDebugString("r_create_window_size_dependent_resources()\n");
  Assert(r_state->hwnd);
  
  r_state->context->lpVtbl->OMSetRenderTargets(r_state->context, 0, NULL, NULL);
  SAFE_RELEASE(r_state->framebuffer_rtv);
  SAFE_RELEASE(r_state->framebuffer);
  
  r_state->context->lpVtbl->Flush(r_state->context);
  // if swapchain is already created, resize it
  if(r_state->swapchain)
  {
    HRESULT hr = r_state->swapchain->lpVtbl->ResizeBuffers(r_state->swapchain,
                                                           0, //preserve buffer count
                                                           r_state->width, 
                                                           r_state->height,
                                                           DXGI_FORMAT_UNKNOWN,
                                                           DXGI_SWAP_CHAIN_FLAG_ALLOW_TEARING);
    // if device gets lost somehow (driver crash?)
    if(hr == DXGI_ERROR_DEVICE_REMOVED || hr == DXGI_ERROR_DEVICE_RESET)
    {
#ifdef _DEBUG
      char buff[128];
      u32 reason = (hr == DXGI_ERROR_DEVICE_REMOVED) ? r_state->device->lpVtbl->GetDeviceRemovedReason(r_state->device) : hr;
      sprintf_s(buff, sizeof(buff), "r_create_window_size_dependent_resources(): Device Lost on ResizeBuffers: Reason code 0x%08X\n", reason);
      OutputDebugString(buff);
#endif
      // If the device was removed for any reason, a new device and swap chain will need to be created
      r_handle_device_lost();
      // Exit for now. HandleDeviceLost() will re-enter this function and properly set up the new device
      return;
    }
    Assert(SUCCEEDED(hr));
  }
  // nb: swapchain creation
  // if no swapchain exists, create it
  else
  {
    DXGI_SWAP_CHAIN_DESC1 swapchain_desc = {0};
    {
      swapchain_desc.Width              = r_state->width; 
      swapchain_desc.Height             = r_state->height;
      //swapchain_desc.Format             = DXGI_FORMAT_B8G8R8A8_UNORM; 
      swapchain_desc.Format             = DXGI_FORMAT_R8G8B8A8_UNORM;
      swapchain_desc.Stereo             = FALSE;
      swapchain_desc.SampleDesc.Count   = 1;
      swapchain_desc.SampleDesc.Quality = 0;
      swapchain_desc.BufferUsage        = DXGI_USAGE_RENDER_TARGET_OUTPUT;
      swapchain_desc.BufferCount        = 2; // Minimum 2 for flip model
      swapchain_desc.Scaling            = DXGI_SCALING_STRETCH;
      swapchain_desc.SwapEffect         = DXGI_SWAP_EFFECT_FLIP_DISCARD;
      swapchain_desc.AlphaMode          = DXGI_ALPHA_MODE_UNSPECIFIED;
      swapchain_desc.Flags              = DXGI_SWAP_CHAIN_FLAG_ALLOW_TEARING;
    }
    HRESULT hr = r_state->dxgi_factory->lpVtbl->CreateSwapChainForHwnd(r_state->dxgi_factory,
                                                                       (IUnknown *)r_state->device,
                                                                       r_state->hwnd,
                                                                       &swapchain_desc,
                                                                       0, // no fullscreen descriptor
                                                                       0, 
                                                                       &r_state->swapchain);
    Assert(SUCCEEDED(hr)); 
    
    // This program does not support exclusive fullscreen, has no fullscreen descriptor. Prevent DXGI from responding to ALT+ENTER keybind
    r_state->dxgi_factory->lpVtbl->MakeWindowAssociation(r_state->dxgi_factory, r_state->hwnd, DXGI_MWA_NO_ALT_ENTER);
  }
  
  // nb: get the frame buffer and rtv
  r_state->swapchain->lpVtbl->GetBuffer(r_state->swapchain, 0, &IID_ID3D11Texture2D, (void**)&r_state->framebuffer);
  r_state->device->lpVtbl->CreateRenderTargetView(r_state->device, (ID3D11Resource*)r_state->framebuffer, 0, &r_state->framebuffer_rtv);
  
  r_state->viewport = (D3D11_VIEWPORT){0.0f, 0.0f, (float)r_state->width, (float)r_state->height, 0.0f, 1.0f};
  
  
  ////////////////////////////////
  //- nb: Matrix updates
  r_state->projection = mat4_orthographics_off_center_lh(0.0f,
                                                         (float)r_state->width,
                                                         (float)r_state->height,
                                                         0.0f,
                                                         0.0f,
                                                         1.0f);
  r_set_transform(0, 0, 1, 1);
  ////////////////////////////////
  
  
  // nb: render pipeline
  r_state->context->lpVtbl->RSSetViewports(r_state->context, 1, &r_state->viewport);
  D3D11_RECT rect = {0, 0, (LONG)r_state->width, (LONG)r_state->height};
  r_state->context->lpVtbl->RSSetScissorRects(r_state->context, 1, &rect);
  
  r_state->context->lpVtbl->OMSetDepthStencilState(r_state->context, r_state->plain_depth_stencil, 1);
  r_state->context->lpVtbl->RSSetState(r_state->context, (ID3D11RasterizerState*)r_state->main_rasterizer);
  
  r_state->context->lpVtbl->IASetIndexBuffer(r_state->context, r_state->index_buffer, DXGI_FORMAT_R32_UINT, 0);
  r_state->context->lpVtbl->IASetPrimitiveTopology(r_state->context, D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
  
  r_state->context->lpVtbl->IASetInputLayout(r_state->context, r_state->input_layouts[0]);
  r_state->context->lpVtbl->VSSetShader(r_state->context, r_state->vertex_shaders[0], NULL, 0);
  r_state->context->lpVtbl->PSSetShader(r_state->context, r_state->pixel_shaders[0], NULL, 0);
  r_state->context->lpVtbl->PSSetSamplers(r_state->context, 0, 1, &r_state->point_sampler);
  r_state->context->lpVtbl->OMSetRenderTargets(r_state->context, 1, &r_state->framebuffer_rtv, NULL);
  r_state->context->lpVtbl->OMSetBlendState(r_state->context, r_state->main_blend_state, NULL, 0xffffffff);
} 

internal void
r_set_window(void *window_handle, u32 width, u32 height)
{
  r_state->hwnd = (HWND)window_handle;
  r_state->width = width;
  r_state->height = height;
}

internal void
r_window_size_changed(u32 width, u32 height)
{
  // only resize if the size differs
  if(r_state->width != width || r_state->height != height)
  {
    r_state->width = width;
    r_state->height = height;
    r_create_window_size_dependent_resources();
  }
  
  /*
// update color space?
  else
  {
    
  }*/
}

internal void
r_handle_device_lost()
{
#ifdef _DEBUG
  ID3D11Debug *d3d_debug;
  r_state->device->lpVtbl->QueryInterface(r_state->device, &IID_ID3D11Debug, (void **)&d3d_debug);
  d3d_debug->lpVtbl->ReportLiveDeviceObjects(d3d_debug, D3D11_RLDO_SUMMARY);
  d3d_debug->lpVtbl->Release(d3d_debug);
#endif
  
  r_destroy();
  r_create_device_resources();
  r_create_window_size_dependent_resources();
}

internal void
r_clear(const float *color)
{
  r_state->context->lpVtbl->OMSetRenderTargets(r_state->context, 1, &r_state->framebuffer_rtv, NULL);
  r_state->context->lpVtbl->ClearRenderTargetView(r_state->context, r_state->framebuffer_rtv, color);
}

internal void 
r_present()
{
  HRESULT hr = r_state->swapchain->lpVtbl->Present(r_state->swapchain, 1, 0);
  ////////////////////////////////
  
  if(hr == DXGI_ERROR_DEVICE_REMOVED || hr == DXGI_ERROR_DEVICE_RESET)
  {
#ifdef _DEBUG
    char buff[64];
    u32 reason = (hr == DXGI_ERROR_DEVICE_REMOVED) ? r_state->device->lpVtbl->GetDeviceRemovedReason(r_state->device) : hr;
    sprintf_s(buff, sizeof(buff), "r_present(): Device Lost on ResizeBuffers: Reason code 0x%08X\n", reason);
    OutputDebugString(buff);
#endif
    // If the device was removed for any reason, a new device and swap chain will need to be created
    r_handle_device_lost();
  }
}

internal void 
r_set_transform(f32 x, f32 y, f32 scale_x, f32 scale_y)
{
  r_state->translation = mat4_translation(x, y, 0.0f);
  r_state->scale = mat4_scaling(scale_x, scale_y, 1.0f);
  r_state->world = mat4_mul(r_state->scale, r_state->translation);
  r_state->final_transform = mat4_mul(r_state->world, r_state->projection);
  
  
  //- nb: Constant Transform Buffer
  {
    
    TransformBuffer transform = {r_state->final_transform};
    
    D3D11_MAPPED_SUBRESOURCE mapped;
    {
      r_state->context->lpVtbl->Map(r_state->context, (ID3D11Resource*)r_state->constant_buffers[0], 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped);
      CopyMemory(mapped.pData, &transform, sizeof(TransformBuffer));
      r_state->context->lpVtbl->Unmap(r_state->context, (ID3D11Resource*)r_state->constant_buffers[0], 0);
    }
    r_state->context->lpVtbl->VSSetConstantBuffers(r_state->context, 0, 1, &r_state->constant_buffers[0]);
  }
  
}

internal void
r_submit_batch(const InstanceData *instance_data, u32 length, R_Handle texture)
{
  
  //- nb: fill instance buffer
  D3D11_MAPPED_SUBRESOURCE mapped;
  {
    r_state->context->lpVtbl->Map(r_state->context, (ID3D11Resource*)r_state->instance_buffer, 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped);
    CopyMemory(mapped.pData, instance_data, sizeof(InstanceData) * length);
    r_state->context->lpVtbl->Unmap(r_state->context, (ID3D11Resource*)r_state->instance_buffer, 0);
  }
  
  //- nb: set buffers
  {
    UINT strides[2] = { sizeof(Vertex), sizeof(InstanceData) };
    UINT offsets[2] = { 0, 0 };
    ID3D11Buffer *buffers[2] = { r_state->vertex_buffer, r_state->instance_buffer };
    r_state->context->lpVtbl->IASetVertexBuffers(r_state->context, 0, 2, buffers, strides, offsets);
  }
  
  //-nb: draw texture
  R_Tex2D *tex2d = r_tex2d_from_handle(texture);
  r_state->context->lpVtbl->PSSetShaderResources(r_state->context, 0, 1, &tex2d->view);
  r_state->context->lpVtbl->DrawIndexedInstanced(r_state->context, 
                                                 6,             // indices,
                                                 length,        // num
                                                 0,             // start index loc
                                                 0,             // base vertex loc
                                                 0);            // start instance loc
}

internal void
r_draw_box(f32 x, f32 y, f32 w, f32 h, u32 color)
{
  InstanceData instance_data =
  {
    {x, y},
    {w, h},
    R_UV_FULL,
    color
  };
  R_Handle texture = r_handle_from_tex2d(&r_tex2d_white);
  r_submit_batch(&instance_data, 1, texture);
}

internal void
r_draw_texture(R_Handle texture, f32 x, f32 y)
{
  R_Tex2D *tex2d = r_tex2d_from_handle(texture);
  InstanceData instance_data = 
  {
    {x, y}, 
    {(float)tex2d->width, (float)tex2d->height}, 
    R_UV_FULL,
    {0xffffffff}
  };
  r_submit_batch(&instance_data, 1, texture);
}

internal void
r_draw_texture_centered(R_Handle texture)
{
  // TODO(nb): camera
  R_Tex2D *tex2d = r_tex2d_from_handle(texture);
  f32 x = (f32)(r_state->width / 2)  - (f32)(tex2d->width / 2);
  f32 y = (f32)(r_state->height / 2) - (f32)(tex2d->height / 2);
  InstanceData instance_data = 
  {
    {x, y}, 
    {(float)tex2d->width, (float)tex2d->height}, 
    R_UV_FULL,
    {0xffffffff}
  };
  r_submit_batch(&instance_data, 1, texture);
}

internal int
r_handle_compare(R_Handle h1, R_Handle h2)
{
  return r_tex2d_from_handle(h1) == r_tex2d_from_handle(h2);
}

internal R_Tex2D *
r_tex2d_from_handle(R_Handle handle)
{
  R_Tex2D *texture = (R_Tex2D *)handle.U64[0];
  if(!texture)
    texture = &r_tex2d_nil;
  return texture;
}

internal R_Handle
r_handle_from_tex2d(R_Tex2D *texture)
{
  R_Handle handle = {0};
  handle.U64[0] = (u64)texture;
  return handle;
}

internal R_Handle
r_tex2d_alloc(u32 w, u32 h, void *data)
{
  R_Tex2D *texture;
  // nb: See if there is a free texture
  texture = r_state->first_free_tex2d;
  if(!texture)
  {
    texture = arena_push(r_state->arena, sizeof(R_Tex2D));
  }
  else
  {
    u64 gen = texture->generation;
    r_state->first_free_tex2d = r_state->first_free_tex2d->next;
    memset(texture, 0, sizeof(R_Tex2D));
    texture->generation = gen;
  }
  texture->generation += 1;
  
  D3D11_SUBRESOURCE_DATA initial_data_ = {0};
  D3D11_SUBRESOURCE_DATA *initial_data = 0;
  if(data != 0)
  {
    initial_data = &initial_data_;
    initial_data->pSysMem = data;
    // TODO(nb): why w here?
    initial_data->SysMemPitch = w * 4;
    // TODO(nb): more formats?
    //initial_data->SysMemPitch = r_tex2d_format_bytes_per_pixel_table[format] * size.x;
  }
  
  //- nb: create texture
  D3D11_TEXTURE2D_DESC texture_desc = {0};
  {
    texture_desc.Width              = w;
    texture_desc.Height             = h;
    texture_desc.MipLevels          = 1;
    texture_desc.ArraySize          = 1;
    texture_desc.Format             = DXGI_FORMAT_R8G8B8A8_UNORM;
    texture_desc.SampleDesc.Count   = 1;
    texture_desc.Usage              = D3D11_USAGE_DEFAULT;
    texture_desc.BindFlags          = D3D11_BIND_SHADER_RESOURCE;
  }
  
  r_state->device->lpVtbl->CreateTexture2D(r_state->device, &texture_desc, initial_data, &texture->texture);
  r_state->device->lpVtbl->CreateShaderResourceView(r_state->device, 
                                                    (ID3D11Resource *)texture->texture, 
                                                    0, 
                                                    &texture->view);
  
  // TODO(nb): add more info: format, resource kind etc
  texture->width = w;
  texture->height = h;
  
  R_Handle handle = r_handle_from_tex2d(texture);
  return handle;
}

internal void
r_tex2d_update_subregion(R_Handle handle, 
                         u32 x, u32 y, 
                         u32 width, u32 height, 
                         const void *pixel_data)
{
  R_Tex2D *gpu_texture = r_tex2d_from_handle(handle);
  // nb: skip if there's nothing to update
  if (width == 0 || height == 0 || pixel_data == NULL)
  {
    return;
  }
  
  // nb: define destination box
  D3D11_BOX dest_box = {0};
  dest_box.left   = x;
  dest_box.right  = x + width;
  dest_box.top    = y;
  dest_box.bottom = y + height;
  dest_box.front  = 0;
  dest_box.back   = 1;
  
  // nb: widht of update block in bytes
  u32 bytes_per_pixel = 4;
  u32 row_pitch = width * bytes_per_pixel;
  // nb: 2D texture doesn't care about depth
  u32 depth_pitch = 0; 
  
  // NOTE(nb): will crash if the update region is larger than the texture
  r_state->context->lpVtbl->UpdateSubresource(r_state->context,
                                              (ID3D11Resource*)gpu_texture->texture, 
                                              0,          // mipmap slice
                                              &dest_box,  
                                              pixel_data, 
                                              row_pitch,  // stride of a single row of the pixels
                                              depth_pitch // stride of a single depth slice
                                              );
}

internal void 
r_tex2d_release(R_Handle handle)
{
  R_Tex2D *texture = r_tex2d_from_handle(handle);
  if(texture != &r_tex2d_nil)
  {
    // nb: Add to list of free textures
    texture->next = r_state->first_free_tex2d;
    r_state->first_free_tex2d = texture;
  }
  SAFE_RELEASE(texture->texture);
  SAFE_RELEASE(texture->view);
}

internal void
r_create_white_texture()
{
  u32 white_pixel = 0xFFFFFFFF; 
  
  D3D11_TEXTURE2D_DESC desc = {0};
  {
    desc.Width = 1;
    desc.Height = 1;
    desc.MipLevels = 1;
    desc.ArraySize = 1;
    desc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    desc.SampleDesc.Count = 1;
    desc.Usage = D3D11_USAGE_IMMUTABLE;
    desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
  }
  D3D11_SUBRESOURCE_DATA init_data = {0};
  {
    init_data.pSysMem = &white_pixel;
    init_data.SysMemPitch = sizeof(u32);
  }
  
  ID3D11Texture2D* texture = NULL;
  r_state->device->lpVtbl->CreateTexture2D(r_state->device, &desc, &init_data, &texture);
  r_state->device->lpVtbl->CreateShaderResourceView(r_state->device, 
                                                    (ID3D11Resource*)texture,
                                                    NULL, 
                                                    &r_tex2d_white.view);
  
  texture->lpVtbl->Release(texture);
}

internal void 
r_pack_uv_rect_simd(const f32 *uv_in, u16 *uv_out)
{
  // nb: load 4 floats
  __m128 f = _mm_loadu_ps(uv_in);
  // nb: clamp floats to [0.0, 1.0]
  f = _mm_max_ps(_mm_setzero_ps(), _mm_min_ps(f, _mm_set1_ps(1.0f)));
  // nb: multiply
  f = _mm_mul_ps(f, _mm_set1_ps(65535.0f));
  // nb: convert to 32-bit integers with rounding
  __m128i i = _mm_cvtps_epi32(f);
  // nb: cast to 16-bit integers
  __m128i packed = _mm_packus_epi32(i, i);
  // nb: store the 16-bit integers directly in uv_out
  _mm_storel_epi64((__m128i*)uv_out, packed);
}