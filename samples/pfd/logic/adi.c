// standby attitude indicator (adi)
//
// a textured ball inside a bezel, the classic mechanical instrument. the ball turns with the aircraft's
// roll, pitch, and heading; on top of it sit a roll scale on the bezel, a bank pointer
// and slip indicator that turn with the ball, and the fixed aircraft symbol
//
// * ball: the ball texture, loaded once in display_init()
// * center, radius: where the ball sits and how big it is
// * roll, pitch, heading: aircraft attitude in degrees
// * slip: slip indicator deflection, -1 (full left) to 1 (full right)

#include "pfd_common.h"

// one bar of the aircraft symbol: a black outline with the yellow bar on top
static void _adi_symbol_bar(DcDrawContext *ctx, DcVec2 position, DcVec2 size) {
    dc_draw->rect_filled(ctx, (DcVec2){position.x - 2.0f, position.y - 2.0f}, (DcVec2){size.x + 4.0f, size.y + 4.0f}, PFD_BLACK);
    dc_draw->rect_filled(ctx, position, size, PFD_YELLOW);
}

static void draw_adi(DcDrawContext *ctx, DcTextureId ball, DcVec2 center, float radius, float roll, float pitch, float heading, float slip) {
    //- the ball
    // the ball is the world seen from the cockpit, so it turns to the heading first, then
    // tilts with pitch, then banks with roll. pitch is negated because pitching up
    // brings the sky down into view
    dc_draw->sphere_textured(ctx, ball, center, radius,
                             (DcVec3){.roll = roll, .pitch = -pitch, .yaw = heading},
                             DC_ROTATION_ORDER_YAW_PITCH_ROLL,
                             (DcVec4){1.0f, 1.0f, 1.0f, 1.0f});

    // darken toward the rim so the ball reads as round
    for (int ii = 0; ii < 12; ii++) {
        float t = (float)ii / 11.0f;
        dc_draw->circle(ctx, center, radius - 1.0f - t * 26.0f, (DcStroke){.color = {0.0f, 0.0f, 0.0f, 0.40f * (1.0f - t)}, .width = 3.0f});
    }

    //- bezel
    dc_draw->circle(ctx, center, radius + 9.0f, (DcStroke){.color = {0.15f, 0.17f, 0.20f, 1.0f}, .width = 18.0f});
    dc_draw->circle(ctx, center, radius + 18.0f, (DcStroke){.color = {0.32f, 0.35f, 0.40f, 1.0f}, .width = 1.5f});

    //- roll scale, fixed on the bezel
    // long marks at 30 and 60 degrees of bank, short ones at 10, 20, and 45
    const float scale_radius = radius + 4.0f;
    const float marks[] = {10.0f, 20.0f, 30.0f, 45.0f, 60.0f};
    for (int ii = 0; ii < 5; ii++) {
        float length = (marks[ii] == 30.0f || marks[ii] == 60.0f) ? 22.0f : 12.0f;
        for (int sign = -1; sign <= 1; sign += 2) {
            float angle = (float)sign * marks[ii];
            dc_draw->line(ctx, pfd_polar(center, scale_radius, angle), pfd_polar(center, scale_radius + length, angle),
                          (DcStroke){.color = PFD_WHITE, .width = 3.0f});
        }
    }

    // zero-bank index: a triangle pointing down at the top of the scale
    DcVec2 index_tip = pfd_polar(center, scale_radius, 0.0f);
    DcVec2 index[3] = {
        index_tip,
        {index_tip.x + 11.0f, index_tip.y + 20.0f},
        {index_tip.x - 11.0f, index_tip.y + 20.0f},
    };
    dc_draw->convex_polygon_filled(ctx, index, 3, PFD_WHITE);

    //- bank pointer and slip indicator
    // both turn with the ball, so the pointer always marks the sky's "up" against
    // the fixed scale. the slip indicator slides sideways under it
    float pointer_angle = -roll;
    float pointer_top = radius - 3.0f;
    DcVec2 pointer[3] = {
        pfd_polar_offset(center, pointer_angle, pointer_top, 0.0f),
        pfd_polar_offset(center, pointer_angle, pointer_top - 20.0f, 12.0f),
        pfd_polar_offset(center, pointer_angle, pointer_top - 20.0f, -12.0f),
    };
    dc_draw->convex_polygon_filled(ctx, pointer, 3, PFD_WHITE);
    dc_draw->polygon(ctx, pointer, 3, (DcStroke){.color = PFD_BLACK, .width = 1.5f});

    float slip_offset = slip * 14.0f;
    DcVec2 slip_bar[4] = {
        pfd_polar_offset(center, pointer_angle, pointer_top - 24.0f, slip_offset + 13.0f),
        pfd_polar_offset(center, pointer_angle, pointer_top - 24.0f, slip_offset - 13.0f),
        pfd_polar_offset(center, pointer_angle, pointer_top - 31.0f, slip_offset - 15.0f),
        pfd_polar_offset(center, pointer_angle, pointer_top - 31.0f, slip_offset + 15.0f),
    };
    dc_draw->convex_polygon_filled(ctx, slip_bar, 4, PFD_WHITE);
    dc_draw->polygon(ctx, slip_bar, 4, (DcStroke){.color = PFD_BLACK, .width = 1.5f});

    //- aircraft symbol, fixed in the middle
    // two wings with tabs hanging from their inner ends, and a center square. sizes
    // follow the radius, so the whole instrument scales with one number
    float wing_outer = radius * 0.62f;
    float wing_inner = radius * 0.22f;
    float bar = radius * 0.04f;
    float tab = radius * 0.11f;
    _adi_symbol_bar(ctx, (DcVec2){center.x - wing_outer, center.y - bar * 0.5f}, (DcVec2){wing_outer - wing_inner, bar});
    _adi_symbol_bar(ctx, (DcVec2){center.x - wing_inner - bar, center.y - tab}, (DcVec2){bar, tab});
    _adi_symbol_bar(ctx, (DcVec2){center.x + wing_inner, center.y - bar * 0.5f}, (DcVec2){wing_outer - wing_inner, bar});
    _adi_symbol_bar(ctx, (DcVec2){center.x + wing_inner, center.y - tab}, (DcVec2){bar, tab});
    _adi_symbol_bar(ctx, (DcVec2){center.x - bar * 0.75f, center.y - bar * 0.75f}, (DcVec2){bar * 1.5f, bar * 1.5f});
}
