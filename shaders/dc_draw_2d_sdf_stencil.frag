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
    float fDistance = texture(sampler2D(tFontAtlas, tFontSampler), In.UV).a;

    // discard fragments outside the glyph so the stencil only gets text
    if(fDistance < SDF_EDGE)
        discard;

    // output doesn't matter since colorWriteMask=0, but required for valid shader
    fColor = vec4(0.0);
}
