// horizontal situation indicator (hsi)
//
// a compass card seen from above that turns so the current heading is at the top, under
// a fixed index. on the card: a cyan heading bug on the rim, a green course pointer whose
// middle section slides sideways to show how far off course the aircraft is, and a thin
// cyan bearing pointer aimed at a station
//
// * center, radius: where the card sits and how big it is
// * heading: degrees, 0 is north and the angle grows clockwise
// * heading_bug: selected heading in degrees
// * course: selected course in degrees
// * course_deviation: -1 to 1, where 1 puts the course line two dots to the right
// * bearing: direction to the station in degrees

#include "pfd_common.h"

static const char *HSI_CARDINALS[4] = {"N", "E", "S", "W"};

static void draw_hsi(DcDrawContext *ctx, DcVec2 center, float radius, float heading, float heading_bug, float course, float course_deviation, float bearing) {
    const DcVec4 rim = {0.16f, 0.19f, 0.22f, 1.0f};
    dc_draw->circle_filled(ctx, center, radius, (DcVec4){0.04f, 0.05f, 0.067f, 1.0f});
    dc_draw->circle(ctx, center, radius, (DcStroke){.color = rim, .width = 2.0f});

    //- fixed marks around the card every 45 degrees
    for (int mark = 45; mark < 360; mark += 45) {
        DcVec2 triangle[3] = {
            pfd_polar_offset(center, (float)mark, radius + 4.0f, 0.0f),
            pfd_polar_offset(center, (float)mark, radius + 16.0f, 7.0f),
            pfd_polar_offset(center, (float)mark, radius + 16.0f, -7.0f),
        };
        dc_draw->convex_polygon_filled(ctx, triangle, 3, PFD_GRAY);
    }

    //- the card
    // everything on the card is placed at its compass bearing minus the heading, so the
    // current heading lands at the top
    for (int mark = 0; mark < 360; mark += 5) {
        float angle = (float)mark - heading;
        bool major = mark % 10 == 0;
        dc_draw->line(ctx, pfd_polar(center, radius - 2.0f, angle), pfd_polar(center, radius - (major ? 18.0f : 11.0f), angle),
                      (DcStroke){.color = PFD_WHITE, .width = major ? 2.5f : 1.5f});

        if (mark % 30 == 0) {
            const char *cardinal = mark % 90 == 0 ? HSI_CARDINALS[mark / 90] : NULL;
            char number[4];
            snprintf(number, sizeof(number), "%d", mark / 10);

            // labels turn with the card, so each one reads upright from the center
            dc_draw->text_ex(ctx, pfd_polar(center, radius - 36.0f, angle), cardinal ? cardinal : number,
                             (DcTextStyle){.color = PFD_WHITE, .size = cardinal ? 24.0f : 20.0f},
                             (DcPlacement){.rotation_degrees = -angle, .local_align_x = DC_ALIGN_CENTER, .local_align_y = DC_ALIGN_MIDDLE}, NULL);
        }
    }

    //- heading bug: a notched block on the rim
    float bug_angle = heading_bug - heading;
    for (float side = -1.0f; side <= 1.0f; side += 2.0f) {
        DcVec2 half[4] = {
            pfd_polar_offset(center, bug_angle, radius + 1.0f, side * 13.0f),
            pfd_polar_offset(center, bug_angle, radius + 1.0f, side * 4.0f),
            pfd_polar_offset(center, bug_angle, radius - 12.0f, 0.0f),
            pfd_polar_offset(center, bug_angle, radius - 12.0f, side * 13.0f),
        };
        dc_draw->convex_polygon_filled(ctx, half, 4, PFD_CYAN);
    }

    //- bearing pointer: a thin line through the card with an arrowhead
    const DcStroke bearing_stroke = {.color = PFD_CYAN, .width = 2.5f};
    float bearing_angle = bearing - heading;
    dc_draw->line(ctx, pfd_polar(center, radius - 22.0f, bearing_angle), pfd_polar(center, 62.0f, bearing_angle), bearing_stroke);
    dc_draw->line(ctx, pfd_polar(center, -62.0f, bearing_angle), pfd_polar(center, -(radius - 22.0f), bearing_angle), bearing_stroke);
    dc_draw->line(ctx, pfd_polar_offset(center, bearing_angle, radius - 36.0f, -9.0f), pfd_polar(center, radius - 22.0f, bearing_angle), bearing_stroke);
    dc_draw->line(ctx, pfd_polar_offset(center, bearing_angle, radius - 36.0f, 9.0f), pfd_polar(center, radius - 22.0f, bearing_angle), bearing_stroke);

    //- course pointer
    // head and tail stay on the course line; the middle bar slides off it by the deviation
    const DcStroke course_stroke = {.color = PFD_GREEN, .width = 5.0f};
    float course_angle = course - heading;
    dc_draw->line(ctx, pfd_polar(center, radius - 40.0f, course_angle), pfd_polar(center, 58.0f, course_angle), course_stroke);
    dc_draw->line(ctx, pfd_polar(center, -58.0f, course_angle), pfd_polar(center, -(radius - 20.0f), course_angle), course_stroke);
    DcVec2 arrow[3] = {
        pfd_polar_offset(center, course_angle, radius - 18.0f, 0.0f),
        pfd_polar_offset(center, course_angle, radius - 42.0f, 12.0f),
        pfd_polar_offset(center, course_angle, radius - 42.0f, -12.0f),
    };
    dc_draw->convex_polygon_filled(ctx, arrow, 3, PFD_GREEN);

    for (int dot = -2; dot <= 2; dot++) {
        if (dot == 0) continue;
        dc_draw->circle(ctx, pfd_polar_offset(center, course_angle, 0.0f, (float)dot * 24.0f), 5.0f, (DcStroke){.color = PFD_WHITE, .width = 2.0f});
    }
    float deviation_px = pfd_clamp(course_deviation, -1.0f, 1.0f) * 48.0f;
    dc_draw->line(ctx, pfd_polar_offset(center, course_angle, 54.0f, deviation_px), pfd_polar_offset(center, course_angle, -54.0f, deviation_px), course_stroke);

    //- fixed index at the top, and a small airplane in the middle
    DcVec2 index[3] = {
        {center.x, center.y + radius - 2.0f},
        {center.x + 10.0f, center.y + radius + 16.0f},
        {center.x - 10.0f, center.y + radius + 16.0f},
    };
    dc_draw->convex_polygon_filled(ctx, index, 3, PFD_WHITE);

    const DcStroke airplane = {.color = PFD_WHITE, .width = 4.0f};
    dc_draw->line(ctx, (DcVec2){center.x, center.y - 22.0f}, (DcVec2){center.x, center.y + 20.0f}, airplane);
    dc_draw->line(ctx, (DcVec2){center.x - 22.0f, center.y + 2.0f}, (DcVec2){center.x + 22.0f, center.y + 2.0f}, airplane);
    dc_draw->line(ctx, (DcVec2){center.x - 9.0f, center.y - 18.0f}, (DcVec2){center.x + 9.0f, center.y - 18.0f}, airplane);

    //- heading readout above the index
    char text[8];
    snprintf(text, sizeof(text), "%03d\xc2\xb0", ((int)lroundf(heading) % 360 + 360) % 360);
    DcVec2 box_position = {center.x - 42.0f, center.y + radius + 18.0f};
    dc_draw->rect_filled(ctx, box_position, (DcVec2){84.0f, 34.0f}, PFD_BLACK);
    dc_draw->rect(ctx, box_position, (DcVec2){84.0f, 34.0f}, (DcStroke){.color = PFD_WHITE, .width = 2.0f});
    pfd_text(ctx, (DcVec2){center.x, box_position.y + 17.0f}, text, 24.0f, PFD_WHITE, DC_ALIGN_CENTER);
}
