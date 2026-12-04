// draws what 03-widgets-live declares in xml; the layout numbers and colors below
// must match ../../03-widgets-live/generate.py
#include "dcapp.h"

#include <math.h>
#include <stdio.h>

#define VALUE_COUNT 100
#define CELL_COUNT 1000
#define COLS 25
#define CW 76.8000f
#define CH 27.0000f

static int _frame;
static double _values[VALUE_COUNT];

void display_init(DcAppContext *app_ctx, void **user_data) {
    (void)app_ctx;
    (void)user_data;
}

void display_draw(DcAppContext *app_ctx, void *user_data) {
    (void)app_ctx;
    (void)user_data;

    // every change is a function of the frame count, so each run does the same work
    for (int ii = 0; ii < VALUE_COUNT; ii++) {
        _values[ii] = 100.0 * sin(0.02 * (double)_frame + (double)ii);
    }
    _frame++;
}

void display_close(DcAppContext *app_ctx, void *user_data) {
    (void)app_ctx;
    (void)user_data;
}

void draw_widgets(DcDrawContext *draw_ctx, const DcDrawFuncArgs *args, void *user_data) {
    (void)args;
    (void)user_data;

    const DcVec4 frame_fill = {0.10f, 0.11f, 0.14f, 1.00f};
    const DcStroke frame_line = {.color = {0.35f, 0.38f, 0.45f, 1.00f}, .width = 1.0f};
    const DcVec4 green = {0.20f, 0.85f, 0.30f, 1.00f};
    const DcVec4 red = {0.90f, 0.25f, 0.20f, 1.00f};
    const DcTextStyle text_style = {.color = {0.95f, 0.95f, 0.97f, 1.00f}, .size = 11.0f};
    const DcPlacement text_placement = {.local_align_x = DC_ALIGN_LEFT, .local_align_y = DC_ALIGN_MIDDLE};
    const DcStroke underline = {.color = {0.45f, 0.48f, 0.55f, 1.00f}, .width = 1.0f};
    const DcVec4 amber = {1.00f, 0.70f, 0.15f, 1.00f};

    for (int ii = 0; ii < CELL_COUNT; ii++) {
        const float x = (float)(ii % COLS) * CW;
        const float y = (float)(ii / COLS) * CH;
        const double value = _values[ii % VALUE_COUNT];

        dc_draw->rect_filled(draw_ctx, (DcVec2){x + 1.0f, y + 1.0f}, (DcVec2){CW - 2.0f, CH - 2.0f}, frame_fill);
        dc_draw->rect(draw_ctx, (DcVec2){x + 1.0f, y + 1.0f}, (DcVec2){CW - 2.0f, CH - 2.0f}, frame_line);

        dc_draw->circle_filled(draw_ctx, (DcVec2){x + 10.0f, y + CH / 2.0f}, 5.0f, value > 0.0 ? green : red);

        char text[16];
        snprintf(text, sizeof(text), "%7.2f", value);
        dc_draw->text_ex(draw_ctx, (DcVec2){x + 20.0f, y + CH / 2.0f}, text, text_style, text_placement, NULL);

        dc_draw->line(draw_ctx, (DcVec2){x + 20.0f, y + 5.0f}, (DcVec2){x + CW - 6.0f, y + 5.0f}, underline);
        const DcVec2 marker[3] = {
            {x + CW - 14.0f, y + CH - 6.0f},
            {x + CW - 6.0f, y + CH - 6.0f},
            {x + CW - 10.0f, y + CH - 13.0f},
        };
        dc_draw->convex_polygon_filled(draw_ctx, marker, 3, amber);
    }
}
