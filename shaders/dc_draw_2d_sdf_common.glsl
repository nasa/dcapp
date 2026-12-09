// shared distance field math for the 2d text shaders
#ifndef DC_DRAW_2D_SDF_COMMON_GLSL
#define DC_DRAW_2D_SDF_COMMON_GLSL

//-----------------------------------------------------------------------------
// [SECTION] field encoding
//-----------------------------------------------------------------------------

// must match FONT_SDF_ON_EDGE / FONT_SDF_PADDING in src/app/font.c: the field
// holds 128 at the glyph edge and changes by 128/8 = 16 per atlas texel, so it
// reaches 0 eight texels outside the edge and 1 eight texels inside
const float SDF_EDGE = 128.0 / 255.0;
const float SDF_TEXEL = 16.0 / 255.0;

//-----------------------------------------------------------------------------
// [SECTION] styles
//-----------------------------------------------------------------------------

// bold grows the glyph outward by this many atlas texels (scales with the text)
const float SDF_BOLD_TEXELS = 1.25;

// outline thickness outside the fill edge: scales with the text, but never
// thinner than SDF_OUTLINE_MIN_PIXELS on screen so small text keeps a visible line
const float SDF_OUTLINE_TEXELS = 1.5;
const float SDF_OUTLINE_MIN_PIXELS = 1.0;

//-----------------------------------------------------------------------------
// [SECTION] helpers
//-----------------------------------------------------------------------------

// field units covered by one screen pixel, from the uv footprint rather than the
// field gradient so it stays valid where the field is clamped past the padding
float sdf_field_per_pixel(vec2 tUV, vec2 tAtlasSize)
{
    vec2 tDx = dFdx(tUV * tAtlasSize);
    vec2 tDy = dFdy(tUV * tAtlasSize);
    float fTexelsPerPixel = sqrt(0.5 * (dot(tDx, tDx) + dot(tDy, tDy)));
    return max(SDF_TEXEL * fTexelsPerPixel, 1e-5);
}

// coverage of the region where the field is above fEdge, blended over one pixel
float sdf_coverage(float fDistance, float fEdge, float fFieldPerPixel)
{
    float fHalfWidth = 0.5 * fFieldPerPixel;
    return smoothstep(fEdge - fHalfWidth, fEdge + fHalfWidth, fDistance);
}

float sdf_fill_edge(bool bBold)
{
    return bBold ? SDF_EDGE - SDF_BOLD_TEXELS * SDF_TEXEL : SDF_EDGE;
}

// alpha for an outline drawn underneath its fill; the band runs from the outer
// edge to one pixel inside the fill edge, so the fill's antialiased rim always
// blends onto outline color (no background seam) while the fill interior stays
// free of outline for translucent fills
float sdf_outline_alpha(float fDistance, float fFillEdge, float fFieldPerPixel)
{
    float fWidth = max(SDF_OUTLINE_TEXELS * SDF_TEXEL, SDF_OUTLINE_MIN_PIXELS * fFieldPerPixel);

    // keep the antialiased outer edge inside the stored field range
    float fOuterEdge = max(fFillEdge - fWidth, 0.5 * fFieldPerPixel);
    float fInnerEdge = fFillEdge + fFieldPerPixel;

    float fOuter = sdf_coverage(fDistance, fOuterEdge, fFieldPerPixel);
    float fInner = sdf_coverage(fDistance, fInnerEdge, fFieldPerPixel);
    return clamp(fOuter - fInner, 0.0, 1.0);
}

#endif
