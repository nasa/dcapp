#include "font.h"

#include "pl.h"
#include "pl_draw_ext.h"
#include "pl_graphics_ext.h"
#include "pl_starter_ext.h"
#include "dc_draw_ext.h"
#include "dc_draw_backend_ext.h"

#include "utils/log.h"
#include "utils/stb_sb.h"

#include <string.h>

//~ sdf configuration

// every font is baked once into the atlas as a distance field and scaled to any
// size in the shader, so the base size only sets how much detail the field holds
#define FONT_SDF_BASE_SIZE 48.0f

// texels of distance stored on each side of the glyph edge; this must cover the
// bold and outline offsets plus the antialiasing band at the smallest sizes
#define FONT_SDF_PADDING 8

// field value at the glyph edge (128/255 ~= 0.5, the shader threshold)
#define FONT_SDF_ON_EDGE 128

static const dcFontRange FONT_RANGE = {
    .iFirstCodePoint = 0x0020,
    .uCharCount = 0x00FF - 0x0020,
};

//~ internal types

struct DcAppFontContext {
    dcFont *default_font;

    // custom ttf fonts collected during xml parsing and loaded during init
    char *sb_paths;       // stretchy buffer of null-terminated path strings
    int *sb_path_offsets; // offset into sb_paths for each font
    dcFont **sb_fonts;    // loaded font pointers (populated during init)
};

//~ extension interfaces

static const plMemoryI *_ext_memory = NULL;
static const plStarterI *_ext_starter = NULL;
static const plGraphicsI *_ext_gfx = NULL;
static const plDrawI *_ext_draw = NULL;
static const dcDrawI *_ext_dc_draw = NULL;
static const dcDrawBackendI *_ext_dc_draw_backend = NULL;

#define PL_ALLOC(x) _ext_memory->tracked_realloc(NULL, (x), __FILE__, __LINE__)
#define PL_FREE(x) _ext_memory->tracked_realloc((x), 0, __FILE__, __LINE__)

//~ internal helpers

static dcFont *_add_sdf_font(dcFontAtlas *font_atlas, const char *path) {
    dcFontConfig font_config = {0};
    font_config.bSdf = true;
    font_config.fSize = FONT_SDF_BASE_SIZE;
    font_config.uHOverSampling = 1;
    font_config.uVOverSampling = 1;
    font_config.ucOnEdgeValue = FONT_SDF_ON_EDGE;
    font_config.iSdfPadding = FONT_SDF_PADDING;
    font_config.uRangeCount = 1;
    font_config.ptRanges = &FONT_RANGE;
    return _ext_dc_draw->add_font_from_file_ttf(font_atlas, font_config, path);
}

//~ font lifecycle

void dc_app_font_init(plApiRegistryI *api_registry) {
    _ext_memory = pl_get_api_latest(api_registry, plMemoryI);
    _ext_starter = pl_get_api_latest(api_registry, plStarterI);
    _ext_gfx = pl_get_api_latest(api_registry, plGraphicsI);
    _ext_draw = pl_get_api_latest(api_registry, plDrawI);
    _ext_dc_draw = pl_get_api_latest(api_registry, dcDrawI);
    _ext_dc_draw_backend = pl_get_api_latest(api_registry, dcDrawBackendI);
}

