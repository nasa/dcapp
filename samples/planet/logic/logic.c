#include "dcapp.h"

#include <stdio.h>
#include <stdlib.h>

#define BAILLY_LAT -66.82
#define BAILLY_LON -68.90
#define BAILLY_RADIUS 150500.0f
#define CLAVIUS_LAT -58.62
#define CLAVIUS_LON -14.73
#define CLAVIUS_RADIUS 115385.0f
#define MAGINUS_LAT -50.00
#define MAGINUS_LON -6.20
#define MAGINUS_RADIUS 97000.0f
#define SCHILLER_LAT -51.72
#define SCHILLER_LON -39.78
#define SCHILLER_RADIUS 89500.0f
#define HAUSEN_LAT -65.11
#define HAUSEN_LON -88.49
#define HAUSEN_RADIUS 81500.0f
#define SHACKLETON_LAT -89.67
#define SHACKLETON_LON 129.78
#define SHACKLETON_RADIUS 10460.0f
#define LOGIC_PATH_CAPACITY 4096

//~ state

static DcPlanetHandle _planet;
static DcPlanetViewHandle _planet_view;
static DcPlanetBreadcrumbsHandle _orbit_breadcrumbs;
static DcPlanetGeojsonHandle _geojson;
static DcTextureId _image;
static int _texture_refresh = -1;
static int _texture_enabled[DC_PLANET_TEXTURE_SLOT_COUNT] = {-1, -1, -1, -1, -1};
static int _active_shader = -1;

static const char *_texture_files[DC_PLANET_TEXTURE_SLOT_COUNT] = {
    "assets/circle.png",
    "assets/square.png",
    "assets/triangle.png",
    "assets/ring.png",
    "assets/cross.png",
};
static char _texture_paths[DC_PLANET_TEXTURE_SLOT_COUNT][LOGIC_PATH_CAPACITY];

// authored once in a small local grid, the pushed frame supplies scale, rotation, and position
static const DcVec2 _doghouse[] = {
    {-40.0f, -30.0f},
    {40.0f, -30.0f},
    {40.0f, 10.0f},
    {0.0f, 50.0f},
    {-40.0f, 10.0f},
};
#define DOGHOUSE_POINT_COUNT ((uint32_t)(sizeof(_doghouse) / sizeof(_doghouse[0])))

//~ declarations

static float _texture_mpp_for_refresh(int refresh);
static bool _build_dcapp_path(char *path, size_t path_capacity, const char *dcapp_home, const char *relative_path);
static int *_texture_enabled_variable(uint32_t slot);
static int _texture_slot_enabled(uint32_t slot);
static void _update_planet_texture_slot(DcAppContext *app_ctx, uint32_t slot, float mpp);
static void _update_planet_textures(DcAppContext *app_ctx, int refresh);
static void _update_shader(void);

//~ lifecycle

void display_init(DcAppContext *app_ctx, void **user_data) {
    (void)user_data;
    const char *dcapp_home = getenv("DCAPP_HOME");
    if (!dcapp_home || dcapp_home[0] == '\0') return;

    //- resolve asset paths
    char data_path[LOGIC_PATH_CAPACITY] = {0};
    if (!_build_dcapp_path(data_path, sizeof(data_path), dcapp_home, "data/LDEM_45S_400M.planet.json")) return;
    char image_path[LOGIC_PATH_CAPACITY] = {0};
    if (!_build_dcapp_path(image_path, sizeof(image_path), dcapp_home, "assets/triangle.png")) return;
    for (uint32_t slot = 0; slot < DC_PLANET_TEXTURE_SLOT_COUNT; slot++) {
        if (!_build_dcapp_path(_texture_paths[slot], sizeof(_texture_paths[slot]), dcapp_home, _texture_files[slot])) return;
    }

    //- create planet resources
    DcPlanetCreateInfo create_info = {
        .data_path = data_path,
        .mesh_cache_size_mb = 128u,
    };
    _planet = dc_planet->create_planet_with_id(app_ctx, "LogicMoon", create_info);
    _geojson = dc_planet->load_geojson(app_ctx, "assets/geojson_test.geojson");
    _image = dc_texture->load_image(app_ctx, image_path, NULL);
    _update_planet_textures(app_ctx, TextureRefresh ? *TextureRefresh : 0);
    _texture_refresh = TextureRefresh ? *TextureRefresh : -1;
    if (_planet) {
        _planet_view = dc_planet->create_view_geodetic(app_ctx, _planet, 1024, 1024);
        _update_shader();
        _orbit_breadcrumbs = dc_planet->create_breadcrumbs(app_ctx, DC_PLANET_CRS_GEODETIC, 512, 25000.0f);
    }
}

