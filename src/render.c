#include "render.h"
//#include <d3dcompiler.h>
#include <strsafe.h>

#pragma comment(lib, "d3d11")
#pragma comment(lib, "dxguid")
//#pragma comment(lib, "d3dcompiler")

////////////////////////////////

////////////////////////////////
//~ nb: Input layout elements
global D3D11_INPUT_ELEMENT_DESC r_d3d11_ilay_elements[] =
{
  // Per-vertex data
  { "POS", 0, DXGI_FORMAT_R32G32B32_FLOAT,    0,                            0, D3D11_INPUT_PER_VERTEX_DATA, 0},
  { "TEX", 0, DXGI_FORMAT_R32G32B32_FLOAT,    0, D3D11_APPEND_ALIGNED_ELEMENT, D3D11_INPUT_PER_VERTEX_DATA, 0},
  
  // Per-instance data
  { "IPOS",    0, DXGI_FORMAT_R32G32_FLOAT,       1,                            0, D3D11_INPUT_PER_INSTANCE_DATA, 1},
  { "ISIZE",   0, DXGI_FORMAT_R32G32_FLOAT,       1, D3D11_APPEND_ALIGNED_ELEMENT, D3D11_INPUT_PER_INSTANCE_DATA, 1},
  { "IUV_RECT",0, DXGI_FORMAT_R16G16B16A16_UNORM, 1, D3D11_APPEND_ALIGNED_ELEMENT, D3D11_INPUT_PER_INSTANCE_DATA, 1},
  { "ICOL",    0, DXGI_FORMAT_R8G8B8A8_UNORM,     1, D3D11_APPEND_ALIGNED_ELEMENT, D3D11_INPUT_PER_INSTANCE_DATA, 1},
  
  { "IRADIUS",  0, DXGI_FORMAT_R32_FLOAT,         1, D3D11_APPEND_ALIGNED_ELEMENT, D3D11_INPUT_PER_INSTANCE_DATA, 1}
};

////////////////////////////////
//~ nb: Shader
// TODO(nb): remove this later?
#if 0
#include "shader/shader_main_inc.h"
#else
#include "shader/shader_rounded_inc.h"
#endif
////////////////////////////////
//~ nb: Renderer functions
internal void 
r_init(Arena *arena)
{
  r_state = arena_push(arena, sizeof(R_State));
  r_state->arena = arena;

  //- nb: sRGB transfer tables
  for(u32 i = 0; i < 256; i += 1)
  {
    f32 c = (f32)i / 255.0f;
    r_srgb_to_linear[i] = (c <= 0.04045f) ? c / 12.92f : powf((c + 0.055f) / 1.055f, 2.4f);
  }
  for(u32 i = 0; i < 4096; i += 1)
  {
    f32 l = (f32)i / 4095.0f;
    f32 c = (l <= 0.0031308f) ? l * 12.92f : 1.055f * powf(l, 1.0f / 2.4f) - 0.055f;
    r_linear_to_srgb[i] = (u8)(c * 255.0f + 0.5f);
  }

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
  SafeRelease(r_state->framebuffer_rtv);
  SafeRelease(r_state->framebuffer);
  SafeRelease(r_state->swapchain);
  
  //- nb: white texture
  SafeRelease(r_tex2d_white.view);
  SafeRelease(r_tex2d_error.view);
  SafeRelease(r_tex2d_white.texture);
  SafeRelease(r_tex2d_error.texture);
  
  //- nb: shader frees
  SafeRelease(r_state->constant_buffers[0]);
  SafeRelease(r_state->pixel_shaders[0]);
  SafeRelease(r_state->input_layouts[0]);
  SafeRelease(r_state->vertex_shaders[0]);
  
  //- nb: buffers
  SafeRelease(r_state->vertex_buffer);
  SafeRelease(r_state->instance_buffer_2mb);
  
  //- nb: depth/stencil states
  SafeRelease(r_state->plain_depth_stencil);
  SafeRelease(r_state->noop_depth_stencil);
  
  //- nb: samplers
  SafeRelease(r_state->mip_sampler);
  SafeRelease(r_state->linear_sampler);
  SafeRelease(r_state->point_sampler);
  
  //- nb: blend states
  SafeRelease(r_state->no_blend_state);
  SafeRelease(r_state->main_blend_state);
  
  SafeRelease(r_state->main_rasterizer);
  
  //- nb: dxgi
  SafeRelease(r_state->dxgi_device);
  SafeRelease(r_state->dxgi_adapter);
  SafeRelease(r_state->dxgi_factory);
  
  // nb: d3d contexts
  SafeRelease(r_state->context);
  SafeRelease(r_state->device);
  SafeRelease(r_state->base_context);
  SafeRelease(r_state->base_device);
  
}

