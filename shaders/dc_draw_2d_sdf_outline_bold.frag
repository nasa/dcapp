// SDF outline shader - band around the bold fill edge, drawn underneath the fill
#version 450 core
#extension GL_ARB_separate_shader_objects : enable

//-----------------------------------------------------------------------------
// [SECTION] bind group 0
//-----------------------------------------------------------------------------

layout(set = 0, binding = 0)  uniform sampler tFontSampler;

//-----------------------------------------------------------------------------
// [SECTION] bind group 1
//-----------------------------------------------------------------------------

layout(set = 1, binding = 0)  uniform texture2D tFontAtlas;

//-----------------------------------------------------------------------------
// [SECTION] input
//-----------------------------------------------------------------------------

layout(location = 0) in struct { vec4 Color; vec2 UV; } In;

//-----------------------------------------------------------------------------
// [SECTION] output
//-----------------------------------------------------------------------------

layout(location = 0) out vec4 fColor;

#include "dc_draw_2d_sdf_common.glsl"

// drawn before the fill so the fill composites on top of it
void main()
{
    float fDistance = texture(sampler2D(tFontAtlas, tFontSampler), In.UV).a;
    vec2 tAtlasSize = vec2(textureSize(sampler2D(tFontAtlas, tFontSampler), 0));
    float fFieldPerPixel = sdf_field_per_pixel(In.UV, tAtlasSize);
    float fAlpha = sdf_outline_alpha(fDistance, sdf_fill_edge(true), fFieldPerPixel);
    if(fAlpha <= 0.0)
        discard;
    fColor = vec4(In.Color.rgb, In.Color.a * fAlpha);
}
