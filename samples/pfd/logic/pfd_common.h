// shared colors, text, and small helpers for the pfd instruments
//
// every instrument file includes this, and logic.c includes every instrument file, so
// the whole display builds as one library from logic.c alone
#ifndef PFD_COMMON_H
#define PFD_COMMON_H

#include "dcapp.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#define PFD_PI 3.14159265358979323846f

//~ colors

static const DcVec4 PFD_PANEL = {0.050f, 0.058f, 0.068f, 1.0f};
static const DcVec4 PFD_TAPE = {0.10f, 0.12f, 0.15f, 0.92f};
static const DcVec4 PFD_BLACK = {0.0f, 0.0f, 0.0f, 1.0f};
static const DcVec4 PFD_WHITE = {0.94f, 0.96f, 0.98f, 1.0f};
static const DcVec4 PFD_GRAY = {0.55f, 0.60f, 0.66f, 1.0f};
static const DcVec4 PFD_CYAN = {0.30f, 0.86f, 0.96f, 1.0f};
static const DcVec4 PFD_YELLOW = {1.0f, 0.80f, 0.12f, 1.0f};
static const DcVec4 PFD_GREEN = {0.24f, 0.78f, 0.34f, 1.0f};
static const DcVec4 PFD_AMBER = {0.96f, 0.72f, 0.16f, 1.0f};
static const DcVec4 PFD_RED = {0.90f, 0.20f, 0.18f, 1.0f};
static const DcVec4 PFD_MAGENTA = {1.0f, 0.31f, 0.85f, 1.0f};
static const DcVec4 PFD_SHADE = {0.04f, 0.055f, 0.07f, 0.62f}; // behind tapes drawn over the horizon

// a colored stretch of a gauge's scale, in the gauge's own units
typedef struct PfdRange {
    float from;
    float to;
    DcVec4 color;
} PfdRange;

//~ helpers

// text centered vertically on position.y; align_x picks which end of the text sits
// on position.x (DC_ALIGN_LEFT, DC_ALIGN_CENTER, or DC_ALIGN_RIGHT)
static void pfd_text(DcDrawContext *ctx, DcVec2 position, const char *text, float size, DcVec4 color, DcAlign align_x) {
    dc_draw->text_ex(ctx, position, text, (DcTextStyle){.color = color, .size = size},
                     (DcPlacement){.local_align_x = align_x, .local_align_y = DC_ALIGN_MIDDLE}, NULL);
}

// a point on a circle, with the angle measured like a compass: 0 is straight up and
// angles grow clockwise. dials and the roll scale are all laid out this way
static DcVec2 pfd_polar(DcVec2 center, float radius, float angle_degrees) {
    float angle = angle_degrees * PFD_PI / 180.0f;
    return (DcVec2){center.x + radius * sinf(angle), center.y + radius * cosf(angle)};
}

// like pfd_polar, with a sideways offset: `along` is the distance out from the center at
// the compass angle, and `across` is measured to the right of that direction. pointers
// and needles that turn about a center are built from these
static DcVec2 pfd_polar_offset(DcVec2 center, float angle_degrees, float along, float across) {
    float angle = angle_degrees * PFD_PI / 180.0f;
    return (DcVec2){
        center.x + along * sinf(angle) + across * cosf(angle),
        center.y + along * cosf(angle) - across * sinf(angle),
    };
}

static float pfd_clamp(float value, float low, float high) {
    return fminf(fmaxf(value, low), high);
}

static DcVec4 pfd_mix(DcVec4 from, DcVec4 to, float t) {
    return (DcVec4){from.r + (to.r - from.r) * t, from.g + (to.g - from.g) * t, from.b + (to.b - from.b) * t, from.a + (to.a - from.a) * t};
}

// everything drawn between these two calls is clipped to the rectangle. tapes use
// this so their scrolling marks disappear at the edges
static void pfd_clip_rect_begin(DcDrawContext *ctx, DcVec2 position, DcVec2 size) {
    dc_draw->stencil_begin(ctx);
    dc_draw->stencil_add(ctx);
    dc_draw->rect_filled(ctx, position, size, dc_stencil_color());
    dc_draw->stencil_draw(ctx);
}

