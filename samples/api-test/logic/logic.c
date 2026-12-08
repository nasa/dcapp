#include "dcapp.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// lifecycle checks, three DrawFunction groups, then the helper implementations
// _require_api_tables() is a flat inventory so a new public API entry is one obvious edit

#define REQUIRE(condition) \
    _require((condition), #condition, __FILE__, __LINE__)
#define REQUIRE_API(table, member) \
    _require((table) != NULL && (table)->member != NULL, #table "->" #member, __FILE__, __LINE__)

//~ state

typedef struct _ApiTestState {
    DcTextureId texture;
    DcVec2 texture_size;
    DcPlanetBreadcrumbsHandle breadcrumbs;
    unsigned int update_count;
    unsigned int function_call_count;
    unsigned int graphics_call_count;
    unsigned int resources_call_count;
    unsigned int planet_call_count;
    bool initialized;
    bool arguments_checked;
    bool texture_checked;
    bool planet_checked;
} _ApiTestState;

static _ApiTestState _state;

//~ declarations

static void _require(bool condition, const char *expression, const char *file, int line);
static void _require_generated_bindings(DcAppContext *app_ctx);
static void _require_generated_helpers(void);
static void _require_api_tables(void);
static void _require_string_binding(char (*binding)[256]);
static void _require_integer_binding(int *binding);
static void _require_double_binding(double *binding);
static void _require_boolean_binding(bool *binding);
static void _check_draw_arguments(const DcDrawFuncArgs *args);
static void _initialize_texture(DcAppContext *app_ctx);
static void _check_planet_data_api(DcAppContext *app_ctx);

//~ lifecycle

void display_init(DcAppContext *app_ctx, void **user_data) {
    REQUIRE(app_ctx != NULL);
    REQUIRE(user_data != NULL);

    _state = (_ApiTestState){0};
    *user_data = &_state;

    REQUIRE(app_ctx == dc_app_ctx);
    _require_generated_bindings(app_ctx);
    _require_generated_helpers();
    _require_api_tables();
    _initialize_texture(app_ctx);
    _check_planet_data_api(app_ctx);

    _state.initialized = true;
}

void display_draw(DcAppContext *app_ctx, void *user_data) {
    REQUIRE(app_ctx == dc_app_ctx);
    REQUIRE(user_data == &_state);
    REQUIRE(_state.initialized);
    _state.update_count++;
}

void display_close(DcAppContext *app_ctx, void *user_data) {
    REQUIRE(app_ctx == dc_app_ctx);
    REQUIRE(user_data == &_state);
    REQUIRE(_state.initialized);
    REQUIRE(_state.update_count > 0);
    REQUIRE(_state.function_call_count > 0);
    REQUIRE(_state.graphics_call_count > 0);
    REQUIRE(_state.resources_call_count > 0);
    REQUIRE(_state.planet_call_count > 0);
    REQUIRE(_state.arguments_checked);
    REQUIRE(_state.texture_checked);
    REQUIRE(_state.planet_checked);

    fprintf(stdout, "[api-test] PASS (%u logic updates)\n", _state.update_count);
    fflush(stdout);
}

//~ callbacks

void api_test_function(DcAppContext *app_ctx, void *user_data) {
    REQUIRE(app_ctx == dc_app_ctx);
    REQUIRE(user_data == &_state);
    REQUIRE(_state.initialized);

    _state.function_call_count++;
    snprintf(*API_TEST_STATUS, sizeof(*API_TEST_STATUS), "Function callback: PASS");
}

//~ draw functions

void draw_api_test_graphics(DcDrawContext *draw_ctx, const DcDrawFuncArgs *args, void *user_data) {
    REQUIRE(draw_ctx != NULL);
    REQUIRE(user_data == &_state);
    REQUIRE(_state.initialized);
    _check_draw_arguments(args);
    _state.graphics_call_count++;

    const DcDrawArea *area = dc_draw->get_area(draw_ctx);
    REQUIRE(area != NULL);
    REQUIRE(area->size.x > 0.0f);
    REQUIRE(area->size.y > 0.0f);

    const DcStroke blue_stroke = {
        .color = {0.42f, 0.76f, 1.0f, 1.0f},
        .width = 2.0f,
    };
    const DcVec4 blue_fill = {0.16f, 0.38f, 0.62f, 0.90f};
    const DcVec2 points[] = {
        {20.0f, 38.0f},
        {64.0f, 112.0f},
        {108.0f, 44.0f},
    };

    dc_draw->line(draw_ctx, (DcVec2){20.0f, 30.0f}, (DcVec2){108.0f, 30.0f}, blue_stroke);
    dc_draw->polyline(draw_ctx, points, 3, blue_stroke);
    dc_draw->polygon(draw_ctx, points, 3, blue_stroke);
    dc_draw->convex_polygon_filled(draw_ctx, points, 3, (DcVec4){0.12f, 0.30f, 0.48f, 0.45f});
    dc_draw->quad_filled(
        draw_ctx,
        (DcVec2){130.0f, 36.0f},
        (DcVec2){200.0f, 44.0f},
        (DcVec2){188.0f, 104.0f},
        (DcVec2){120.0f, 94.0f},
        (DcVec4){0.44f, 0.24f, 0.62f, 0.82f});
    dc_draw->circle(draw_ctx, (DcVec2){240.0f, 75.0f}, 36.0f, blue_stroke);
    dc_draw->ellipse_filled(draw_ctx, (DcVec2){318.0f, 76.0f}, (DcVec2){44.0f, 28.0f}, (DcVec4){0.28f, 0.56f, 0.38f, 0.88f});

    DcDrawResult result = {0};
    dc_draw->rounded_rect_filled_ex(
        draw_ctx,
        (DcVec2){390.0f, 76.0f},
        (DcVec2){64.0f, 64.0f},
        10.0f,
        blue_fill,
        (DcPlacement){.local_align_x = DC_ALIGN_CENTER, .local_align_y = DC_ALIGN_MIDDLE},
        &result);
    REQUIRE(dc_draw->container_push_area(draw_ctx, &result.area));
    dc_draw->text_ex(
        draw_ctx,
        (DcVec2){0.0f, 0.0f},
        "area",
        (DcTextStyle){.color = {1.0f, 1.0f, 1.0f, 1.0f}, .size = 11.0f},
        dc_place_center(),
        NULL);
    dc_draw->container_pop(draw_ctx);

    DcVec2 label_size = dc_draw->text_size(draw_ctx, "generated args: PASS", (DcTextStyle){.size = 11.0f});
    REQUIRE(label_size.x > 0.0f);
    REQUIRE(label_size.y > 0.0f);
    dc_draw->text(draw_ctx, (DcVec2){20.0f, 12.0f}, "generated args: PASS", (DcTextStyle){.color = {0.64f, 0.92f, 0.72f, 1.0f}, .size = 11.0f});

    REQUIRE(dc_draw->stencil_begin(draw_ctx));
    dc_draw->stencil_add(draw_ctx);
    dc_draw->circle_filled(draw_ctx, (DcVec2){390.0f, 128.0f}, 18.0f, dc_stencil_color());
    dc_draw->stencil_remove(draw_ctx);
    dc_draw->circle_filled(draw_ctx, (DcVec2){390.0f, 128.0f}, 7.0f, dc_stencil_color());
    dc_draw->stencil_draw(draw_ctx);
    dc_draw->rect_filled(draw_ctx, (DcVec2){370.0f, 108.0f}, (DcVec2){40.0f, 40.0f}, (DcVec4){0.96f, 0.64f, 0.24f, 1.0f});
    dc_draw->stencil_end(draw_ctx);
}

void draw_api_test_resources(DcDrawContext *draw_ctx, const DcDrawFuncArgs *args, void *user_data) {
    (void)args;
    REQUIRE(draw_ctx != NULL);
    REQUIRE(user_data == &_state);
    REQUIRE(_state.initialized);
    REQUIRE(_state.texture != 0);
    _state.resources_call_count++;

    DcVec2 image_size = {150.0f, 80.0f};
    if (_state.texture_size.x > 0.0f) {
        image_size.y = image_size.x * _state.texture_size.y / _state.texture_size.x;
    }
    dc_draw->image(draw_ctx, _state.texture, (DcVec2){20.0f, 44.0f}, image_size, (DcVec4){1.0f, 1.0f, 1.0f, 1.0f});
    dc_draw->image_ex(
        draw_ctx,
        _state.texture,
        (DcVec2){220.0f, 86.0f},
        (DcVec2){88.0f, 48.0f},
        (DcVec4){1.0f, 1.0f, 1.0f, 0.80f},
        (DcPlacement){.local_align_x = DC_ALIGN_CENTER, .local_align_y = DC_ALIGN_MIDDLE},
        NULL);

    // the same texture wrapped on a sphere, placed by its center and by its corner
    dc_draw->sphere_textured(draw_ctx, _state.texture, (DcVec2){196.0f, 146.0f}, 16.0f, (DcVec3){.roll = 20.0f, .pitch = 30.0f, .yaw = 40.0f}, DC_ROTATION_ORDER_ROLL_PITCH_YAW, (DcVec4){1.0f, 1.0f, 1.0f, 1.0f});
    DcDrawResult sphere_result = {0};
    dc_draw->sphere_textured_ex(
        draw_ctx,
        _state.texture,
        (DcVec2){222.0f, 130.0f},
        16.0f,
        (DcVec3){.pitch = -30.0f},
        DC_ROTATION_ORDER_YAW_PITCH_ROLL,
        (DcVec4){1.0f, 1.0f, 1.0f, 1.0f},
        (DcPlacement){.local_align_x = DC_ALIGN_LEFT, .local_align_y = DC_ALIGN_BOTTOM},
        &sphere_result);
    REQUIRE(sphere_result.area.size.x == 32.0f);

    const char *id = "api_test_mouse_target";
    const DcVec2 polygon[] = {
        {310.0f, 42.0f},
        {400.0f, 42.0f},
        {382.0f, 126.0f},
        {326.0f, 126.0f},
    };
    const DcPlacement centered = {
        .local_align_x = DC_ALIGN_CENTER,
        .local_align_y = DC_ALIGN_MIDDLE,
    };

    dc_mouse->rect(draw_ctx, id, (DcVec2){310.0f, 42.0f}, (DcVec2){90.0f, 84.0f});
    dc_mouse->circle(draw_ctx, "api_test_circle", (DcVec2){355.0f, 84.0f}, 32.0f);
    dc_mouse->ellipse(draw_ctx, "api_test_ellipse", (DcVec2){355.0f, 84.0f}, (DcVec2){42.0f, 28.0f});
    dc_mouse->polygon(draw_ctx, "api_test_polygon", polygon, 4, (DcVec2){0.0f, 0.0f});
    dc_mouse->rect_ex(draw_ctx, "api_test_rect_ex", (DcVec2){355.0f, 84.0f}, (DcVec2){90.0f, 84.0f}, centered);
    dc_mouse->circle_ex(draw_ctx, "api_test_circle_ex", (DcVec2){355.0f, 84.0f}, 32.0f, centered);
    dc_mouse->ellipse_ex(draw_ctx, "api_test_ellipse_ex", (DcVec2){355.0f, 84.0f}, (DcVec2){42.0f, 28.0f}, centered);
    dc_mouse->polygon_ex(draw_ctx, "api_test_polygon_ex", polygon, 4, (DcVec2){0.0f, 0.0f}, centered);

    (void)dc_mouse->hovered(draw_ctx, id);
    (void)dc_mouse->pressed(draw_ctx, id);
    (void)dc_mouse->released(draw_ctx, id);
    (void)dc_mouse->active(draw_ctx, id);
    (void)dc_mouse->clicked(draw_ctx, id);
    (void)dc_mouse->down(draw_ctx);
    REQUIRE(dc_mouse->get_state(draw_ctx) != NULL);

    dc_draw->polygon(draw_ctx, polygon, 4, (DcStroke){.color = {0.44f, 0.92f, 0.58f, 1.0f}, .width = 2.0f});
    dc_draw->text(draw_ctx, (DcVec2){20.0f, 18.0f}, "texture + mouse calls: PASS", (DcTextStyle){.color = {0.64f, 0.94f, 0.72f, 1.0f}, .size = 11.0f});
}

void draw_api_test_planet(DcDrawContext *draw_ctx, const DcDrawFuncArgs *args, void *user_data) {
    (void)args;
    REQUIRE(draw_ctx != NULL);
    REQUIRE(user_data == &_state);
    REQUIRE(_state.initialized);
    REQUIRE(_state.planet_checked);
    _state.planet_call_count++;

    // null views keep this dataset-independent while type-checking both generated PlanetImage signatures
    dc_draw->planet_image_geodetic(draw_ctx, NULL, 0.0, 0.0, 0.0, _state.texture, (DcVec2){100.0f, 50.0f}, 30.0f, 0.0f, false, (DcVec4){1.0f, 1.0f, 1.0f, 1.0f});
    dc_draw->planet_image_cartesian(draw_ctx, NULL, (DcVec3d){0}, _state.texture, (DcVec2){100.0f, 50.0f}, 15.0f, 90.0f, true, (DcVec4){1.0f, 1.0f, 1.0f, 1.0f});

    dc_draw->rounded_rect_filled(draw_ctx, (DcVec2){20.0f, 54.0f}, (DcVec2){392.0f, 86.0f}, 8.0f, (DcVec4){0.16f, 0.13f, 0.08f, 0.95f});
    dc_draw->text(draw_ctx, (DcVec2){40.0f, 104.0f}, "20 planet API entries wired", (DcTextStyle){.color = {1.0f, 0.88f, 0.58f, 1.0f}, .size = 14.0f});
    dc_draw->text(
        draw_ctx,
        (DcVec2){40.0f, 76.0f},
        "cartesian breadcrumb create/update/get/clear: PASS",
        (DcTextStyle){.color = {0.76f, 0.72f, 0.58f, 1.0f}, .size = 10.0f});
}

//~ helpers

static void _require(bool condition, const char *expression, const char *file, int line) {
    if (condition) return;

    fprintf(stderr, "[api-test] FAIL: %s (%s:%d)\n", expression, file, line);
    fflush(stderr);
    exit(EXIT_FAILURE);
}

static void _require_generated_bindings(DcAppContext *app_ctx) {
    // typed calls turn a wrong generated pointer type into a build error
    _require_string_binding(API_TEST_STRING);
    _require_string_binding(API_TEST_STATUS);
    _require_integer_binding(API_TEST_INTEGER);
    _require_double_binding(API_TEST_DOUBLE);
    _require_boolean_binding(API_TEST_BOOLEAN);
    _require_double_binding(_API_TEST_LEADING_UNDERSCORE);

    REQUIRE(strcmp(*API_TEST_STRING, "generated string") == 0);
    REQUIRE(strcmp(*API_TEST_STATUS, "waiting for first frame") == 0);
    REQUIRE(*API_TEST_INTEGER == 7);
    REQUIRE(*API_TEST_DOUBLE == 2.5);
    REQUIRE(*API_TEST_BOOLEAN);
    REQUIRE(*_API_TEST_LEADING_UNDERSCORE == 9.25);

    REQUIRE(dc_get_variable("API_TEST_STRING") == API_TEST_STRING);
    REQUIRE(dc_app->get_variable(app_ctx, "API_TEST_INTEGER") == API_TEST_INTEGER);
    REQUIRE(dc_app->get_variable(app_ctx, "API_TEST_DOUBLE") == API_TEST_DOUBLE);
    REQUIRE(dc_app->get_variable(app_ctx, "API_TEST_BOOLEAN") == API_TEST_BOOLEAN);
}

static void _require_generated_helpers(void) {
    const DcVec4 stencil = dc_stencil_color();
    REQUIRE(stencil.r == 0.0f);
    REQUIRE(stencil.g == 0.0f);
    REQUIRE(stencil.b == 0.0f);
    REQUIRE(stencil.a == 1.0f);

    const DcPlacement placements[] = {
        dc_place_center(),
        dc_place_left(),
        dc_place_right(),
        dc_place_top(),
        dc_place_bottom(),
        dc_place_top_left(),
        dc_place_top_right(),
        dc_place_bottom_left(),
        dc_place_bottom_right(),
    };
    for (size_t ii = 0; ii < sizeof(placements) / sizeof(placements[0]); ii++) {
        REQUIRE(placements[ii].parent_align_x != DC_ALIGN_UNDEFINED);
        REQUIRE(placements[ii].parent_align_y != DC_ALIGN_UNDEFINED);
        REQUIRE(placements[ii].local_align_x != DC_ALIGN_UNDEFINED);
        REQUIRE(placements[ii].local_align_y != DC_ALIGN_UNDEFINED);
    }
}

static void _require_api_tables(void) {
    // every generated field is named here, so a missing declaration or an unwired host entry fails in one obvious place
    REQUIRE_API(dc_app, get_variable);

    REQUIRE_API(dc_draw, get_area);
    REQUIRE_API(dc_draw, line);
    REQUIRE_API(dc_draw, polyline);
    REQUIRE_API(dc_draw, polygon);
    REQUIRE_API(dc_draw, convex_polygon_filled);
    REQUIRE_API(dc_draw, rounded_polygon);
    REQUIRE_API(dc_draw, rounded_convex_polygon_filled);
    REQUIRE_API(dc_draw, quad);
    REQUIRE_API(dc_draw, quad_filled);
    REQUIRE_API(dc_draw, rounded_quad);
    REQUIRE_API(dc_draw, rounded_quad_filled);
    REQUIRE_API(dc_draw, image);
    REQUIRE_API(dc_draw, rect);
    REQUIRE_API(dc_draw, rect_filled);
    REQUIRE_API(dc_draw, rounded_rect);
    REQUIRE_API(dc_draw, rounded_rect_filled);
    REQUIRE_API(dc_draw, circle);
    REQUIRE_API(dc_draw, circle_filled);
    REQUIRE_API(dc_draw, ellipse);
    REQUIRE_API(dc_draw, ellipse_filled);
    REQUIRE_API(dc_draw, text_size);
    REQUIRE_API(dc_draw, text);
    REQUIRE_API(dc_draw, line_ex);
    REQUIRE_API(dc_draw, polyline_ex);
    REQUIRE_API(dc_draw, polygon_ex);
    REQUIRE_API(dc_draw, convex_polygon_filled_ex);
    REQUIRE_API(dc_draw, rounded_polygon_ex);
    REQUIRE_API(dc_draw, rounded_convex_polygon_filled_ex);
    REQUIRE_API(dc_draw, quad_ex);
    REQUIRE_API(dc_draw, quad_filled_ex);
    REQUIRE_API(dc_draw, rounded_quad_ex);
    REQUIRE_API(dc_draw, rounded_quad_filled_ex);
    REQUIRE_API(dc_draw, image_ex);
    REQUIRE_API(dc_draw, rect_ex);
    REQUIRE_API(dc_draw, rect_filled_ex);
    REQUIRE_API(dc_draw, rounded_rect_ex);
    REQUIRE_API(dc_draw, rounded_rect_filled_ex);
    REQUIRE_API(dc_draw, circle_ex);
    REQUIRE_API(dc_draw, circle_filled_ex);
    REQUIRE_API(dc_draw, ellipse_ex);
    REQUIRE_API(dc_draw, ellipse_filled_ex);
    REQUIRE_API(dc_draw, text_ex);
    REQUIRE_API(dc_draw, container_push);
    REQUIRE_API(dc_draw, container_push_ex);
    REQUIRE_API(dc_draw, container_push_area);
    REQUIRE_API(dc_draw, container_pop);
    REQUIRE_API(dc_draw, stencil_begin);
    REQUIRE_API(dc_draw, stencil_add);
    REQUIRE_API(dc_draw, stencil_remove);
    REQUIRE_API(dc_draw, stencil_draw);
    REQUIRE_API(dc_draw, stencil_end);
    REQUIRE_API(dc_draw, planet_view_geodetic);
    REQUIRE_API(dc_draw, planet_view_cartesian);
    REQUIRE_API(dc_draw, planet_container_push_geodetic);
    REQUIRE_API(dc_draw, planet_container_pop);
    REQUIRE_API(dc_draw, planet_line_local);
    REQUIRE_API(dc_draw, planet_polygon_local);
    REQUIRE_API(dc_draw, planet_convex_polygon_filled_local);
    REQUIRE_API(dc_draw, planet_sphere_geodetic);
    REQUIRE_API(dc_draw, planet_sphere_cartesian);
    REQUIRE_API(dc_draw, planet_line_geodetic);
    REQUIRE_API(dc_draw, planet_line_cartesian);
    REQUIRE_API(dc_draw, planet_polygon_geodetic);
    REQUIRE_API(dc_draw, planet_polygon_cartesian);
    REQUIRE_API(dc_draw, planet_convex_polygon_filled_geodetic);
    REQUIRE_API(dc_draw, planet_convex_polygon_filled_cartesian);
    REQUIRE_API(dc_draw, planet_ellipse_geodetic);
    REQUIRE_API(dc_draw, planet_ellipse_cartesian);
    REQUIRE_API(dc_draw, planet_ellipse_filled_geodetic);
    REQUIRE_API(dc_draw, planet_ellipse_filled_cartesian);
    REQUIRE_API(dc_draw, planet_image_geodetic);
    REQUIRE_API(dc_draw, planet_image_cartesian);
    REQUIRE_API(dc_draw, planet_text_geodetic);
    REQUIRE_API(dc_draw, planet_text_cartesian);
    REQUIRE_API(dc_draw, planet_geojson);

    REQUIRE_API(dc_mouse, rect);
    REQUIRE_API(dc_mouse, circle);
    REQUIRE_API(dc_mouse, ellipse);
    REQUIRE_API(dc_mouse, polygon);
    REQUIRE_API(dc_mouse, rect_ex);
    REQUIRE_API(dc_mouse, circle_ex);
    REQUIRE_API(dc_mouse, ellipse_ex);
    REQUIRE_API(dc_mouse, polygon_ex);
    REQUIRE_API(dc_mouse, hovered);
    REQUIRE_API(dc_mouse, pressed);
    REQUIRE_API(dc_mouse, released);
    REQUIRE_API(dc_mouse, active);
    REQUIRE_API(dc_mouse, clicked);
    REQUIRE_API(dc_mouse, down);
    REQUIRE_API(dc_mouse, get_state);

    REQUIRE_API(dc_texture, load_image);
    REQUIRE_API(dc_texture, get_size);

    REQUIRE_API(dc_planet, get_planet_by_id);
    REQUIRE_API(dc_planet, create_planet);
    REQUIRE_API(dc_planet, create_planet_with_id);
    REQUIRE_API(dc_planet, set_texture_geodetic);
    REQUIRE_API(dc_planet, set_texture_cartesian);
    REQUIRE_API(dc_planet, set_texture_projected);
    REQUIRE_API(dc_planet, set_texture_geodetic_slot);
    REQUIRE_API(dc_planet, set_texture_cartesian_slot);
    REQUIRE_API(dc_planet, set_texture_projected_slot);
    REQUIRE_API(dc_planet, clear_texture);
    REQUIRE_API(dc_planet, set_light_direction);
    REQUIRE_API(dc_planet, create_view_geodetic);
    REQUIRE_API(dc_planet, create_view_cartesian);
    REQUIRE_API(dc_planet, set_view_shaders);
    REQUIRE_API(dc_planet, load_geojson);
    REQUIRE_API(dc_planet, create_breadcrumbs);
    REQUIRE_API(dc_planet, update_breadcrumbs_geodetic);
    REQUIRE_API(dc_planet, update_breadcrumbs_cartesian);
    REQUIRE_API(dc_planet, clear_breadcrumbs);
    REQUIRE_API(dc_planet, get_breadcrumbs_points);
}

static void _require_string_binding(char (*binding)[256]) {
    REQUIRE(binding != NULL);
}

static void _require_integer_binding(int *binding) {
    REQUIRE(binding != NULL);
}

static void _require_double_binding(double *binding) {
    REQUIRE(binding != NULL);
}

static void _require_boolean_binding(bool *binding) {
    REQUIRE(binding != NULL);
}

static void _check_draw_arguments(const DcDrawFuncArgs *args) {
    REQUIRE(args != NULL);
    REQUIRE(args->count == 4);
    REQUIRE(args->values != NULL);

    REQUIRE(args->values[0].type == DC_VALUE_TYPE_STRING);
    REQUIRE(strcmp(args->values[0].as_string, *API_TEST_STRING) == 0);
    REQUIRE(args->values[1].type == DC_VALUE_TYPE_INTEGER);
    REQUIRE(args->values[1].as_int == *API_TEST_INTEGER);
    REQUIRE(args->values[2].type == DC_VALUE_TYPE_DOUBLE);
    REQUIRE(args->values[2].as_double == *API_TEST_DOUBLE);
    REQUIRE(args->values[3].type == DC_VALUE_TYPE_BOOLEAN);
    REQUIRE(args->values[3].as_bool == *API_TEST_BOOLEAN);

    _state.arguments_checked = true;
}

static void _initialize_texture(DcAppContext *app_ctx) {
    _state.texture = dc_texture->load_image(app_ctx, "../../assets/nasa.png", &_state.texture_size);
    REQUIRE(_state.texture != 0);
    REQUIRE(_state.texture_size.x > 0.0f);
    REQUIRE(_state.texture_size.y > 0.0f);

    DcVec2 queried_size = {0};
    REQUIRE(dc_texture->get_size(app_ctx, _state.texture, &queried_size));
    REQUIRE(queried_size.x == _state.texture_size.x);
    REQUIRE(queried_size.y == _state.texture_size.y);
    _state.texture_checked = true;
}

static void _check_planet_data_api(DcAppContext *app_ctx) {
    REQUIRE(dc_planet->get_planet_by_id(app_ctx, "api-test-missing-planet") == NULL);

    _state.breadcrumbs = dc_planet->create_breadcrumbs(app_ctx, DC_PLANET_CRS_CARTESIAN, 4, 0.0f);
    REQUIRE(_state.breadcrumbs != NULL);
    REQUIRE(dc_planet->update_breadcrumbs_cartesian(_state.breadcrumbs, (DcVec3d){1.0, 2.0, 3.0}));
    REQUIRE(dc_planet->update_breadcrumbs_cartesian(_state.breadcrumbs, (DcVec3d){4.0, 5.0, 6.0}));

    DcPlanetBreadcrumbsPoints points = dc_planet->get_breadcrumbs_points(_state.breadcrumbs);
    REQUIRE(points.crs == DC_PLANET_CRS_CARTESIAN);
    REQUIRE(points.count == 2);
    REQUIRE(points.points != NULL);
    REQUIRE(points.points[1].x == 4.0);

    dc_planet->clear_breadcrumbs(_state.breadcrumbs);
    points = dc_planet->get_breadcrumbs_points(_state.breadcrumbs);
    REQUIRE(points.count == 0);
    _state.planet_checked = true;
}
