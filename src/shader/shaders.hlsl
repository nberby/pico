                                                           
struct VS_INPUT                                            
{                                                          
     // Per-vertex data                                    
     float3 pos   : POS;                                    
     float3 uv    : TEX;                                   
                                                           
     // Per-instance  data                                 
     float2 ipos     : IPOS;                               
     float2 isize    : ISIZE;                              
     float4 iuv_rect : IUV_RECT;                           
     float4 icolor   : ICOL;                               
};                                                         
                                                           
struct PS_INPUT                                            
{                                                          
    float4 pos   : SV_POSITION;                             
    float2 uv    : TEXCOORD;                               
    float4 color : COLOR;                                  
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
                                                           
    // iuv_rect.xy = offset (x ,y)                         
    // iuv_rect.zw = scale (w ,h)                          
    output.uv = (input.uv.xy * input.iuv_rect.zw) + input.iuv_rect.xy;      
                                                           
    output.color = input.icolor;                           
    return output;                                         
}                                                          
                                                           
float4 PSMain(PS_INPUT input) : SV_TARGET                      
{                                                          
    float4 tex = texture0.Sample(sampler0, input.uv);      
    return input.color * tex;                              
}                                                          