void display_draw(DcAppContext *app_ctx, void *user_data) {
    (void)user_data;
    static double orbit_lon = 315.0;
    static double local_rotation = 0.0;

    //- advance the orbit
    orbit_lon += 0.25;
    if (orbit_lon >= 360.0) orbit_lon -= 360.0;
    local_rotation += 0.5;
    if (local_rotation >= 360.0) local_rotation -= 360.0;

    *OrbitLat = -65.0;
    *OrbitLon = orbit_lon;
    *LocalRotation = local_rotation;

    if (_planet && _orbit_breadcrumbs) dc_planet->update_breadcrumbs_geodetic(_orbit_breadcrumbs, _planet, (DcVec3d){*OrbitLat, *OrbitLon, 50000.0});
    if (_planet && LightY) dc_planet->set_light_direction(_planet, (DcVec3){-1.0f, (float)*LightY, -1.0f});

    _update_shader();

    //- sync textures with xml toggles
    int refresh = TextureRefresh ? *TextureRefresh : 0;
    if (refresh != _texture_refresh) {
        _update_planet_textures(app_ctx, refresh);
        _texture_refresh = refresh;
        return;
    }

    float mpp = _texture_mpp_for_refresh(refresh);
    for (uint32_t slot = 0; slot < DC_PLANET_TEXTURE_SLOT_COUNT; slot++) {
        if (_texture_slot_enabled(slot) != _texture_enabled[slot]) _update_planet_texture_slot(app_ctx, slot, mpp);
    }
}

void display_close(DcAppContext *app_ctx, void *user_data) {
    (void)user_data;
    (void)app_ctx;
}

//~ draw functions