DcAppFontContext *dc_app_font_context_create(void) {
    DcAppFontContext *fonts = PL_ALLOC(sizeof(*fonts));
    if (!fonts) return NULL;
    memset(fonts, 0, sizeof(*fonts));

    //- reserve the undefined font
    sbpush(fonts->sb_fonts, NULL);
    sbpush(fonts->sb_path_offsets, 0);
    sbpush(fonts->sb_paths, '\0');

    //- create the default draw atlas
    dcFontAtlas *font_atlas = _ext_dc_draw->create_font_atlas();
    _ext_dc_draw->set_font_atlas(font_atlas);

    fonts->default_font = _add_sdf_font(font_atlas, "../../assets/fonts/bitstream-vera-sans/Vera.ttf");

    // custom fonts join this atlas during the build pass

    //- mirror the default sdf font into the pilotlight atlas
    plFontAtlas *pl_atlas = _ext_draw->get_current_font_atlas();
    const plFontRange pl_font_range = {
        .iFirstCodePoint = 0x0020,
        .uCharCount = 0x00FF - 0x0020,
    };
    plFontConfig pl_font_config = {0};
    pl_font_config.bSdf = true;
    pl_font_config.fSize = 25.0f;
    pl_font_config.uHOverSampling = 1;
    pl_font_config.uVOverSampling = 1;
    pl_font_config.ucOnEdgeValue = 180;
    pl_font_config.iSdfPadding = 1;
    pl_font_config.uRangeCount = 1;
    pl_font_config.ptRanges = &pl_font_range;
    plFont *pl_font = _ext_draw->add_font_from_file_ttf(
        pl_atlas,
        pl_font_config,
        "../../assets/fonts/bitstream-vera-sans/Vera.ttf");
    _ext_starter->set_default_font(pl_font);
    return fonts;
}

void dc_app_font_context_destroy(DcAppFontContext *fonts) {
    if (!fonts) return;

    // release registered font storage
    sbfree(fonts->sb_fonts);
    sbfree(fonts->sb_paths);
    sbfree(fonts->sb_path_offsets);
    PL_FREE(fonts);
}

//~ font registry

int dc_app_font_register(DcAppFontContext *fonts, const char *path) {
    if (!fonts || !path || path[0] == '\0') return 0;

    // reuse an existing one-based entry
    int count = sbcount(fonts->sb_path_offsets);
    for (int i = 1; i < count; i++) {
        if (strcmp(path, &fonts->sb_paths[fonts->sb_path_offsets[i]]) == 0) return i;
    }

    // append a new one-based entry
    sbpush(fonts->sb_path_offsets, sbcount(fonts->sb_paths));
    sbpushn(fonts->sb_paths, path, (int)strlen(path));
    sbpush(fonts->sb_paths, '\0');
    sbpush(fonts->sb_fonts, NULL);
    return sbcount(fonts->sb_path_offsets) - 1;
}

void dc_app_font_build(DcAppFontContext *fonts) {
    if (!fonts) return;

    //- add one sdf font for every custom path
    dcFontAtlas *font_atlas = _ext_dc_draw->get_current_font_atlas();
    int font_count = sbcount(fonts->sb_path_offsets);
    for (int i = 1; i < font_count; i++) {
        const char *path = &fonts->sb_paths[fonts->sb_path_offsets[i]];
        fonts->sb_fonts[i] = _add_sdf_font(font_atlas, path);
        if (fonts->sb_fonts[i]) {
            DC_LOG_INFO("Font", "loaded custom font: \"%s\"", path);
        } else {
            DC_LOG_ERROR("Font", "failed to load font: \"%s\"", path);
        }
    }

    //- upload the complete atlas
    plCommandBuffer *command_buffer = _ext_gfx->request_command_buffer(
        _ext_starter->get_current_command_pool(),
        "dcapp font atlas");
    _ext_dc_draw_backend->build_font_atlas(command_buffer, font_atlas);
    _ext_gfx->wait_on_command_buffer(command_buffer);
    _ext_gfx->return_command_buffer(command_buffer);
}

//~ font lookup

dcFont *dc_app_font_default(DcAppFontContext *fonts) {
    return fonts ? fonts->default_font : NULL;
}

dcFont *dc_app_font_resolve(DcAppFontContext *fonts, int index) {
    if (!fonts) return NULL;
    bool has_custom_font = index > 0 && index < sbcount(fonts->sb_fonts) && fonts->sb_fonts[index];
    return has_custom_font ? fonts->sb_fonts[index] : fonts->default_font;
}
