// draws what 05-triangles-xml declares in xml; the layout numbers and color formulas
// below must match ../../05-triangles-xml/generate.py
#include "dcapp.h"

#define TRIANGLE_COUNT 10000
#define COLS 125
#define CW 15.3600f
#define CH 13.5000f

void display_init(DcAppContext *app_ctx, void **user_data) {
    (void)app_ctx;
    (void)user_data;
}

void display_draw(DcAppContext *app_ctx, void *user_data) {
    (void)app_ctx;
    (void)user_data;
}

void display_close(DcAppContext *app_ctx, void *user_data) {
    (void)app_ctx;
    (void)user_data;
}

void draw_triangles(DcDrawContext *draw_ctx, const DcDrawFuncArgs *args, void *user_data) {
    (void)args;
    (void)user_data;

    for (int ii = 0; ii < TRIANGLE_COUNT; ii++) {
        const float x = (float)(ii % COLS) * CW;
        const float y = (float)(ii / COLS) * CH;
        const DcVec2 points[3] = {
            {x + 1.0f, y + 1.0f},
            {x + CW - 1.0f, y + 1.0f},
            {x + CW / 2.0f, y + CH - 1.0f},
        };
        const DcVec4 color = {
            0.3f + 0.7f * (float)((ii * 37) % 100) / 100.0f,
            0.3f + 0.7f * (float)((ii * 59) % 100) / 100.0f,
            0.3f + 0.7f * (float)((ii * 83) % 100) / 100.0f,
            1.0f,
        };
        dc_draw->convex_polygon_filled(draw_ctx, points, 3, color);
    }
}