void draw_logic_planet_view(DcDrawContext *draw_ctx, const DcDrawFuncArgs *args, void *user_data) {
    (void)user_data;
    (void)args;

    if (LogicReadout) {
        snprintf(
            *LogicReadout,
            sizeof(*LogicReadout),
            "lat/lon/ele: %.2f %.2f %.0f    rpy: 0.00 0.00 %.2f    local rotation: %.1f",
            *Latitude, *Longitude, *Elevation, *Heading, *LocalRotation);
    }

    const DcDrawArea *area = dc_draw->get_area(draw_ctx);
    DcVec2 size = area ? area->size : (DcVec2){450.0f, 450.0f};

    if (!_planet_view) return;

    //- open the view
    bool use_ortho = *UseOrtho != 0;
    DcPlanetViewOptions options = {0};
    if (Tau) options.tau = (float)*Tau;

    const DcPlacement top_left = {
        .parent_align_x = DC_ALIGN_LEFT,
        .parent_align_y = DC_ALIGN_TOP,
        .local_align_x = DC_ALIGN_LEFT,
        .local_align_y = DC_ALIGN_TOP,
    };
    DcDrawPlanetViewHandle view = dc_draw->planet_view_geodetic(
        draw_ctx,
        _planet_view,
        *Latitude,
        *Longitude,
        *Elevation,
        (DcVec3){.roll = 0.0f, .pitch = 0.0f, .yaw = (float)*Heading},
        60.0f,
        use_ortho,
        options,
        (DcVec2){0.0f, 0.0f},
        size,
        top_left,
        0);
    if (!view) return;

    //- geojson and image overlays
    if (_geojson) {
        DcPlanetGeojsonStyle geojson_style = {0};
        geojson_style.flags = DC_PLANET_GEOJSON_STYLE_FLAGS_LINE_COLOR | DC_PLANET_GEOJSON_STYLE_FLAGS_FILL_COLOR | DC_PLANET_GEOJSON_STYLE_FLAGS_LINE_WIDTH;
        geojson_style.height_above_terrain = 1500.0;
        geojson_style.line_width = 2.2f;
        geojson_style.line_color = (DcVec4){0.25f, 0.70f, 1.0f, 0.90f};
        geojson_style.fill_color = (DcVec4){0.25f, 0.70f, 1.0f, 0.10f};
        dc_draw->planet_geojson(draw_ctx, view, _geojson, geojson_style);
    }

    if (_image) dc_draw->planet_image_geodetic(draw_ctx, view, CLAVIUS_LAT, 345.27, 120000.0, _image, (DcVec2){120000.0f, 120000.0f}, 15.0f, (float)*LocalRotation, true, (DcVec4){1.0f, 1.0f, 1.0f, 1.0f});

    //- ellipse
    dc_draw->planet_ellipse_filled_geodetic(draw_ctx, view, -55.0, 335.0, 1500.0, (DcVec2){80000.0f, 40000.0f}, 25.0f, 64, (DcVec4){1.0f, 0.20f, 0.70f, 0.12f});
    dc_draw->planet_ellipse_geodetic(draw_ctx, view, -55.0, 335.0, 1500.0, (DcVec2){80000.0f, 40000.0f}, 25.0f, 64, 2.5f, (DcVec4){1.0f, 0.35f, 0.80f, 0.90f});

    //- orbit trail and marker
    const DcVec4 orbit_color = {1.0f, 0.75f, 0.18f, 1.0f};
    DcPlanetBreadcrumbsPoints orbit_trail = dc_planet->get_breadcrumbs_points(_orbit_breadcrumbs);
    if (orbit_trail.count >= 2 && orbit_trail.crs == DC_PLANET_CRS_GEODETIC) {
        DcStroke trail_stroke = {.color = {1.0f, 0.75f, 0.18f, 0.85f}, .width = 3.5f, .pattern = 0xF0};
        dc_draw->planet_line_geodetic(draw_ctx, view, orbit_trail.points, orbit_trail.count, trail_stroke);
    }
    dc_draw->planet_sphere_geodetic(draw_ctx, view, *OrbitLat, *OrbitLon, 50000.0, 18000.0, orbit_color);

    //- local doghouse riding the orbit
    DcPlanetLocalTransform doghouse_transform = {
        .scale = 2000.0f,
        .rotation_degrees = (float)*LocalRotation,
    };
    if (dc_draw->planet_container_push_geodetic(draw_ctx, view, *OrbitLat, *OrbitLon, 60000.0, doghouse_transform)) {
        DcStroke doghouse_stroke = {.color = orbit_color, .width = 2.1f, .pattern = 0xAA};
        dc_draw->planet_convex_polygon_filled_local(draw_ctx, _doghouse, DOGHOUSE_POINT_COUNT, (DcVec4){1.0f, 0.45f, 0.10f, 0.22f});
        dc_draw->planet_polygon_local(draw_ctx, _doghouse, DOGHOUSE_POINT_COUNT, doghouse_stroke);
        dc_draw->planet_container_pop(draw_ctx);
    }

    //- crater markers and labels
    const DcTextStyle large_label = {.color = {1.0f, 0.92f, 0.62f, 1.0f}, .size = 30000.0f};
    const DcTextStyle small_label = {.color = {1.0f, 0.92f, 0.62f, 1.0f}, .size = 28000.0f};
    const DcTextStyle shackleton_label = {.color = {1.0f, 0.4f, 1.0f, 1.0f}, .size = 30000.0f};
    dc_draw->planet_sphere_geodetic(draw_ctx, view, BAILLY_LAT, BAILLY_LON, 1000.0, BAILLY_RADIUS, (DcVec4){1.0f, 0.78f, 0.18f, 0.18f});
    dc_draw->planet_sphere_geodetic(draw_ctx, view, CLAVIUS_LAT, CLAVIUS_LON, 1000.0, CLAVIUS_RADIUS, (DcVec4){0.0f, 0.95f, 1.0f, 0.20f});
    dc_draw->planet_sphere_geodetic(draw_ctx, view, MAGINUS_LAT, MAGINUS_LON, 1000.0, MAGINUS_RADIUS, (DcVec4){0.45f, 1.0f, 0.25f, 0.18f});
    dc_draw->planet_sphere_geodetic(draw_ctx, view, SCHILLER_LAT, SCHILLER_LON, 1000.0, SCHILLER_RADIUS, (DcVec4){1.0f, 0.42f, 0.12f, 0.18f});
    dc_draw->planet_sphere_geodetic(draw_ctx, view, HAUSEN_LAT, HAUSEN_LON, 1000.0, HAUSEN_RADIUS, (DcVec4){0.35f, 0.55f, 1.0f, 0.19f});
    dc_draw->planet_sphere_geodetic(draw_ctx, view, SHACKLETON_LAT, SHACKLETON_LON, 1000.0, SHACKLETON_RADIUS, (DcVec4){1.0f, 0.25f, 0.95f, 0.23f});
    dc_draw->planet_text_geodetic(draw_ctx, view, BAILLY_LAT, BAILLY_LON, 85000.0, "Bailly 301 km", large_label);
    dc_draw->planet_text_geodetic(draw_ctx, view, CLAVIUS_LAT, CLAVIUS_LON, 85000.0, "Clavius 231 km", large_label);
    dc_draw->planet_text_geodetic(draw_ctx, view, MAGINUS_LAT, MAGINUS_LON, 85000.0, "Maginus 194 km", small_label);
    dc_draw->planet_text_geodetic(draw_ctx, view, SCHILLER_LAT, SCHILLER_LON, 85000.0, "Schiller 179 km", small_label);
    dc_draw->planet_text_geodetic(draw_ctx, view, HAUSEN_LAT, HAUSEN_LON, 85000.0, "Hausen 163 km", small_label);
    dc_draw->planet_text_geodetic(draw_ctx, view, SHACKLETON_LAT, SHACKLETON_LON, 50000.0, "Shackleton 21 km", shackleton_label);
}

