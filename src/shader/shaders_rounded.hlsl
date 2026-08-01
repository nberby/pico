
struct VS_INPUT                            
{                            
  // Per-vertex data                            
  float3 pos     : POS;                            
  float3 uv      : TEX;                            
  
  // Per-instance data                            
  float2 ipos     : IPOS;                                
  float2 isize    : ISIZE;                              
  float4 iuv_rect : IUV_RECT;                            
  float4 icolor   : ICOL;
  
  // x = corner radius (px), y = border thickness
  float2 iradius  : IRADIUS; 
};                           

struct PS_INPUT                            
{                            
  float4 pos       : SV_POSITION;                            
  float2 uv        : TEXCOORD0;                            
  float4 color     : COLOR;
  
  float2 local_pos : TEXCOORD1; // nb: coordinates relative to center of quad
  float2 rect_size : RECT_SIZE; // nb: total width and height in pixels
  float corner_rad : RADIUS;    // nb: corner radius in pixels
};                           

cbuffer PerFrame : register(b0)                             
{                            
  float4x4 projection;                                    
}                            

sampler sampler0 : register(s0);                            
Texture2D<float4> texture0 : register(t0);                

PS_INPUT VSMain(VS_INPUT input)                                
{                            
  PS_INPUT output;                                        
  float2 local_pos = input.pos.xy * input.isize;         
  float2 world_pos = local_pos + input.ipos;              
  output.pos = mul(projection, float4(world_pos, input.pos.z, 1.0f)); 
  
  output.uv = (input.uv.xy * input.iuv_rect.zw) + input.iuv_rect.xy;     
  output.color = input.icolor;
  
  // nb: pass local space coordinates centered at (0,0) in pixel space
  // Maps [0, size] -> [-size/2, +size/2]
  output.local_pos = local_pos - (input.isize * 0.5f);
  output.rect_size = input.isize;
  output.corner_rad = input.iradius.x;
  
  return output;                                        
}                            

// nb: Signed Distance Field for a rounded box
float sdf_rounded_box(float2 p, float2 half_size, float r)
{
  float2 q = abs(p) - half_size + r;
  return min(max(q.x, q.y), 0.0) + length(max(q, 0.0)) - r;
}

float4 PSMain(PS_INPUT input) : SV_TARGET                        
{                            
  float4 tex = texture0.Sample(sampler0, input.uv);        
  float4 col = input.color * tex;
  
  if(input.corner_rad <= 0.0f)
  {
    return col;
  }
  
  float2 half_size = input.rect_size * 0.5f;
  // nb: clamp radius so it doesn't exceed half the rectangle's smallest dimension
  float radius = min(input.corner_rad, min(half_size.x, half_size.y));
  
  // nb: calculate distance to boundary
  float dist = sdf_rounded_box(input.local_pos, half_size, radius);
  
  // nb: smoothstep anti-aliasing over a 1-pixel boundary transition
  float alpha = saturate(0.5f - dist);
  
  col.a *= alpha;
  return col;
}