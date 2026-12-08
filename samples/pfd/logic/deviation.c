// deviation scale
//
// a row of four dots with a center line and a green diamond that slides along it: how
// far the aircraft is from a radio beam. one drawn sideways under the horizon is the
// localizer (left and right of the runway line), and one drawn upright beside it is the
// glideslope (above and below the descent path)
//
// * center: the middle of the scale
// * dot_spacing: pixels between dots; the scale is two dots long each way
// * vertical: true for an upright scale
// * deviation: -1 to 1, where 1 is full scale (two dots) right or up
// * label: printed above an upright scale; NULL for none

#include "pfd_common.h"

static void draw_deviation_scale(DcDrawContext *ctx, DcVec2 center, float dot_spacing, bool vertical, float deviation, const char *label) {
    const DcStroke white = {.color = PFD_WHITE, .width = 2.0f};
    float half_length = dot_spacing * 2.0f + 22.0f;

    // lay the scale out along one axis, then pick which screen axis that is
    DcVec2 along = vertical ? (DcVec2){0.0f, 1.0f} : (DcVec2){1.0f, 0.0f};
    DcVec2 across = vertical ? (DcVec2){1.0f, 0.0f} : (DcVec2){0.0f, 1.0f};

    DcVec2 box_size = vertical ? (DcVec2){24.0f, half_length * 2.0f} : (DcVec2){half_length * 2.0f, 24.0f};
    dc_draw->rounded_rect_filled(ctx, (DcVec2){center.x - box_size.x * 0.5f, center.y - box_size.y * 0.5f}, box_size, 6.0f, (DcVec4){0.0f, 0.0f, 0.0f, 0.55f});

    for (int dot = -2; dot <= 2; dot++) {
        DcVec2 at = {center.x + along.x * dot_spacing * (float)dot, center.y + along.y * dot_spacing * (float)dot};
        if (dot == 0) {
            dc_draw->line(ctx, (DcVec2){at.x - across.x * 10.0f, at.y - across.y * 10.0f}, (DcVec2){at.x + across.x * 10.0f, at.y + across.y * 10.0f}, white);
        } else {
            dc_draw->circle(ctx, at, 6.0f, white);
        }
    }

    //- the diamond
    float offset = pfd_clamp(deviation, -1.0f, 1.0f) * dot_spacing * 2.0f;
    DcVec2 at = {center.x + along.x * offset, center.y + along.y * offset};
    DcVec2 diamond[4] = {
        {at.x + along.x * 14.0f, at.y + along.y * 14.0f},
        {at.x + across.x * 10.0f, at.y + across.y * 10.0f},
        {at.x - along.x * 14.0f, at.y - along.y * 14.0f},
        {at.x - across.x * 10.0f, at.y - across.y * 10.0f},
    };
    dc_draw->convex_polygon_filled(ctx, diamond, 4, PFD_GREEN);
    dc_draw->polygon(ctx, diamond, 4, (DcStroke){.color = PFD_BLACK, .width = 1.0f});

    if (label && vertical) {
        pfd_text(ctx, (DcVec2){center.x, center.y + half_length + 14.0f}, label, 13.0f, PFD_GREEN, DC_ALIGN_CENTER);
    }
}