//~ helpers

static float _texture_mpp_for_refresh(int refresh) {
    return refresh ? 4000.0f : 2000.0f;
}

static bool _build_dcapp_path(char *path, size_t path_capacity, const char *dcapp_home, const char *relative_path) {
    int length = snprintf(path, path_capacity, "%s/%s", dcapp_home, relative_path);
    return length >= 0 && (size_t)length < path_capacity;
}

static int *_texture_enabled_variable(uint32_t slot) {
    switch (slot) {
        case 0:
            return HazardMap0Enabled;
        case 1:
            return HazardMap1Enabled;
        case 2:
            return HazardMap2Enabled;
        case 3:
            return HazardMap3Enabled;
        case 4:
            return HazardMap4Enabled;
        default:
            return NULL;
    }
}

static int _texture_slot_enabled(uint32_t slot) {
    int *enabled = _texture_enabled_variable(slot);
    return enabled && *enabled != 0;
}

static void _update_planet_texture_slot(DcAppContext *app_ctx, uint32_t slot, float mpp) {
    int enabled = _texture_slot_enabled(slot);
    if (_planet) {
        if (enabled) {
            dc_planet->set_texture_geodetic_slot(app_ctx, _planet, slot, _texture_paths[slot], -58.62, 345.27, mpp);
        } else {
            dc_planet->clear_texture(_planet, slot);
        }
    }
    _texture_enabled[slot] = enabled;
}

static void _update_planet_textures(DcAppContext *app_ctx, int refresh) {
    float mpp = _texture_mpp_for_refresh(refresh);
    if (TexMpp) *TexMpp = (double)mpp;

    for (uint32_t slot = 0; slot < DC_PLANET_TEXTURE_SLOT_COUNT; slot++) {
        int enabled = _texture_slot_enabled(slot);
        if (enabled || _texture_enabled[slot] > 0) {
            _update_planet_texture_slot(app_ctx, slot, mpp);
        } else {
            _texture_enabled[slot] = enabled;
        }
    }
}

static void _update_shader(void) {
    if (!_planet_view || !RightShader) return;

    int desired = *RightShader;
    if (desired == _active_shader) return;

    bool updated = false;
    if (desired == 1) {
        updated = dc_planet->set_view_shaders(_planet_view, NULL, "shaders/planet_elevation.frag");
    } else if (desired == 2) {
        updated = dc_planet->set_view_shaders(_planet_view, NULL, "shaders/planet_slope.frag");
    } else {
        updated = dc_planet->set_view_shaders(_planet_view, NULL, NULL);
    }

    if (updated) _active_shader = desired;
}
