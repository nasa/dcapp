// engine and system gauges
//
// three small building blocks for the panel beside the flight instruments: a round dial,
// a horizontal bar, and a labeled status box. each takes its value and its scale as
// parameters, so one function draws every gauge of its kind

#include "pfd_common.h"

// a round dial: an arc with colored ranges, a needle, and the value printed in a box
//
// * center, radius: where the dial sits and how big it is
// * label, unit: printed under and inside the dial
// * value, min, max: the reading and the ends of the scale
// * ranges, range_count: colored stretches of the scale
// * format: printf format for the value, such as "%.0f"
static void draw_dial_gauge(DcDrawContext *ctx, DcVec2 center, float radius, const char *label, const char *unit, float value, float min, float max, const PfdRange *ranges, int range_count, const char *format) {
    // the scale sweeps 250 degrees, clockwise from lower left to lower right
    const float start_angle = -125.0f;
    const float sweep = 250.0f;
    const DcVec4 track = {0.16f, 0.19f, 0.22f, 1.0f};

    //- the arc: a dark track with the colored ranges over it
    enum {
        SEGMENTS = 50
    };
    DcVec2 points[SEGMENTS + 1];
    for (int range = -1; range < range_count; range++) {
        float from = range < 0 ? 0.0f : (ranges[range].from - min) / (max - min);
        float to = range < 0 ? 1.0f : (ranges[range].to - min) / (max - min);
        for (int ii = 0; ii <= SEGMENTS; ii++) {
            points[ii] = pfd_polar(center, radius, start_angle + sweep * (from + (to - from) * (float)ii / SEGMENTS));
        }
        dc_draw->polyline(ctx, points, SEGMENTS + 1, (DcStroke){.color = range < 0 ? track : ranges[range].color, .width = 12.0f});
    }

    for (int tick = 0; tick <= 10; tick++) {
        float angle = start_angle + sweep * (float)tick / 10.0f;
        dc_draw->line(ctx, pfd_polar(center, radius - 9.0f, angle), pfd_polar(center, radius - 20.0f, angle), (DcStroke){.color = PFD_WHITE, .width = 2.0f});
    }

    //- needle
    float needle_angle = start_angle + sweep * pfd_clamp((value - min) / (max - min), 0.0f, 1.0f);
    dc_draw->line(ctx, pfd_polar(center, -16.0f, needle_angle), pfd_polar(center, radius - 6.0f, needle_angle), (DcStroke){.color = PFD_WHITE, .width = 5.0f});
    dc_draw->circle_filled(ctx, center, 8.0f, PFD_WHITE);

    //- value box, label, and unit
    char text[16];
    snprintf(text, sizeof(text), format, value);
    DcVec2 box_position = {center.x - 44.0f, center.y - 58.0f};
    dc_draw->rounded_rect_filled(ctx, box_position, (DcVec2){88.0f, 32.0f}, 4.0f, PFD_BLACK);
    dc_draw->rounded_rect(ctx, box_position, (DcVec2){88.0f, 32.0f}, 4.0f, (DcStroke){.color = {0.23f, 0.26f, 0.30f, 1.0f}, .width = 1.5f});
    pfd_text(ctx, (DcVec2){center.x, box_position.y + 16.0f}, text, 22.0f, PFD_GREEN, DC_ALIGN_CENTER);
    pfd_text(ctx, (DcVec2){center.x, center.y - 74.0f}, label, 13.0f, PFD_GRAY, DC_ALIGN_CENTER);
    pfd_text(ctx, (DcVec2){center.x, center.y + 28.0f}, unit, 11.0f, PFD_GRAY, DC_ALIGN_CENTER);
}

// a horizontal bar with colored ranges and a marker, labeled above
//
// * position: the left end of the label line; the bar sits just under it
// * width: the bar's length
// * label: printed above the bar's left end
// * value, min, max: the reading and the ends of the scale
// * ranges, range_count: colored stretches of the scale
// * format: printf format for the value and its unit, such as "%.1f GAL"
static void draw_bar_gauge(DcDrawContext *ctx, DcVec2 position, float width, const char *label, float value, float min, float max, const PfdRange *ranges, int range_count, const char *format) {
    char text[24];
    snprintf(text, sizeof(text), format, value);
    pfd_text(ctx, position, label, 13.0f, PFD_GRAY, DC_ALIGN_LEFT);
    pfd_text(ctx, (DcVec2){position.x + width, position.y}, text, 16.0f, PFD_GREEN, DC_ALIGN_RIGHT);

    float bar_y = position.y - 22.0f;
    dc_draw->rect_filled(ctx, (DcVec2){position.x, bar_y}, (DcVec2){width, 10.0f}, (DcVec4){0.10f, 0.12f, 0.15f, 1.0f});
    for (int ii = 0; ii < range_count; ii++) {
        float from = position.x + width * (ranges[ii].from - min) / (max - min);
        float to = position.x + width * (ranges[ii].to - min) / (max - min);
        dc_draw->rect_filled(ctx, (DcVec2){from, bar_y}, (DcVec2){to - from, 10.0f}, ranges[ii].color);
    }

    // the marker: a line through the bar with a triangle under it
    float marker_x = position.x + width * pfd_clamp((value - min) / (max - min), 0.0f, 1.0f);
    dc_draw->line(ctx, (DcVec2){marker_x, bar_y + 12.0f}, (DcVec2){marker_x, bar_y - 2.0f}, (DcStroke){.color = PFD_WHITE, .width = 3.0f});
    DcVec2 marker[3] = {{marker_x, bar_y - 2.0f}, {marker_x + 7.0f, bar_y - 14.0f}, {marker_x - 7.0f, bar_y - 14.0f}};
    dc_draw->convex_polygon_filled(ctx, marker, 3, PFD_WHITE);
}

// a rounded box with a small label over a larger value
static void draw_status_box(DcDrawContext *ctx, DcVec2 position, DcVec2 size, const char *label, const char *value, DcVec4 value_color) {
    dc_draw->rounded_rect_filled(ctx, position, size, 6.0f, (DcVec4){0.024f, 0.031f, 0.043f, 1.0f});
    dc_draw->rounded_rect(ctx, position, size, 6.0f, (DcStroke){.color = {0.16f, 0.19f, 0.22f, 1.0f}, .width = 1.5f});
    pfd_text(ctx, (DcVec2){position.x + size.x * 0.5f, position.y + size.y - 18.0f}, label, 12.0f, PFD_GRAY, DC_ALIGN_CENTER);
    pfd_text(ctx, (DcVec2){position.x + size.x * 0.5f, position.y + 22.0f}, value, 20.0f, value_color, DC_ALIGN_CENTER);
}
