#include "dcapp.h"

#define MAX_STARS 180
#define FIELD_WIDTH 900.0f
#define FIELD_BOTTOM 92.0f
#define FIELD_TOP 600.0f
#define FIELD_HEIGHT (FIELD_TOP - FIELD_BOTTOM)

//~ state

typedef struct _Star {
    float x;
    float y;
    float speed;
    float size;
    DcVec4 color;
} _Star;

static _Star _stars[MAX_STARS];
static uint32_t _rng = 0x31415926u;

//~ declarations

static float _rand_unit(void);
static int _clamp_count(int count);
static void _init_star(int index, bool at_top);
static void _sync_star_count(void);

//~ lifecycle

void display_init(DcAppContext *app_ctx, void **user_data) {
    (void)user_data;
    (void)app_ctx;
    _sync_star_count();
}

void display_draw(DcAppContext *app_ctx, void *user_data) {
    (void)user_data;
    (void)app_ctx;
    _sync_star_count();

    const float dt = 1.0f / 60.0f;
    int count = StarCount ? _clamp_count(*StarCount) : 0;
    for (int ii = 0; ii < count; ii++) {
        _Star *star = &_stars[ii];
        star->y -= star->speed * dt;
        star->x += star->speed * 0.06f * dt;

        if (star->y < FIELD_BOTTOM) {
            _init_star(ii, true);
        } else if (star->x > FIELD_WIDTH) {
            star->x -= FIELD_WIDTH;
        }
    }
}

void display_close(DcAppContext *app_ctx, void *user_data) {
    (void)user_data;
    (void)app_ctx;
}

//~ draw functions

void draw_starfield(DcDrawContext *draw_ctx, const DcDrawFuncArgs *args, void *user_data) {
    (void)user_data;
    (void)args;
    if (!dc_draw) return;

    const DcVec4 background_color = {0.018f, 0.022f, 0.032f, 1.0f};
    dc_draw->rect_filled(draw_ctx, (DcVec2){0.0f, FIELD_BOTTOM}, (DcVec2){FIELD_WIDTH, FIELD_HEIGHT}, background_color);

    int count = StarCount ? _clamp_count(*StarCount) : 0;
    for (int ii = 0; ii < count; ii++) {
        _Star *star = &_stars[ii];
        dc_draw->circle_filled(draw_ctx, (DcVec2){star->x, star->y}, star->size, star->color);

        //- every ninth star gets a sparkle cross
        if ((ii % 9) == 0) {
            float sparkle = star->size * 2.4f;
            DcStroke stroke = {.color = star->color, .width = 0.8f};
            dc_draw->line(draw_ctx, (DcVec2){star->x - sparkle, star->y}, (DcVec2){star->x + sparkle, star->y}, stroke);
            dc_draw->line(draw_ctx, (DcVec2){star->x, star->y - sparkle}, (DcVec2){star->x, star->y + sparkle}, stroke);
        }
    }
}

//~ helpers

static float _rand_unit(void) {
    _rng = _rng * 1664525u + 1013904223u;
    return (float)((_rng >> 8) & 0x00FFFFFFu) / 16777215.0f;
}

static int _clamp_count(int count) {
    if (count < 8) return 8;
    if (count > MAX_STARS) return MAX_STARS;
    return count;
}

static void _init_star(int index, bool at_top) {
    _Star *star = &_stars[index];
    float depth = _rand_unit();
    float warm = _rand_unit();

    star->x = FIELD_WIDTH * _rand_unit();
    star->y = at_top ? FIELD_TOP + 30.0f * _rand_unit() : FIELD_BOTTOM + FIELD_HEIGHT * _rand_unit();
    star->speed = 30.0f + 120.0f * _rand_unit();
    star->size = 1.0f + depth * 2.4f;

    //- tint a few stars warm or cool, the rest near white
    if (warm < 0.16f) {
        star->color = (DcVec4){1.0f, 0.86f, 0.58f, 0.44f + depth * 0.44f};
    } else if (warm > 0.86f) {
        star->color = (DcVec4){0.70f, 0.84f, 1.0f, 0.42f + depth * 0.42f};
    } else {
        star->color = (DcVec4){0.90f, 0.94f, 1.0f, 0.38f + depth * 0.44f};
    }
}

static void _sync_star_count(void) {
    if (!StarCount) return;

    int target_count = _clamp_count(*StarCount);
    if (*StarCount != target_count) *StarCount = target_count;

    for (int ii = 0; ii < target_count; ii++) {
        if (_stars[ii].size <= 0.0f) _init_star(ii, false);
    }
}