internal void
r_create_device_resources()
{
  OutputDebugString("[Info] r_create_device_resources()\n");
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
  {
    ID3D11InfoQueue *info = 0;
    hr = r_state->base_device->lpVtbl->QueryInterface(r_state->base_device, &IID_ID3D11InfoQueue, (void **)(&info));
    if(SUCCEEDED(hr))
    {
      hr = info->lpVtbl->SetBreakOnSeverity(info, D3D11_MESSAGE_SEVERITY_CORRUPTION, TRUE);
      hr = info->lpVtbl->SetBreakOnSeverity(info, D3D11_MESSAGE_SEVERITY_ERROR, TRUE);
      info->lpVtbl->Release(info);
    }
  }
#if 0
  {
    IDXGIInfoQueue *info = 0;
    hr = r_state->base_device->lpVtbl->QueryInterface(r_state->base_device, &IID_IDXGIInfoQueue, (void **)(&info));
    if(SUCCEEDED(hr))
    {
      IDXGIInfoQueue_SetBreakOnSeverity(info, DXGI_DEBUG_ALL, DXGI_INFO_QUEUE_MESSAGE_SEVERITY_CORRUPTION, TRUE);
      IDXGIInfoQueue_SetBreakOnSeverity(info, DXGI_DEBUG_ALL, DXGI_INFO_QUEUE_MESSAGE_SEVERITY_ERROR, TRUE);
      info->lpVtbl->Release(info);
    }
  }
#endif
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

  // nb: create mip sampler. Trilinear when an image is shrunk, so it stays smooth without
  // aliasing, nearest when enlarged, so pixels stay sharp. Clamped, so edges don't wrap.
  {
    D3D11_SAMPLER_DESC desc = {0};
    {
      desc.Filter         = D3D11_FILTER_MIN_LINEAR_MAG_POINT_MIP_LINEAR;
      desc.AddressU       = D3D11_TEXTURE_ADDRESS_CLAMP;
      desc.AddressV       = D3D11_TEXTURE_ADDRESS_CLAMP;
      desc.AddressW       = D3D11_TEXTURE_ADDRESS_CLAMP;
      desc.ComparisonFunc = D3D11_COMPARISON_NEVER;
      desc.MaxLOD         = D3D11_FLOAT32_MAX;
    }
    r_state->device->lpVtbl->CreateSamplerState(r_state->device, &desc, &r_state->mip_sampler);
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
    ID3D11VertexShader *vshad = 0;
    {
      r_state->device->lpVtbl->CreateVertexShader(r_state->device, 
                                                  vshader_main,
                                                  sizeof(vshader_main),
                                                  0,
                                                  &vshad);
    }
    
    // nb: input layout
    ID3D11InputLayout *ilay = 0;
    r_state->device->lpVtbl->CreateInputLayout(r_state->device, 
                                               r_d3d11_ilay_elements,
                                               ARRAYSIZE(r_d3d11_ilay_elements),
                                               vshader_main,
                                               sizeof(vshader_main),
                                               &ilay);
    
    r_state->vertex_shaders[0] = vshad;
    r_state->input_layouts[0] = ilay;
  }
  
  // nb: build pixel shaders
  {
    ID3D11PixelShader *pshad = 0;
    {
      
      r_state->device->lpVtbl->CreatePixelShader(r_state->device, 
                                                 pshader_main,
                                                 sizeof(pshader_main),
                                                 0,
                                                 &pshad);
      
      r_state->pixel_shaders[0] = pshad;
    }
  }
  
  // nb: build constant buffers
  {
    
    ID3D11Buffer *buffer = 0;
    {
      D3D11_BUFFER_DESC desc = {0};
      {
        desc.ByteWidth      = sizeof(R_TransformCB);
        desc.ByteWidth     += 16 - 1;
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
    R_Vertex vertices[] =
    {
      //  Position (XYZ)          UV (UVW)
      { { 0.0f, 0.0f, 0.0f},  {0.0f, 0.0f, 0.0f}}, // Top-Left
      { { 1.0f, 0.0f, 0.0f},  {1.0f, 0.0f, 0.0f}}, // Top-Right
      { { 0.0f, 1.0f, 0.0f},  {0.0f, 1.0f, 0.0f}}, // Bottom-Left
      { { 1.0f, 1.0f, 0.0f},  {1.0f, 1.0f, 0.0f}}, // Bottom-Right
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
  
  /*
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
    */
  
  // nb: 1x1 white texture for solid rects
  {
    u32 white = 0xffffffff;
    r_create_gpu_texture(r_state->device, 1, 1, (u8 *)&white, &r_tex2d_white.texture, &r_tex2d_white.view);
    r_tex2d_white.width  = 1;
    r_tex2d_white.height = 1;
  }

  // nb: build instance buffers
  {
    ID3D11Buffer *buffer;
    {
      D3D11_BUFFER_DESC desc = {0};
      {
        // TODO(nb): update instance buffer size at will?
        desc.ByteWidth      = Megabytes(2);
        desc.Usage          = D3D11_USAGE_DYNAMIC;
        desc.BindFlags      = D3D11_BIND_VERTEX_BUFFER;
        desc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
      }
      r_state->device->lpVtbl->CreateBuffer(r_state->device, &desc, 0, &buffer);
    }
    r_state->instance_buffer_2mb = buffer;
  }
}

internal void
r_create_window_size_dependent_resources()
{
  OutputDebugString("[Info] r_create_window_size_dependent_resources()\n");
  Assert(r_state->hwnd);
  
  r_state->context->lpVtbl->OMSetRenderTargets(r_state->context, 0, NULL, NULL);
  SafeRelease(r_state->framebuffer_rtv);
  SafeRelease(r_state->framebuffer);
  
  r_state->context->lpVtbl->Flush(r_state->context);
  
  // nb: if swapchain is already created, resize it
  if(r_state->swapchain)
  {
    HRESULT hr = r_state->swapchain->lpVtbl->ResizeBuffers(r_state->swapchain,
                                                           0, //preserve buffer count
                                                           r_state->width, 
                                                           r_state->height,
                                                           DXGI_FORMAT_UNKNOWN,
                                                           DXGI_SWAP_CHAIN_FLAG_ALLOW_TEARING);
    // nb: if device gets lost somehow (driver crash?)
    if(hr == DXGI_ERROR_DEVICE_REMOVED || hr == DXGI_ERROR_DEVICE_RESET)
    {
#ifdef _DEBUG
      char buff[128];
      u32 reason = (hr == DXGI_ERROR_DEVICE_REMOVED) ? r_state->device->lpVtbl->GetDeviceRemovedReason(r_state->device) : hr;
      sprintf_s(buff, sizeof(buff), "[Error] r_create_window_size_dependent_resources(): Device Lost on ResizeBuffers: Reason code 0x%08X\n", reason);
      OutputDebugString(buff);
#endif
      
      // nb: if the device was removed for any reason, a new device and swap chain will need to be created.
      // r_handle_device_lost() will re-enter the function and properly set up the new device.
      r_handle_device_lost();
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
    
    // this program does not support exclusive fullscreen, has no fullscreen descriptor. Prevent DXGI from responding to ALT+ENTER keybind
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
  
  
  //- nb: render pipeline
  r_state->context->lpVtbl->RSSetViewports(r_state->context, 1, &r_state->viewport);
  D3D11_RECT rect = {0, 0, (LONG)r_state->width, (LONG)r_state->height};
  r_state->context->lpVtbl->RSSetScissorRects(r_state->context, 1, &rect);
  
  r_state->context->lpVtbl->OMSetDepthStencilState(r_state->context, r_state->plain_depth_stencil, 1);
  r_state->context->lpVtbl->RSSetState(r_state->context, (ID3D11RasterizerState*)r_state->main_rasterizer);
  
  //r_state->context->lpVtbl->IASetIndexBuffer(r_state->context, r_state->index_buffer, DXGI_FORMAT_R32_UINT, 0);
  r_state->context->lpVtbl->IASetPrimitiveTopology(r_state->context, D3D11_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);
  
  //- nb: set buffers
  {
    UINT strides[2] = { sizeof(R_Vertex), sizeof(R_QuadInstance) };
    UINT offsets[2] = { 0, 0 };
    ID3D11Buffer *buffers[2] = { r_state->vertex_buffer, r_state->instance_buffer_2mb };
    r_state->context->lpVtbl->IASetVertexBuffers(r_state->context, 0, 2, buffers, strides, offsets);
  }
  
  
  r_state->context->lpVtbl->OMSetRenderTargets(r_state->context, 1, &r_state->framebuffer_rtv, NULL);
  
  //- nb: set pipeline
  r_state->context->lpVtbl->IASetInputLayout(r_state->context, r_state->input_layouts[0]);
  r_state->context->lpVtbl->VSSetShader(r_state->context, r_state->vertex_shaders[0], NULL, 0);
  r_state->context->lpVtbl->PSSetShader(r_state->context, r_state->pixel_shaders[0], NULL, 0);
  r_set_sampler(r_state->sampler_kind); // nb: keep the user's choice across resizes
  r_state->context->lpVtbl->OMSetBlendState(r_state->context, r_state->main_blend_state, NULL, 0xffffffff);
} 

internal void
r_set_window(void *window_handle, u32 width, u32 height)
{
  r_state->hwnd = (HWND)window_handle;
  r_state->width = width;
  r_state->height = height;
}

internal b32
r_window_size_changed(u32 width, u32 height)
{
  // only resize if the size differs

  if(r_state->width != width || r_state->height != height)
  {
    r_state->width = width;
    r_state->height = height;
    r_create_window_size_dependent_resources();
    return 1;
  }
  return 0;
  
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
r_begin_frame(Arena *frame_arena)
{
  r_state->instance_capacity = 4096;
  r_state->instance_count    = 0;
  r_state->instances         = arena_push(frame_arena, sizeof(R_QuadInstance) * r_state->instance_capacity);
  r_state->batch_capacity    = 256;
  r_state->batches           = arena_push(frame_arena, sizeof(R_Batch) * r_state->batch_capacity);
  r_state->batch_count       = 0;
  
  float colors[4] = {0.078f, 0.078f, 0.078f, 1.0f};
  r_state->context->lpVtbl->OMSetRenderTargets(r_state->context, 1, &r_state->framebuffer_rtv, NULL);
  r_state->context->lpVtbl->ClearRenderTargetView(r_state->context, r_state->framebuffer_rtv, colors);
}

internal void
r_end_frame()
{
  r_render_pass(r_state->batches, r_state->batch_count, r_state->instances, r_state->instance_count);
  HRESULT hr = r_state->swapchain->lpVtbl->Present(r_state->swapchain, 1, 0);
  ////////////////////////////////
  
  if(hr == DXGI_ERROR_DEVICE_REMOVED || hr == DXGI_ERROR_DEVICE_RESET)
  {
#ifdef _DEBUG
    char buff[64];
    u32 reason = (hr == DXGI_ERROR_DEVICE_REMOVED) ? r_state->device->lpVtbl->GetDeviceRemovedReason(r_state->device) : hr;
    sprintf_s(buff, sizeof(buff), "[Error] r_present(): Device Lost on ResizeBuffers: Reason code 0x%08X\n", reason);
    OutputDebugString(buff);
#endif
    // If the device was removed for any reason, a new device and swap chain will need to be created
    r_handle_device_lost();
  }
  
  
#if 0  
  // TODO(nb): flush and release buffers created during the frame
  for(R_FlushBuffer *node = r_state->first_buffer_to_flush;
      node != 0;
      node = node->next)
  {
    if (node->buffer)
    {
      node->buffer->lpVtbl->Release(node->buffer);
    }
  }
  
  r_state->first_buffer_to_flush = 0;
  r_state->last_buffer_to_flush  = 0;
  arena_clear(r_d3d11_state->buffer_flush_arena);
#endif
  draw_call_counter = 0;
}

internal void
r_render_pass(R_Batch *batches, u32 batch_count, R_QuadInstance *cpu_instances, u32 total_instance_count)
{
  u64 bytes_needed = total_instance_count * sizeof(R_QuadInstance);
  
  ID3D11Buffer *gpu_instance_buffer = r_state->instance_buffer_2mb; 
  
  //- nb: fill instance buffer
  D3D11_MAPPED_SUBRESOURCE mapped = {0};
  {
    r_state->context->lpVtbl->Map(r_state->context, (ID3D11Resource*)gpu_instance_buffer, 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped);
    CopyMemory(mapped.pData, cpu_instances, bytes_needed);
    r_state->context->lpVtbl->Unmap(r_state->context, (ID3D11Resource*)gpu_instance_buffer, 0);
  }
  
  //- nb: bind buffers
  UINT strides[2] = { sizeof(R_Vertex),    sizeof(R_QuadInstance) };
  UINT offsets[2] = { 0,                   0                      };
  ID3D11Buffer *vbs[2] = { r_state->vertex_buffer, gpu_instance_buffer };
  r_state->context->lpVtbl->IASetVertexBuffers(r_state->context, 0, 2, vbs, strides, offsets);
  r_state->context->lpVtbl->IASetPrimitiveTopology(r_state->context, D3D11_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);
  
  for(u32 i = 0; i < batch_count; i += 1)
  {
    R_Batch *batch = &batches[i];
    // nb: set texture
    //R_Tex2D *tex2d = r_tex2d_from_handle(texture);
    r_state->context->lpVtbl->PSSetShaderResources(r_state->context, 0, 1, &batch->state.view);
    r_state->context->lpVtbl->DrawInstanced(r_state->context, 
                                            4,
                                            batch->instance_count,
                                            0,             
                                            batch->instance_offset);
    draw_call_counter += 1;
  }
}


internal void
r_push_instance(R_QuadInstance instance, R_BatchState state)
{
  if(r_state->instance_count >= r_state->instance_capacity)
  {
    // TODO(nb): figure out what to do here. why is there a limit to begin with?
    r_render_pass(r_state->batches, r_state->batch_count, r_state->instances, r_state->instance_count);
    r_state->instance_count = 0;
    r_state->batch_count = 0;
    //__debugbreak();
  }
  r_state->instances[r_state->instance_count] = instance;
  b32 flush = 0;
  if(r_state->batch_count == 0)
  {
    flush = 1; // NOTE(nb): first draw call of the frame
  }
  else
  {
    R_Batch *batch = &r_state->batches[r_state->batch_count - 1];
    if(batch->state.view != state.view)
    {
      flush = 1; // NOTE(nb): pipeline state changes
    }
  }
  if(flush)
  {
    if(r_state->batch_count >= r_state->batch_capacity)
    {
      // TODO(nb): figure out what to do here
      __debugbreak();
    }
    R_Batch *new_batch = &r_state->batches[r_state->batch_count];
    r_state->batch_count += 1;
    new_batch->state = state;
    new_batch->instance_offset = r_state->instance_count;
    new_batch->instance_count = 1;
  }
  else
  {
    // Increment instance count of current active batch
    R_Batch *batch = &r_state->batches[r_state->batch_count - 1];
    batch->instance_count += 1;
  }
  r_state->instance_count += 1;
}

internal void
r_draw_quad(f32 x, f32 y, f32 w, f32 h, u16 u, u16 v, u16 uw, u16 vh, u32 color, R_Handle texture)
{
  R_QuadInstance inst = {0};
  {
    inst.ipos.x      = x;
    inst.ipos.y      = y;
    inst.isize.x     = w;
    inst.isize.y     = h;
    inst.iuv_rect[0] = u;
    inst.iuv_rect[1] = v;
    inst.iuv_rect[2] = uw;
    inst.iuv_rect[3] = vh;
    inst.iuv_col     = color;
    inst.iradius     = 0.0f;
  }
  
  R_Tex2D *tex2d = r_tex2d_from_handle(texture);
  R_BatchState state = {0};
  {
    state.view = tex2d->view;
  }
  r_push_instance(inst, state);
}

internal void
r_draw_rect(f32 x, f32 y, f32 w, f32 h, f32 radius, u32 color)
{
  R_QuadInstance inst = {0};
  {
    inst.ipos.x      = x;
    inst.ipos.y      = y;
    inst.isize.x     = w;
    inst.isize.y     = h;
    inst.iuv_rect[2] = 65535;
    inst.iuv_rect[3] = 65535;
    inst.iuv_col     = color;
    inst.iradius     = radius;
  }
  R_BatchState state = {0};
  {
    state.view = r_tex2d_white.view;
  }
  r_push_instance(inst, state);
}

internal void
r_set_sampler(R_SamplerKind kind)
{
  ID3D11SamplerState *samplers[R_SamplerKind_COUNT] =
  {
    r_state->mip_sampler,
    r_state->linear_sampler,
    r_state->point_sampler,
  };
  r_state->sampler_kind = kind;
  r_state->context->lpVtbl->PSSetSamplers(r_state->context, 0, 1, &samplers[kind]);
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
    
    R_TransformCB transform = {r_state->final_transform};
    
#if 1    
    D3D11_MAPPED_SUBRESOURCE mapped;
    {
      r_state->context->lpVtbl->Map(r_state->context, (ID3D11Resource*)r_state->constant_buffers[0], 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped);
      CopyMemory(mapped.pData, &transform, sizeof(R_TransformCB));
      r_state->context->lpVtbl->Unmap(r_state->context, (ID3D11Resource*)r_state->constant_buffers[0], 0);
    }
#endif
    
    // NOTE(nb): might UpdateSubresource be valid as well?
#if 0    
    r_state->context->lpVtbl->UpdateSubresource(r_state->context, 
                                                (ID3D11Resource*)r_state->constant_buffers[0], 
                                                0, NULL, &transform, 0, 0);
#endif
    
    r_state->context->lpVtbl->VSSetConstantBuffers(r_state->context, 0, 1, &r_state->constant_buffers[0]);
  }
  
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

internal R_Tex2D *
r_get_first_free_tex2d()
{
  //- nb: see if there is a free texture
  R_Tex2D *texture;
  texture = r_state->first_free_tex2d;
  if(!texture)
  {
    // nb: no free textures, allocate one
    texture = arena_push(r_state->arena, sizeof(R_Tex2D));
  }
  else
  {
    u64 gen = texture->generation;
    r_state->first_free_tex2d = r_state->first_free_tex2d->next;
    ZeroMemory(texture, sizeof(R_Tex2D));
    texture->generation = gen;
  }
  texture->generation += 1;
  return texture;
}

#if 0
internal ID3D11Buffer *
r_get_instance_scratch_buffer(u64 size)
{
  ID3D11Buffer *buffer = r_state->instance_buffer_64kb;
  if(size > Kilobytes(64))
  {
    // nb create new MB-aligned buffer
    u64 buffer_size = size;
    buffer_size += Megabytes(1) - 1;
    buffer_size -= buffer_size % Megabytes(1);
    {
      D3D11_BUFFER_DESC desc = {0};
      {
        desc.ByteWidth      = (u32)buffer_size;
        desc.Usage          = D3D11_USAGE_DYNAMIC;
        desc.BindFlags      = D3D11_BIND_VERTEX_BUFFER;
        desc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
      }
      r_state->device->lpVtbl->CreateBuffer(r_state->device, &desc, 0, &buffer);
    }
    // TODO(nb): add to free-list and free every frame
  }
  return buffer;
}
#endif

internal void
r_create_gpu_texture(ID3D11Device3 *device,
                     u32 width, 
                     u32 height, 
                     u8 *data, 
                     ID3D11Texture2D **texture,
                     ID3D11ShaderResourceView **view)
{
  D3D11_SUBRESOURCE_DATA initial_data_ = {0};
  D3D11_SUBRESOURCE_DATA *initial_data = 0;
  if(data != 0)
  {
    initial_data = &initial_data_;
    initial_data->pSysMem = data;
    // TODO(nb): figure out how the heck pitch works, why w*4?
    initial_data->SysMemPitch = width * 4;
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
  
  device->lpVtbl->CreateTexture2D(device, &texture_desc, initial_data, texture);
  device->lpVtbl->CreateShaderResourceView(device,
                                           (ID3D11Resource *)*texture,
                                           0,
                                           view);
}

// nb: 2x2 box filter, averaged in linear light (so shrunk images don't darken) and
// weighted by alpha (so fully transparent pixels don't bleed their color into edges)
internal void
r_downsample_rgba(u8 *src, u32 src_w, u32 src_h, u8 *dst, u32 dst_w, u32 dst_h)
{
  for(u32 y = 0; y < dst_h; y += 1)
  {
    u32 y0 = Min(y * 2,     src_h - 1);
    u32 y1 = Min(y * 2 + 1, src_h - 1);
    for(u32 x = 0; x < dst_w; x += 1)
    {
      u32 x0 = Min(x * 2,     src_w - 1);
      u32 x1 = Min(x * 2 + 1, src_w - 1);
      u8 *samples[4] =
      {
        src + (y0 * src_w + x0) * 4,
        src + (y0 * src_w + x1) * 4,
        src + (y1 * src_w + x0) * 4,
        src + (y1 * src_w + x1) * 4,
      };

      f32 r = 0, g = 0, b = 0, a_sum = 0;
      for(u32 i = 0; i < 4; i += 1)
      {
        f32 a = samples[i][3] * (1.0f / 255.0f);
        r += r_srgb_to_linear[samples[i][0]] * a;
        g += r_srgb_to_linear[samples[i][1]] * a;
        b += r_srgb_to_linear[samples[i][2]] * a;
        a_sum += a;
      }

      u8 *out = dst + (y * dst_w + x) * 4;
      if(a_sum > 0.0f)
      {
        f32 inv = 4095.0f / a_sum;
        out[0] = r_linear_to_srgb[(u32)(r * inv + 0.5f)];
        out[1] = r_linear_to_srgb[(u32)(g * inv + 0.5f)];
        out[2] = r_linear_to_srgb[(u32)(b * inv + 0.5f)];
      }
      else
      {
        out[0] = out[1] = out[2] = 0;
      }
      out[3] = (u8)(a_sum * (255.0f / 4.0f) + 0.5f);
    }
  }
}

internal void
r_create_gpu_texture_mipped(ID3D11Device3 *device, Arena *arena,
                            u32 width, u32 height, u8 *data,
                            ID3D11Texture2D **texture, ID3D11ShaderResourceView **view)
{
  u32 mip_count = 1;
  for(u32 dim = Max(width, height); dim > 1; dim >>= 1)
  {
    mip_count += 1;
  }

  //- nb: build every level from the one above it
  Temp temp = temp_begin(arena);
  D3D11_SUBRESOURCE_DATA *levels = arena_push(temp.arena, sizeof(D3D11_SUBRESOURCE_DATA) * mip_count);
  levels[0] = (D3D11_SUBRESOURCE_DATA){data, width * 4, 0};
  u32 level_w = width;
  u32 level_h = height;
  for(u32 i = 1; i < mip_count; i += 1)
  {
    u32 next_w = Max(level_w / 2, 1);
    u32 next_h = Max(level_h / 2, 1);
    u8 *next = arena_push(temp.arena, next_w * next_h * 4);
    r_downsample_rgba((u8 *)levels[i - 1].pSysMem, level_w, level_h, next, next_w, next_h);
    levels[i] = (D3D11_SUBRESOURCE_DATA){next, next_w * 4, 0};
    level_w = next_w;
    level_h = next_h;
  }

  //- nb: create texture with the whole chain
  D3D11_TEXTURE2D_DESC texture_desc = {0};
  {
    texture_desc.Width              = width;
    texture_desc.Height             = height;
    texture_desc.MipLevels          = mip_count;
    texture_desc.ArraySize          = 1;
    texture_desc.Format             = DXGI_FORMAT_R8G8B8A8_UNORM;
    texture_desc.SampleDesc.Count   = 1;
    texture_desc.Usage              = D3D11_USAGE_IMMUTABLE;
    texture_desc.BindFlags          = D3D11_BIND_SHADER_RESOURCE;
  }
  // nb: can fail, e.g. for images past the 16384 texture size limit
  if(SUCCEEDED(device->lpVtbl->CreateTexture2D(device, &texture_desc, levels, texture)))
  {
    device->lpVtbl->CreateShaderResourceView(device, (ID3D11Resource *)*texture, 0, view);
  }
  temp_end(temp);
}

internal R_Handle
r_tex2d_alloc(Arena *arena, u32 width, u32 height, u8 *data)
{
  // TODO(nb): will crash if sizeof(data) is not w*4
  R_Tex2D *texture = r_get_first_free_tex2d(arena);
  r_create_gpu_texture(r_state->device, width, height, data, &texture->texture, &texture->view);
  
  // TODO(nb): add more info: format, resource kind etc
  texture->width = width;
  texture->height = height;
  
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
  
  // nb: width of update block in bytes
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
                                              depth_pitch);// stride of a single depth slice
  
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
  SafeRelease(texture->texture);
  SafeRelease(texture->view);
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