// vertical speed indicator (vsi)
//
// a narrow fixed scale on the altitude tape's right edge. a needle hinged at the scale's
// outer edge swings up for a climb and down for a descent, and the rate is printed above
// the scale once it is large enough to matter
//
// * position, size: the scale's box (bottom-left corner and size)
// * vertical_speed: feet per minute, positive when climbing

#include "pfd_common.h"

// the scale ends at this rate; faster climbs and descents pin the needle
#define VSI_FULL_SCALE 2000.0f

static void draw_vsi(DcDrawContext *ctx, DcVec2 position, DcVec2 size, float vertical_speed) {
    float middle_y = position.y + size.y * 0.5f;
    float half_travel = size.y * 0.5f - 16.0f;
    float left = position.x;
    float right = position.x + size.x;

    // the left edge is cut back at both ends, so the scale reads as part of the tape
    DcVec2 outline[4] = {
        {left, position.y + 15.0f},
        {right, position.y},
        {right, position.y + size.y},
        {left, position.y + size.y - 15.0f},
    };
    dc_draw->convex_polygon_filled(ctx, outline, 4, PFD_SHADE);

    //- marks every 500 feet per minute, numbers at each thousand
    for (int rate = -2000; rate <= 2000; rate += 500) {
        float y = middle_y + (float)rate / VSI_FULL_SCALE * half_travel;
        float length = rate % 1000 == 0 ? 10.0f : 6.0f;
        dc_draw->line(ctx, (DcVec2){left + 2.0f, y}, (DcVec2){left + 2.0f + length, y}, (DcStroke){.color = PFD_WHITE, .width = 2.0f});

        if (rate != 0 && rate % 1000 == 0) {
            char label[4];
            snprintf(label, sizeof(label), "%d", abs(rate) / 1000);
            pfd_text(ctx, (DcVec2){right - 3.0f, y}, label, 13.0f, PFD_GRAY, DC_ALIGN_RIGHT);
        }
    }

    //- needle, from the hinge on the right edge to the current rate on the scale
    float clamped = pfd_clamp(vertical_speed, -VSI_FULL_SCALE, VSI_FULL_SCALE);
    DcVec2 needle_tip = {left + 4.0f, middle_y + clamped / VSI_FULL_SCALE * half_travel};
    dc_draw->line(ctx, (DcVec2){right, middle_y}, needle_tip, (DcStroke){.color = PFD_GREEN, .width = 4.0f});

    // the rate itself, rounded to 50 feet per minute, once it is worth reading
    if (fabsf(vertical_speed) >= 100.0f) {
        char text[8];
        snprintf(text, sizeof(text), "%+d", (int)(roundf(vertical_speed / 50.0f) * 50.0f));
        pfd_text(ctx, (DcVec2){right, position.y + size.y + 12.0f}, text, 15.0f, PFD_GREEN, DC_ALIGN_RIGHT);
    }
}
