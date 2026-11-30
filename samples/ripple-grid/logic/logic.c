#include "dcapp.h"

#include <math.h>

#define RIPPLE_COUNT 8
#define RIPPLE_LIFETIME 1.45f
#define RIPPLE_SPEED 260.0f

//~ state

typedef struct _Ripple {
    float x;
    float y;
    float age;
    bool active;
} _Ripple;

static float _time;
static int _next_ripple;
static _Ripple _ripples[RIPPLE_COUNT];

//~ lifecycle

void display_init(DcAppContext *app_ctx, void **user_data) {
    (void)user_data;
    (void)app_ctx;
}

void display_draw(DcAppContext *app_ctx, void *user_data) {
    (void)user_data;
    (void)app_ctx;
    _time += 1.0f / 60.0f;
    for (int ii = 0; ii < RIPPLE_COUNT; ii++) {
        if (!_ripples[ii].active) continue;
        _ripples[ii].age += 1.0f / 60.0f;
        if (_ripples[ii].age > RIPPLE_LIFETIME) _ripples[ii].active = false;
    }
}

void display_close(DcAppContext *app_ctx, void *user_data) {
    (void)user_data;
    (void)app_ctx;
}

//~ draw functions

void draw_ripple_grid(DcDrawContext *draw_ctx, const DcDrawFuncArgs *args, void *user_data) {
    (void)user_data;
    (void)args;
    if (!dc_draw || !dc_mouse) return;

    const DcVec4 background_color = {0.040f, 0.045f, 0.052f, 1.0f};
    const DcVec4 strip_color = {0.070f, 0.078f, 0.088f, 0.96f};
    const DcStroke strip_border = {.color = {0.30f, 0.36f, 0.42f, 1.0f}, .width = 1.0f};

    //- spawn a ripple on click
    // xml and DrawFunction hit regions share the same topmost-target rules
    dc_mouse->rect(draw_ctx, "ripple_panel", (DcVec2){0.0f, 0.0f}, (DcVec2){900.0f, 600.0f});
    if (dc_mouse->pressed(draw_ctx, "ripple_panel")) {
        const DcMouse *mouse = dc_mouse->get_state(draw_ctx);
        if (!mouse) return;

        _ripples[_next_ripple] = (_Ripple){
            .x = mouse->position.x,
            .y = mouse->position.y,
            .age = 0.0f,
            .active = true,
        };
        _next_ripple = (_next_ripple + 1) % RIPPLE_COUNT;
    }

    dc_draw->rect_filled(draw_ctx, (DcVec2){0.0f, 0.0f}, (DcVec2){900.0f, 600.0f}, background_color);

    //- square field
    const int cols = 40;
    const int rows = 23;
    const float left = 54.0f;
    const float bottom = 112.0f;
    const float step = 20.0f;
    const DcPlacement centered = {.local_align_x = DC_ALIGN_CENTER, .local_align_y = DC_ALIGN_MIDDLE};

    for (int yy = 0; yy < rows; yy++) {
        for (int xx = 0; xx < cols; xx++) {
            float cx = left + (float)xx * step;
            float cy = bottom + (float)yy * step;
            float nx = (float)xx / (float)(cols - 1);
            float ny = (float)yy / (float)(rows - 1);
            float v = 0.5f + 0.5f * sinf(nx * 14.0f + _time * 1.6f + sinf(ny * 9.0f - _time));
            float hit = 0.0f;

            for (int ii = 0; ii < RIPPLE_COUNT; ii++) {
                if (!_ripples[ii].active) continue;
                float dx = cx - _ripples[ii].x;
                float dy = cy - _ripples[ii].y;
                float radius = _ripples[ii].age * RIPPLE_SPEED;
                float wave = 1.0f - fabsf(sqrtf(dx * dx + dy * dy) - radius) / 28.0f;
                if (wave > 0.0f) hit += wave * (1.0f - _ripples[ii].age / RIPPLE_LIFETIME);
            }
            if (hit > 1.0f) hit = 1.0f;

            float size = 6.0f + v * 9.0f + hit * 9.0f;
            DcVec4 color = {
                0.08f + v * 0.18f + hit * 0.60f,
                0.18f + v * 0.42f + hit * 0.26f,
                0.30f + (1.0f - v) * 0.44f + hit * 0.12f,
                0.88f,
            };
            dc_draw->rect_filled_ex(draw_ctx, (DcVec2){cx, cy}, (DcVec2){size, size}, color, centered, NULL);
        }
    }

    //- ripple rings
    for (int ii = 0; ii < RIPPLE_COUNT; ii++) {
        if (!_ripples[ii].active) continue;
        float life = 1.0f - _ripples[ii].age / RIPPLE_LIFETIME;
        DcStroke ring = {.color = {0.78f, 0.96f, 1.0f, life}, .width = 2.0f};
        dc_draw->circle(draw_ctx, (DcVec2){_ripples[ii].x, _ripples[ii].y}, _ripples[ii].age * RIPPLE_SPEED, ring);
    }

    //- signal strip, clipped to the rounded container
    if (dc_draw->container_push(draw_ctx, (DcVec2){54.0f, 24.0f}, (DcVec2){792.0f, 70.0f}, (DcVec2){792.0f, 70.0f})) {
        dc_draw->rounded_rect_filled(draw_ctx, (DcVec2){0.0f, 0.0f}, (DcVec2){792.0f, 70.0f}, 7.0f, strip_color);

        if (dc_draw->stencil_begin(draw_ctx)) {
            dc_draw->stencil_add(draw_ctx);
            dc_draw->rounded_rect_filled(draw_ctx, (DcVec2){0.0f, 0.0f}, (DcVec2){792.0f, 70.0f}, 7.0f, dc_stencil_color());

            dc_draw->stencil_draw(draw_ctx);
            for (int ii = 0; ii < 96; ii++) {
                float u = (float)ii / 95.0f;
                float h = 10.0f + 36.0f * (0.5f + 0.5f * sinf(u * 28.0f + _time * 3.0f));
                h += 12.0f * (0.5f + 0.5f * cosf(u * 73.0f - _time * 1.7f));
                DcVec4 bar_color = {0.25f + u * 0.55f, 0.82f - u * 0.25f, 0.90f, 0.90f};
                dc_draw->rect_filled(draw_ctx, (DcVec2){22.0f + u * 748.0f, 12.0f}, (DcVec2){5.0f, h}, bar_color);
            }
            dc_draw->stencil_end(draw_ctx);
        }

        dc_draw->rounded_rect(draw_ctx, (DcVec2){0.0f, 0.0f}, (DcVec2){792.0f, 70.0f}, 7.0f, strip_border);
        dc_draw->container_pop(draw_ctx);
    }
}
