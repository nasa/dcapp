// altitude tape
//
// the same idea as the airspeed tape, mirrored: a scale of feet scrolls behind a readout
// that points left at the current altitude. a cyan bug marks the selected altitude, and a
// magenta line shows where the altitude is heading
//
// * position, size: the tape's box (bottom-left corner and size)
// * altitude: feet
// * selected_altitude: feet
// * trend: the change in altitude expected over the next six seconds, in feet
// * barometer: altimeter setting in inches of mercury, printed under the tape

#include "pfd_common.h"

// how many feet fit between the bottom of the tape and the top
#define ALTITUDE_VISIBLE_RANGE 680.0f

static void draw_altitude_tape(DcDrawContext *ctx, DcVec2 position, DcVec2 size, float altitude, float selected_altitude, float trend, float barometer) {
    float px_per_foot = size.y / ALTITUDE_VISIBLE_RANGE;
    float middle_y = position.y + size.y * 0.5f;
    float left = position.x;

    dc_draw->rect_filled(ctx, position, size, PFD_SHADE);
    pfd_clip_rect_begin(ctx, position, size);

    //- marks every 20 feet, numbers every 100
    int first = (int)floorf((altitude - ALTITUDE_VISIBLE_RANGE * 0.5f) / 20.0f) * 20;
    int last = (int)ceilf(altitude + ALTITUDE_VISIBLE_RANGE * 0.5f);
    for (int feet = first; feet <= last; feet += 20) {
        float y = middle_y + ((float)feet - altitude) * px_per_foot;
        float length = feet % 100 == 0 ? 16.0f : 8.0f;
        dc_draw->line(ctx, (DcVec2){left, y}, (DcVec2){left + length, y}, (DcStroke){.color = PFD_WHITE, .width = 2.5f});

        if (feet % 100 == 0) {
            char label[8];
            snprintf(label, sizeof(label), "%d", feet);
            pfd_text(ctx, (DcVec2){left + size.x - 6.0f, y}, label, 21.0f, PFD_WHITE, DC_ALIGN_RIGHT);
        }
    }

    //- selected altitude bug, pinned to the tape's ends when off scale
    float bug_y = pfd_clamp(middle_y + (selected_altitude - altitude) * px_per_foot, position.y, position.y + size.y);
    DcVec2 bug_top[4] = {{left, bug_y + 4.0f}, {left + 14.0f, bug_y + 13.0f}, {left + 14.0f, bug_y + 21.0f}, {left, bug_y + 21.0f}};
    DcVec2 bug_bottom[4] = {{left, bug_y - 21.0f}, {left + 14.0f, bug_y - 21.0f}, {left + 14.0f, bug_y - 13.0f}, {left, bug_y - 4.0f}};
    dc_draw->convex_polygon_filled(ctx, bug_top, 4, PFD_CYAN);
    dc_draw->convex_polygon_filled(ctx, bug_bottom, 4, PFD_CYAN);
    pfd_clip_end(ctx);

    //- trend line: from the current altitude to the altitude six seconds from now
    float trend_length = pfd_clamp(trend, -250.0f, 250.0f) * px_per_foot;
    dc_draw->line(ctx, (DcVec2){left - 4.0f, middle_y}, (DcVec2){left - 4.0f, middle_y + trend_length}, (DcStroke){.color = PFD_MAGENTA, .width = 4.0f});

    //- the readout, pointing left at the current altitude
    // the last two digits roll in steps of 20 feet, the usual altimeter resolution
    pfd_rolling_readout(ctx, (DcVec2){left - 2.0f, middle_y}, false, size.x + 2.0f, altitude, 20, 2, 26.0f);

    //- selected altitude above the tape, altimeter setting below
    char text[16];
    DcVec2 top_box = {position.x, position.y + size.y + 3.0f};
    dc_draw->rect_filled(ctx, top_box, (DcVec2){size.x, 34.0f}, PFD_BLACK);
    dc_draw->rect(ctx, top_box, (DcVec2){size.x, 34.0f}, (DcStroke){.color = PFD_CYAN, .width = 1.5f});
    snprintf(text, sizeof(text), "%.0f", selected_altitude);
    pfd_text(ctx, (DcVec2){top_box.x + size.x * 0.5f, top_box.y + 17.0f}, text, 24.0f, PFD_CYAN, DC_ALIGN_CENTER);

    DcVec2 bottom_box = {position.x, position.y - 37.0f};
    dc_draw->rect_filled(ctx, bottom_box, (DcVec2){size.x, 34.0f}, PFD_SHADE);
    snprintf(text, sizeof(text), "%.2f IN", barometer);
    pfd_text(ctx, (DcVec2){bottom_box.x + size.x * 0.5f, bottom_box.y + 17.0f}, text, 18.0f, PFD_CYAN, DC_ALIGN_CENTER);
}
