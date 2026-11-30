#include "dcapp.h"

#include <math.h>

#define PI 3.14159265358979323846f
#define POINT_COUNT 200
#define WAVE_MARGIN 20.0f

//~ state

static float _phase;

//~ lifecycle

void display_init(DcAppContext *app_ctx, void **user_data) {
    (void)user_data;
    (void)app_ctx;
}

// runs once per frame, before drawing
void display_draw(DcAppContext *app_ctx, void *user_data) {
    (void)user_data;
    (void)app_ctx;
    _phase += 0.05f;
}

void display_close(DcAppContext *app_ctx, void *user_data) {
    (void)user_data;
    (void)app_ctx;
}

//~ draw functions

// runs wherever <DrawFunction Name="draw_sine_wave"> appears in the xml
// args are the <Arg> children in order: amplitude, frequency
// the wave fills whatever container it is placed in
void draw_sine_wave(DcDrawContext *draw_ctx, const DcDrawFuncArgs *args, void *user_data) {
    (void)user_data;
    if (!dc_draw || !args || args->count < 2) return;

    const DcDrawArea *area = dc_draw->get_area(draw_ctx);
    if (!area) return;

    const DcStroke axis_stroke = {.color = {0.25f, 0.30f, 0.36f, 1.0f}, .width = 1.0f};
    const DcStroke wave_stroke = {.color = {0.30f, 0.80f, 1.0f, 1.0f}, .width = 3.0f};

    float amplitude = (float)args->values[0].value_double;
    float frequency = (float)args->values[1].value_double;
    float left = WAVE_MARGIN;
    float width = area->dimensions[0] - 2.0f * WAVE_MARGIN;
    float center_y = area->dimensions[1] * 0.5f;

    //- sample the wave
    DcVec2 points[POINT_COUNT];
    for (int ii = 0; ii < POINT_COUNT; ii++) {
        float t = (float)ii / (float)(POINT_COUNT - 1);
        points[ii].x = left + t * width;
        points[ii].y = center_y + amplitude * sinf(t * frequency * 2.0f * PI - _phase);
    }

    //- draw the axis and the wave
    dc_draw->line(draw_ctx, (DcVec2){left, center_y}, (DcVec2){left + width, center_y}, axis_stroke);
    dc_draw->polyline(draw_ctx, points, POINT_COUNT, wave_stroke);
}