static void pfd_clip_end(DcDrawContext *ctx) {
    dc_draw->stencil_end(ctx);
}

// an odometer-style readout: the leading digits print normally, and the trailing
// digits roll smoothly in a taller window at the box's right end, showing a little of
// the values above and below
//
// * tip: where the box's pointer touches the tape; the box grows away from it
// * points_right: true when the pointer is on the box's right side
// * box_width: the box without its pointer
// * value: the number shown (negative values show as 0)
// * roll_step: what one notch of the rolling column is worth: 1 rolls 0-9, 20 rolls 00, 20, 40...
// * roll_digits: how many trailing digits roll
static void pfd_rolling_readout(DcDrawContext *ctx, DcVec2 tip, bool points_right, float box_width, float value, int roll_step, int roll_digits, float text_size) {
    const float pointer_length = 12.0f;
    const float box_half_height = text_size * 0.8f;
    const float window_half_height = text_size * 1.45f;
    const DcStroke outline_stroke = {.color = PFD_WHITE, .width = 2.0f};

    //- shape: a box with a pointer, and a taller window over the rolling digits
    // side is the direction from the tip into the box
    float side = points_right ? -1.0f : 1.0f;
    float near_x = tip.x + side * pointer_length;
    float far_x = near_x + side * box_width;
    float right = fmaxf(near_x, far_x);

    float column_right = right - 6.0f;
    float column_width = dc_draw->text_size(ctx, roll_digits == 1 ? "0" : "00", (DcTextStyle){.size = text_size}).x;
    DcVec2 window_position = {column_right - column_width - 6.0f, tip.y - window_half_height};
    DcVec2 window_size = {right - window_position.x, 2.0f * window_half_height};

    DcVec2 box[5] = {
        {far_x, tip.y - box_half_height},
        {near_x, tip.y - box_half_height},
        tip,
        {near_x, tip.y + box_half_height},
        {far_x, tip.y + box_half_height},
    };

    // outline both shapes, then fill them slightly inset, which erases the outline
    // where they overlap and leaves one combined border
    dc_draw->polygon(ctx, box, 5, outline_stroke);
    dc_draw->rect(ctx, window_position, window_size, outline_stroke);
    dc_draw->convex_polygon_filled(ctx, box, 5, PFD_BLACK);
    dc_draw->rect_filled(ctx, (DcVec2){window_position.x + 1.0f, window_position.y + 1.0f}, (DcVec2){window_size.x - 2.0f, window_size.y - 2.0f}, PFD_BLACK);

    //- the rolling digits
    // the values one notch above and below scroll through the window as the value
    // changes; the window clips them
    if (value < 0.0f) value = 0.0f;
    int roll_modulo = 1;
    for (int ii = 0; ii < roll_digits; ii++) {
        roll_modulo *= 10;
    }

    float line_height = text_size * 1.1f;
    float notches = value / (float)roll_step;
    float base = floorf(notches);
    float fraction = notches - base;

    pfd_clip_rect_begin(ctx, (DcVec2){window_position.x + 2.0f, window_position.y + 2.0f}, (DcVec2){window_size.x - 4.0f, window_size.y - 4.0f});
    for (int notch = -2; notch <= 2; notch++) {
        int shown = (((int)base + notch) * roll_step) % roll_modulo;
        if (shown < 0) shown += roll_modulo;

        char text[8];
        snprintf(text, sizeof(text), "%0*d", roll_digits, shown);
        pfd_text(ctx, (DcVec2){column_right, tip.y + ((float)notch - fraction) * line_height}, text, text_size, PFD_WHITE, DC_ALIGN_RIGHT);
    }
    pfd_clip_end(ctx);

    //- the leading digits, printed normally to the window's left
    int leading = (int)(value / (float)roll_modulo);
    if (leading > 0) {
        char text[16];
        snprintf(text, sizeof(text), "%d", leading);
        pfd_text(ctx, (DcVec2){window_position.x - 3.0f, tip.y}, text, text_size * 1.1f, PFD_WHITE, DC_ALIGN_RIGHT);
    }
}

#endif
