// airspeed tape
//
// a vertical scale of knots that scrolls behind a fixed readout: the current speed is
// always level with the readout's pointer. colored bands on the right edge mark the flap,
// normal, caution, and never-exceed ranges; a cyan bug marks the selected speed; and a
// magenta line shows where the speed is heading
//
// * position, size: the tape's box (bottom-left corner and size)
// * airspeed: indicated airspeed in knots
// * speed_bug: selected speed in knots
// * trend: the change in airspeed expected over the next six seconds, in knots
// * true_airspeed: knots, printed under the tape

#include "pfd_common.h"

// how many knots fit between the bottom of the tape and the top
#define SPEED_VISIBLE_RANGE 80.0f

static void draw_speed_tape(DcDrawContext *ctx, DcVec2 position, DcVec2 size, float airspeed, float speed_bug, float trend, float true_airspeed) {
    float px_per_knot = size.y / SPEED_VISIBLE_RANGE;
    float middle_y = position.y + size.y * 0.5f;
    float right = position.x + size.x;
    float scale_x = right - 13.0f; // tick marks end here; the bands fill the rest

    dc_draw->rect_filled(ctx, position, size, PFD_SHADE);
    pfd_clip_rect_begin(ctx, position, size);

    //- speed bands along the right edge
    // every mark on the tape is placed the same way: its distance from the current speed,
    // times pixels per knot, measured from the middle
    const PfdRange bands[] = {
        {57.0f, 140.0f, PFD_GREEN},
        {140.0f, 163.0f, PFD_YELLOW},
        {163.0f, 400.0f, PFD_RED},
    };
    for (int ii = 0; ii < 3; ii++) {
        float bottom = middle_y + (bands[ii].from - airspeed) * px_per_knot;
        float top = middle_y + (bands[ii].to - airspeed) * px_per_knot;
        dc_draw->rect_filled(ctx, (DcVec2){right - 8.0f, bottom}, (DcVec2){8.0f, top - bottom}, bands[ii].color);
    }

    // the flap operating range is a thinner white band beside them
    float flap_bottom = middle_y + (48.0f - airspeed) * px_per_knot;
    float flap_top = middle_y + (95.0f - airspeed) * px_per_knot;
    dc_draw->rect_filled(ctx, (DcVec2){scale_x, flap_bottom}, (DcVec2){5.0f, flap_top - flap_bottom}, PFD_WHITE);

    //- marks every 5 knots, numbers every 10
    // only the marks that can be on screen are drawn
    int first = (int)floorf((airspeed - SPEED_VISIBLE_RANGE * 0.5f) / 5.0f) * 5;
    int last = (int)ceilf(airspeed + SPEED_VISIBLE_RANGE * 0.5f);
    for (int knots = first; knots <= last; knots += 5) {
        if (knots < 0) continue;

        float y = middle_y + ((float)knots - airspeed) * px_per_knot;
        float length = knots % 10 == 0 ? 16.0f : 9.0f;
        dc_draw->line(ctx, (DcVec2){scale_x - length, y}, (DcVec2){scale_x, y}, (DcStroke){.color = PFD_WHITE, .width = 2.5f});

        if (knots % 10 == 0) {
            char label[8];
            snprintf(label, sizeof(label), "%d", knots);
            pfd_text(ctx, (DcVec2){scale_x - 22.0f, y}, label, 22.0f, PFD_WHITE, DC_ALIGN_RIGHT);
        }
    }

    //- speed bug, pinned to the tape's ends when the selected speed is off scale
    float bug_y = pfd_clamp(middle_y + (speed_bug - airspeed) * px_per_knot, position.y, position.y + size.y);
    DcVec2 bug_top[4] = {{scale_x, bug_y + 5.0f}, {right, bug_y + 5.0f}, {right, bug_y + 12.0f}, {scale_x, bug_y + 12.0f}};
    DcVec2 bug_bottom[4] = {{scale_x, bug_y - 12.0f}, {right, bug_y - 12.0f}, {right, bug_y - 5.0f}, {scale_x, bug_y - 5.0f}};
    DcVec2 bug_back[4] = {{right - 5.0f, bug_y - 12.0f}, {right, bug_y - 12.0f}, {right, bug_y + 12.0f}, {right - 5.0f, bug_y + 12.0f}};
    dc_draw->convex_polygon_filled(ctx, bug_top, 4, PFD_CYAN);
    dc_draw->convex_polygon_filled(ctx, bug_bottom, 4, PFD_CYAN);
    dc_draw->convex_polygon_filled(ctx, bug_back, 4, PFD_CYAN);
    pfd_clip_end(ctx);

    //- trend line: from the current speed to the speed six seconds from now
    float trend_length = pfd_clamp(trend, -30.0f, 30.0f) * px_per_knot;
    dc_draw->line(ctx, (DcVec2){right + 4.0f, middle_y}, (DcVec2){right + 4.0f, middle_y + trend_length}, (DcStroke){.color = PFD_MAGENTA, .width = 4.0f});

    //- the readout, pointing right at the current speed
    pfd_rolling_readout(ctx, (DcVec2){right + 2.0f, middle_y}, true, size.x - 6.0f, airspeed, 1, 1, 30.0f);

    //- selected speed above the tape, true airspeed below
    char text[16];
    DcVec2 top_box = {position.x, position.y + size.y + 3.0f};
    dc_draw->rect_filled(ctx, top_box, (DcVec2){size.x, 34.0f}, PFD_BLACK);
    dc_draw->rect(ctx, top_box, (DcVec2){size.x, 34.0f}, (DcStroke){.color = PFD_CYAN, .width = 1.5f});
    snprintf(text, sizeof(text), "%.0f", speed_bug);
    pfd_text(ctx, (DcVec2){top_box.x + size.x * 0.5f, top_box.y + 17.0f}, text, 24.0f, PFD_CYAN, DC_ALIGN_CENTER);

    DcVec2 bottom_box = {position.x, position.y - 37.0f};
    dc_draw->rect_filled(ctx, bottom_box, (DcVec2){size.x, 34.0f}, PFD_SHADE);
    pfd_text(ctx, (DcVec2){bottom_box.x + 8.0f, bottom_box.y + 17.0f}, "TAS", 14.0f, PFD_GRAY, DC_ALIGN_LEFT);
    snprintf(text, sizeof(text), "%.0f", true_airspeed);
    pfd_text(ctx, (DcVec2){bottom_box.x + size.x - 6.0f, bottom_box.y + 17.0f}, text, 20.0f, PFD_WHITE, DC_ALIGN_RIGHT);
}
