// forked from pilotlight (https://github.com/PilotLightTech/pilotlight)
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

void main()
{
    vec4 tSample = texture(sampler2D(tFontAtlas, tFontSampler), In.UV);
    vec2 tAtlasSize = vec2(textureSize(sampler2D(tFontAtlas, tFontSampler), 0));
    float fFieldPerPixel = sdf_field_per_pixel(In.UV, tAtlasSize);
    float fAlpha = sdf_coverage(tSample.a, sdf_fill_edge(false), fFieldPerPixel);
    fColor = vec4(In.Color.rgb * tSample.rgb, In.Color.a * fAlpha);
}
