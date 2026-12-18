#include "../src/app/xml_preprocessor.h"
#include "../src/app/draw_types.h"
#include "../src/app/xml_element.h"
#include "../src/app/variable_registry.h"
#include "../src/app/planet_types.h"
#include "../src/app/value.h"
#include "../src/utils/file.h"
#include "../src/utils/log.h"
#include "../src/utils/string.h"

#include <libxml/parser.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

//~ callback discovery state

typedef enum DcLogicCallbackType {
    DC_LOGIC_CALLBACK_TYPE_FUNCTION,
    DC_LOGIC_CALLBACK_TYPE_DRAW_FUNCTION,
} DcLogicCallbackType;

typedef struct DcLogicCallback {
    char *name;
    DcLogicCallbackType type;
} DcLogicCallback;

typedef struct DcLogicCallbacks {
    DcLogicCallback *values;
    size_t count;
    size_t capacity;
    bool failed;
} DcLogicCallbacks;

//~ declarations

static void _process_node_children(xmlNodePtr xml_node, DcAppVariableRegistryContext *lookup, DcLogicCallbacks *callbacks);
static void _process_node(xmlNodePtr xml_node, DcAppVariableRegistryContext *lookup, DcLogicCallbacks *callbacks);
static void _register_callback(xmlNodePtr xml_node, DcLogicCallbackType type, DcLogicCallbacks *callbacks);

//~ header generation

int main(int argc, char **argv) {

    if (argc < 2) {
        DC_LOG_ERROR("GenHeader", "Usage: dcapp-genheader <config.xml> [--preprocessed <output.xml>] [CONSTANT=value ...]");
        return 1;
    }

    //- parse generator options

    // find the preprocessed output before collecting constants
    const char *preprocessed_output = NULL;
    int const_count = 0;
    char **const_args = NULL;

    for (int ii = 2; ii < argc; ii++) {
        if (strcmp(argv[ii], "--preprocessed") == 0 && ii + 1 < argc) {
            preprocessed_output = argv[++ii];
        }
    }

    // collect constants apart from the output option
    if (argc > 2) {
        const_args = (char **)malloc(sizeof(char *) * (argc - 2));
        for (int ii = 2; ii < argc; ii++) {
            if (strcmp(argv[ii], "--preprocessed") == 0 && ii + 1 < argc) {
                ii++; // skip the output path
                continue;
            }
            const_args[const_count++] = argv[ii];
        }
    }

    //- preprocess the display configuration

    DcAppXmlPreprocessorContext *config;
    const char *config_filepath = argv[1];
    if (const_count > 0) {
        config = dc_app_xml_preprocessor_context_create(config_filepath, const_args, const_count);
    } else {
        config = dc_app_xml_preprocessor_context_create(config_filepath, NULL, 0);
    }
    free(const_args);

    DcAppVariableRegistryContext *lookup = dc_app_variable_registry_context_create();
    DcLogicCallbacks callbacks = {};

    // export the same path roots used by the runtime
    dc_app_xml_preprocessor_export_environment(config);

    if (!dc_app_xml_preprocessor_preprocess(config)) return 1;
    dc_app_variable_registry_set_suppress_missing_variable(
        lookup,
        dc_app_xml_preprocessor_suppresses_missing_variable(config));

    // save the expanded xml when requested
    dc_app_xml_preprocessor_save_preprocessed(config, preprocessed_output);

    // discover variables and callback names
    _process_node(dc_app_xml_preprocessor_root(config), lookup, &callbacks);
    if (callbacks.failed) {
        return 1;
    }

    //- open the generated header

    char logic_dir[DC_UTILS_FILEPATH_BUFFER_SIZE];
    dc_utils_join_paths(dc_app_xml_preprocessor_directory(config), "logic", logic_dir, sizeof(logic_dir));
    dc_utils_create_directory(logic_dir);

    // write to a temporary file first so an unchanged header keeps its timestamp
    char logic_filepath[DC_UTILS_FILEPATH_BUFFER_SIZE];
    char temp_filepath[DC_UTILS_FILEPATH_BUFFER_SIZE];
    dc_utils_join_paths(logic_dir, "dcapp.h", logic_filepath, sizeof(logic_filepath));
    dc_utils_join_paths(logic_dir, "dcapp.h.tmp", temp_filepath, sizeof(temp_filepath));
    FILE *file = fopen(temp_filepath, "w");
    if (!file) {
        perror("DCAPP main(): Unable to open file");
        return 1;
    }

    int var_count = dc_app_variable_registry_get_variable_count(lookup);

    //- write header preamble
    fprintf(file, "%s\n", "// ********************************************* //");
    fprintf(file, "%s\n", "// THIS FILE IS AUTO-GENERATED -- DO NOT EDIT!!! //");
    fprintf(file, "%s\n", "// ********************************************* //");
    fprintf(file, "%s\n", "");
    fprintf(file, "%s\n", "#include <stddef.h>");
    fprintf(file, "%s\n", "#include <stdint.h>");
    fprintf(file, "%s\n", "#ifndef __cplusplus");
    fprintf(file, "%s\n", "#include <stdbool.h>");
    fprintf(file, "%s\n", "#endif");
    fprintf(file, "%s\n", "");
    fprintf(file, "%s\n", "#ifndef DCAPP_H");
    fprintf(file, "%s\n", "#define DCAPP_H");
    fprintf(file, "%s\n", "");

    //- write shared value and draw types

    fprintf(file, "%s\n", "// Alignment values used by DcPlacement.");
    fprintf(file, "%s\n", "typedef enum DcAlign {");
    fprintf(file, "    DC_ALIGN_UNDEFINED = %d,\n", DC_APP_DRAW_ALIGNMENT_TYPE_UNDEFINED);
    fprintf(file, "    DC_ALIGN_LEFT = %d,\n", DC_APP_DRAW_ALIGNMENT_TYPE_LEFT);
    fprintf(file, "    DC_ALIGN_CENTER = %d,\n", DC_APP_DRAW_ALIGNMENT_TYPE_CENTER);
    fprintf(file, "    DC_ALIGN_RIGHT = %d,\n", DC_APP_DRAW_ALIGNMENT_TYPE_RIGHT);
    fprintf(file, "    DC_ALIGN_BOTTOM = %d,\n", DC_APP_DRAW_ALIGNMENT_TYPE_BOTTOM);
    fprintf(file, "    DC_ALIGN_MIDDLE = %d,\n", DC_APP_DRAW_ALIGNMENT_TYPE_MIDDLE);
    fprintf(file, "    DC_ALIGN_TOP = %d,\n", DC_APP_DRAW_ALIGNMENT_TYPE_TOP);
    fprintf(file, "%s\n", "} DcAlign;");
    fprintf(file, "%s\n", "");
    fprintf(file, "%s\n", "// The order a sphere's roll, pitch, and yaw are applied in, first to last, after the texture's center is turned to the viewer.");
    fprintf(file, "%s\n", "typedef enum DcRotationOrder {");
    fprintf(file, "    DC_ROTATION_ORDER_UNDEFINED = %d, // same as yaw pitch roll\n", DC_APP_ROTATION_ORDER_UNDEFINED);
    fprintf(file, "    DC_ROTATION_ORDER_ROLL_PITCH_YAW = %d,\n", DC_APP_ROTATION_ORDER_ROLL_PITCH_YAW);
    fprintf(file, "    DC_ROTATION_ORDER_ROLL_YAW_PITCH = %d,\n", DC_APP_ROTATION_ORDER_ROLL_YAW_PITCH);
    fprintf(file, "    DC_ROTATION_ORDER_PITCH_ROLL_YAW = %d,\n", DC_APP_ROTATION_ORDER_PITCH_ROLL_YAW);
    fprintf(file, "    DC_ROTATION_ORDER_PITCH_YAW_ROLL = %d,\n", DC_APP_ROTATION_ORDER_PITCH_YAW_ROLL);
    fprintf(file, "    DC_ROTATION_ORDER_YAW_ROLL_PITCH = %d,\n", DC_APP_ROTATION_ORDER_YAW_ROLL_PITCH);
    fprintf(file, "    DC_ROTATION_ORDER_YAW_PITCH_ROLL = %d,\n", DC_APP_ROTATION_ORDER_YAW_PITCH_ROLL);
    fprintf(file, "%s\n", "} DcRotationOrder;");
    fprintf(file, "%s\n", "");

    fprintf(file, "%s\n", "// How consecutive segments of a stroke meet. Joins cost extra cpu work per point.");
    fprintf(file, "%s\n", "typedef enum DcLineJoin {");
    fprintf(file, "    DC_LINE_JOIN_UNDEFINED = %d, // same as none\n", DC_APP_LINE_JOIN_UNDEFINED);
    fprintf(file, "    DC_LINE_JOIN_NONE = %d,\n", DC_APP_LINE_JOIN_NONE);
    fprintf(file, "    DC_LINE_JOIN_MITER = %d,\n", DC_APP_LINE_JOIN_MITER);
    fprintf(file, "    DC_LINE_JOIN_BEVEL = %d,\n", DC_APP_LINE_JOIN_BEVEL);
    fprintf(file, "%s\n", "} DcLineJoin;");
    fprintf(file, "%s\n", "");

    fprintf(file, "%s\n", "// Type values used by XML <Arg> entries.");
    fprintf(file, "%s\n", "typedef enum DcValueType {");
    fprintf(file, "    DC_VALUE_TYPE_UNDEFINED = %d,\n", DC_APP_VALUE_TYPE_UNDEFINED);
    fprintf(file, "    DC_VALUE_TYPE_STRING = %d,\n", DC_APP_VALUE_TYPE_STRING);
    fprintf(file, "    DC_VALUE_TYPE_INTEGER = %d,\n", DC_APP_VALUE_TYPE_INTEGER);
    fprintf(file, "    DC_VALUE_TYPE_DOUBLE = %d,\n", DC_APP_VALUE_TYPE_DOUBLE);
    fprintf(file, "    DC_VALUE_TYPE_BOOLEAN = %d,\n", DC_APP_VALUE_TYPE_BOOLEAN);
    fprintf(file, "%s\n", "} DcValueType;");
    fprintf(file, "%s\n", "");

    fprintf(file, "%s\n", "// Coordinate reference systems for planet positions.");
    fprintf(file, "%s\n", "typedef enum DcPlanetCrs {");
    fprintf(file, "    DC_PLANET_CRS_UNDEFINED = %d,\n", DC_APP_PLANET_CRS_UNDEFINED);
    fprintf(file, "    DC_PLANET_CRS_GEODETIC = %d,\n", DC_APP_PLANET_CRS_GEODETIC);
    fprintf(file, "    DC_PLANET_CRS_CARTESIAN = %d,\n", DC_APP_PLANET_CRS_CARTESIAN);
    fprintf(file, "%s\n", "} DcPlanetCrs;");
    fprintf(file, "%s\n", "");

    fprintf(file, "%s\n", "// Basic vector types used by the draw API.");
    fprintf(file, "%s\n", "typedef union DcVec2 {");
    fprintf(file, "%s\n", "    struct { float x, y; };");
    fprintf(file, "%s\n", "    struct { float r, g; };");
    fprintf(file, "%s\n", "    struct { float u, v; };");
    fprintf(file, "%s\n", "    float d[2];");
    fprintf(file, "%s\n", "} DcVec2;");
    fprintf(file, "%s\n", "");
    fprintf(file, "%s\n", "typedef union DcVec2d {");
    fprintf(file, "%s\n", "    struct { double x, y; };");
    fprintf(file, "%s\n", "    struct { double r, g; };");
    fprintf(file, "%s\n", "    struct { double u, v; };");
    fprintf(file, "%s\n", "    double d[2];");
    fprintf(file, "%s\n", "} DcVec2d;");
    fprintf(file, "%s\n", "");
    fprintf(file, "%s\n", "typedef union DcVec3 {");
    fprintf(file, "%s\n", "    struct { float x, y, z; };");
    fprintf(file, "%s\n", "    struct { float r, g, b; };");
    fprintf(file, "%s\n", "    struct { float u, v, ignored_uv_; };");
    fprintf(file, "%s\n", "    struct { float roll, pitch, yaw; };");
    fprintf(file, "%s\n", "    struct { DcVec2 xy; float ignore0_; };");
    fprintf(file, "%s\n", "    struct { DcVec2 rg; float ignore1_; };");
    fprintf(file, "%s\n", "    struct { DcVec2 uv; float ignore2_; };");
    fprintf(file, "%s\n", "    struct { float ignore3_; DcVec2 yz; };");
    fprintf(file, "%s\n", "    struct { float ignore4_; DcVec2 gb; };");
    fprintf(file, "%s\n", "    struct { float ignore5_; DcVec2 v_ignored_; };");
    fprintf(file, "%s\n", "    float d[3];");
    fprintf(file, "%s\n", "} DcVec3;");
    fprintf(file, "%s\n", "");
    fprintf(file, "%s\n", "typedef union DcVec3d {");
    fprintf(file, "%s\n", "    struct { double x, y, z; };");
    fprintf(file, "%s\n", "    struct { double r, g, b; };");
    fprintf(file, "%s\n", "    struct { double u, v, ignored_uv_; };");
    fprintf(file, "%s\n", "    struct { double roll, pitch, yaw; };");
    fprintf(file, "%s\n", "    struct { DcVec2d xy; double ignore0_; };");
    fprintf(file, "%s\n", "    struct { DcVec2d rg; double ignore1_; };");
    fprintf(file, "%s\n", "    struct { DcVec2d uv; double ignore2_; };");
    fprintf(file, "%s\n", "    struct { double ignore3_; DcVec2d yz; };");
    fprintf(file, "%s\n", "    struct { double ignore4_; DcVec2d gb; };");
    fprintf(file, "%s\n", "    struct { double ignore5_; DcVec2d v_ignored_; };");
    fprintf(file, "%s\n", "    double d[3];");
    fprintf(file, "%s\n", "} DcVec3d;");
    fprintf(file, "%s\n", "");
    fprintf(file, "%s\n", "typedef struct DcPlanetLocalTransform {");
    fprintf(file, "%s\n", "    float scale;");
    fprintf(file, "%s\n", "    float rotation_degrees;");
    fprintf(file, "%s\n", "} DcPlanetLocalTransform;");
    fprintf(file, "%s\n", "");
    fprintf(file, "%s\n", "typedef union DcVec4 {");
    fprintf(file, "%s\n", "    struct { float x, y, z, w; };");
    fprintf(file, "%s\n", "    struct { float r, g, b, a; };");
    fprintf(file, "%s\n", "    struct { DcVec3 xyz; };");
    fprintf(file, "%s\n", "    struct { DcVec3 rgb; };");
    fprintf(file, "%s\n", "    struct { DcVec2 xy; float ignored0_, ignored1_; };");
    fprintf(file, "%s\n", "    struct { float ignored2_; DcVec2 yz; float ignored3_; };");
    fprintf(file, "%s\n", "    struct { float ignored4_, ignored5_; DcVec2 zw; };");
    fprintf(file, "%s\n", "    float d[4];");
    fprintf(file, "%s\n", "} DcVec4;");
    fprintf(file, "%s\n", "");
    fprintf(file, "%s\n", "typedef union DcVec4d {");
    fprintf(file, "%s\n", "    struct { double x, y, z, w; };");
    fprintf(file, "%s\n", "    struct { double r, g, b, a; };");
    fprintf(file, "%s\n", "    struct { DcVec3d xyz; };");
    fprintf(file, "%s\n", "    struct { DcVec3d rgb; };");
    fprintf(file, "%s\n", "    struct { DcVec2d xy; double ignored0_, ignored1_; };");
    fprintf(file, "%s\n", "    struct { double ignored2_; DcVec2d yz; double ignored3_; };");
    fprintf(file, "%s\n", "    struct { double ignored4_, ignored5_; DcVec2d zw; };");
    fprintf(file, "%s\n", "    double d[4];");
    fprintf(file, "%s\n", "} DcVec4d;");
    fprintf(file, "%s\n", "");
    fprintf(file, "%s\n", "// Logic-side equivalent of XML #_stencil_color_.");
    fprintf(file, "%s\n", "static inline DcVec4 dc_stencil_color(void) {");
    fprintf(file, "%s\n", "    DcVec4 color;");
    fprintf(file, "%s\n", "    color.x = 0.0f;");
    fprintf(file, "%s\n", "    color.y = 0.0f;");
    fprintf(file, "%s\n", "    color.z = 0.0f;");
    fprintf(file, "%s\n", "    color.w = 1.0f;");
    fprintf(file, "%s\n", "    return color;");
    fprintf(file, "%s\n", "}");
    fprintf(file, "%s\n", "");
    fprintf(file, "%s\n", "// Stroke settings for outline-style drawing.");
    fprintf(file, "%s\n", "typedef struct DcStroke {");
    fprintf(file, "%s\n", "    DcVec4 color;");
    fprintf(file, "%s\n", "    float width;");
    fprintf(file, "%s\n", "    uint8_t pattern;");
    fprintf(file, "%s\n", "    DcLineJoin join; // default leaves corners unjoined");
    fprintf(file, "%s\n", "} DcStroke;");
    fprintf(file, "%s\n", "");

    fprintf(file, "%s\n", "// Text settings for DrawFunction text rendering.");
    fprintf(file, "%s\n", "typedef struct DcTextStyle {");
    fprintf(file, "%s\n", "    DcVec4 color;");
    fprintf(file, "%s\n", "    float size;");
    fprintf(file, "%s\n", "    float wrap_width;");
    fprintf(file, "%s\n", "} DcTextStyle;");
    fprintf(file, "%s\n", "");

    fprintf(file, "%s\n", "// Placement controls alignment, rotation, and pivot behavior.");
    fprintf(file, "%s\n", "typedef struct DcPlacement {");
    fprintf(file, "%s\n", "    float rotation_degrees;");
    fprintf(file, "%s\n", "    DcAlign parent_align_x;");
    fprintf(file, "%s\n", "    DcAlign parent_align_y;");
    fprintf(file, "%s\n", "    DcAlign local_align_x;");
    fprintf(file, "%s\n", "    DcAlign local_align_y;");
    fprintf(file, "%s\n", "    DcAlign pivot_align_x;");
    fprintf(file, "%s\n", "    DcAlign pivot_align_y;");
    fprintf(file, "%s\n", "    DcVec2 pivot;");
    fprintf(file, "%s\n", "} DcPlacement;");
    fprintf(file, "%s\n", "");
    fprintf(file, "%s\n", "// Convenience constructors for common placement patterns.");
    fprintf(file, "%s\n", "static inline DcPlacement dc_place_center(void) {");
    fprintf(file, "%s\n", "    DcPlacement placement = {};");
    fprintf(file, "%s\n", "    placement.parent_align_x = DC_ALIGN_CENTER;");
    fprintf(file, "%s\n", "    placement.parent_align_y = DC_ALIGN_MIDDLE;");
    fprintf(file, "%s\n", "    placement.local_align_x  = DC_ALIGN_CENTER;");
    fprintf(file, "%s\n", "    placement.local_align_y  = DC_ALIGN_MIDDLE;");
    fprintf(file, "%s\n", "    return placement;");
    fprintf(file, "%s\n", "}");
    fprintf(file, "%s\n", "");
    fprintf(file, "%s\n", "static inline DcPlacement dc_place_left(void) {");
    fprintf(file, "%s\n", "    DcPlacement placement = {};");
    fprintf(file, "%s\n", "    placement.parent_align_x = DC_ALIGN_LEFT;");
    fprintf(file, "%s\n", "    placement.parent_align_y = DC_ALIGN_MIDDLE;");
    fprintf(file, "%s\n", "    placement.local_align_x  = DC_ALIGN_LEFT;");
    fprintf(file, "%s\n", "    placement.local_align_y  = DC_ALIGN_MIDDLE;");
    fprintf(file, "%s\n", "    return placement;");
    fprintf(file, "%s\n", "}");
    fprintf(file, "%s\n", "");
    fprintf(file, "%s\n", "static inline DcPlacement dc_place_right(void) {");
    fprintf(file, "%s\n", "    DcPlacement placement = {};");
    fprintf(file, "%s\n", "    placement.parent_align_x = DC_ALIGN_RIGHT;");
    fprintf(file, "%s\n", "    placement.parent_align_y = DC_ALIGN_MIDDLE;");
    fprintf(file, "%s\n", "    placement.local_align_x  = DC_ALIGN_RIGHT;");
    fprintf(file, "%s\n", "    placement.local_align_y  = DC_ALIGN_MIDDLE;");
    fprintf(file, "%s\n", "    return placement;");
    fprintf(file, "%s\n", "}");
    fprintf(file, "%s\n", "");
    fprintf(file, "%s\n", "static inline DcPlacement dc_place_top(void) {");
    fprintf(file, "%s\n", "    DcPlacement placement = {};");
    fprintf(file, "%s\n", "    placement.parent_align_x = DC_ALIGN_CENTER;");
    fprintf(file, "%s\n", "    placement.parent_align_y = DC_ALIGN_TOP;");
    fprintf(file, "%s\n", "    placement.local_align_x  = DC_ALIGN_CENTER;");
    fprintf(file, "%s\n", "    placement.local_align_y  = DC_ALIGN_TOP;");
    fprintf(file, "%s\n", "    return placement;");
    fprintf(file, "%s\n", "}");
    fprintf(file, "%s\n", "");
    fprintf(file, "%s\n", "static inline DcPlacement dc_place_bottom(void) {");
    fprintf(file, "%s\n", "    DcPlacement placement = {};");
    fprintf(file, "%s\n", "    placement.parent_align_x = DC_ALIGN_CENTER;");
    fprintf(file, "%s\n", "    placement.parent_align_y = DC_ALIGN_BOTTOM;");
    fprintf(file, "%s\n", "    placement.local_align_x  = DC_ALIGN_CENTER;");
    fprintf(file, "%s\n", "    placement.local_align_y  = DC_ALIGN_BOTTOM;");
    fprintf(file, "%s\n", "    return placement;");
    fprintf(file, "%s\n", "}");
    fprintf(file, "%s\n", "");
    fprintf(file, "%s\n", "static inline DcPlacement dc_place_top_left(void) {");
    fprintf(file, "%s\n", "    DcPlacement placement = {};");
    fprintf(file, "%s\n", "    placement.parent_align_x = DC_ALIGN_LEFT;");
    fprintf(file, "%s\n", "    placement.parent_align_y = DC_ALIGN_TOP;");
    fprintf(file, "%s\n", "    placement.local_align_x  = DC_ALIGN_LEFT;");
    fprintf(file, "%s\n", "    placement.local_align_y  = DC_ALIGN_TOP;");
    fprintf(file, "%s\n", "    return placement;");
    fprintf(file, "%s\n", "}");
    fprintf(file, "%s\n", "");
    fprintf(file, "%s\n", "static inline DcPlacement dc_place_top_right(void) {");
    fprintf(file, "%s\n", "    DcPlacement placement = {};");
    fprintf(file, "%s\n", "    placement.parent_align_x = DC_ALIGN_RIGHT;");
    fprintf(file, "%s\n", "    placement.parent_align_y = DC_ALIGN_TOP;");
    fprintf(file, "%s\n", "    placement.local_align_x  = DC_ALIGN_RIGHT;");
    fprintf(file, "%s\n", "    placement.local_align_y  = DC_ALIGN_TOP;");
    fprintf(file, "%s\n", "    return placement;");
    fprintf(file, "%s\n", "}");
    fprintf(file, "%s\n", "");
    fprintf(file, "%s\n", "static inline DcPlacement dc_place_bottom_left(void) {");
    fprintf(file, "%s\n", "    DcPlacement placement = {};");
    fprintf(file, "%s\n", "    placement.parent_align_x = DC_ALIGN_LEFT;");
    fprintf(file, "%s\n", "    placement.parent_align_y = DC_ALIGN_BOTTOM;");
    fprintf(file, "%s\n", "    placement.local_align_x  = DC_ALIGN_LEFT;");
    fprintf(file, "%s\n", "    placement.local_align_y  = DC_ALIGN_BOTTOM;");
    fprintf(file, "%s\n", "    return placement;");
    fprintf(file, "%s\n", "}");
    fprintf(file, "%s\n", "");
    fprintf(file, "%s\n", "static inline DcPlacement dc_place_bottom_right(void) {");
    fprintf(file, "%s\n", "    DcPlacement placement = {};");
    fprintf(file, "%s\n", "    placement.parent_align_x = DC_ALIGN_RIGHT;");
    fprintf(file, "%s\n", "    placement.parent_align_y = DC_ALIGN_BOTTOM;");
    fprintf(file, "%s\n", "    placement.local_align_x  = DC_ALIGN_RIGHT;");
    fprintf(file, "%s\n", "    placement.local_align_y  = DC_ALIGN_BOTTOM;");
    fprintf(file, "%s\n", "    return placement;");
    fprintf(file, "%s\n", "}");
    fprintf(file, "%s\n", "");

    fprintf(file, "%s\n", "// Mouse state in the current DrawFunction coordinate system.");
    fprintf(file, "%s\n", "typedef struct DcMouse {");
    fprintf(file, "%s\n", "    DcVec2 position;");
    fprintf(file, "%s\n", "    bool position_valid;");
    fprintf(file, "%s\n", "    bool pressed;");
    fprintf(file, "%s\n", "    bool released;");
    fprintf(file, "%s\n", "    bool down;");
    fprintf(file, "%s\n", "} DcMouse;");
    fprintf(file, "%s\n", "");

    fprintf(file, "%s\n", "// A resolved drawing area that can be reused as another shape's parent.");
    fprintf(file, "%s\n", "typedef struct DcDrawArea {");
    fprintf(file, "%s\n", "    DcVec2 position;");
    fprintf(file, "%s\n", "    DcVec2 size;");
    fprintf(file, "%s\n", "    float transform[16];");
    fprintf(file, "%s\n", "} DcDrawArea;");
    fprintf(file, "%s\n", "");
    fprintf(file, "%s\n", "// Every draw call that accepts this output clears it before validating inputs.");
    fprintf(file, "%s\n", "typedef struct DcDrawResult {");
    fprintf(file, "%s\n", "    DcDrawArea area;");
    fprintf(file, "%s\n", "} DcDrawResult;");
    fprintf(file, "%s\n", "");
    fprintf(file, "%s\n", "// app_ctx is passed to lifecycle callbacks and app-owned APIs.");
    fprintf(file, "%s\n", "typedef struct DcAppContext DcAppContext;");
    fprintf(file, "%s\n", "");
    fprintf(file, "%s\n", "// draw context passed only to DrawFunction callbacks.");
    fprintf(file, "%s\n", "typedef struct DcDrawContext DcDrawContext;");
    fprintf(file, "%s\n", "");
    fprintf(file, "%s\n", "// Texture handle returned by dc_texture->load_image() and consumed by dc_draw->image().");
    fprintf(file, "%s\n", "typedef uint32_t DcTextureId;");
    fprintf(file, "%s\n", "");

    //- write planet types

    fprintf(file, "%s\n", "// opaque planet handles.");
    fprintf(file, "%s\n", "typedef struct DcPlanet *DcPlanetHandle;");
    fprintf(file, "%s\n", "typedef struct DcPlanetView *DcPlanetViewHandle;");
    fprintf(file, "%s\n", "typedef struct DcDrawPlanetView *DcDrawPlanetViewHandle;");
    fprintf(file, "%s\n", "typedef struct DcPlanetBreadcrumbs *DcPlanetBreadcrumbsHandle;");
    fprintf(file, "%s\n", "typedef struct DcPlanetGeojson *DcPlanetGeojsonHandle;");
    fprintf(file, "%s\n", "");
    fprintf(file, "%s\n", "#define DC_PLANET_TEXTURE_SLOT_COUNT 5u");
    fprintf(file, "%s\n", "#define DC_PLANET_ELLIPSE_MAX_SEGMENTS 1000u");
    fprintf(file, "%s\n", "");
    fprintf(file, "%s\n", "typedef enum DcPlanetGeojsonStyleFlags {");
    fprintf(file, "%s\n", "    DC_PLANET_GEOJSON_STYLE_FLAGS_NONE = 0,");
    fprintf(file, "%s\n", "    DC_PLANET_GEOJSON_STYLE_FLAGS_LINE_COLOR = 1 << 0,");
    fprintf(file, "%s\n", "    DC_PLANET_GEOJSON_STYLE_FLAGS_FILL_COLOR = 1 << 1,");
    fprintf(file, "%s\n", "    DC_PLANET_GEOJSON_STYLE_FLAGS_LINE_WIDTH = 1 << 2,");
    fprintf(file, "%s\n", "} DcPlanetGeojsonStyleFlags;");
    fprintf(file, "%s\n", "");
    fprintf(file, "%s\n", "typedef struct DcPlanetGeojsonStyle {");
    fprintf(file, "%s\n", "    int flags;");
    fprintf(file, "%s\n", "    double height_above_terrain;");
    fprintf(file, "%s\n", "    float line_width;");
    fprintf(file, "%s\n", "    DcVec4 line_color;");
    fprintf(file, "%s\n", "    DcVec4 fill_color;");
    fprintf(file, "%s\n", "} DcPlanetGeojsonStyle;");
    fprintf(file, "%s\n", "");
    fprintf(file, "%s\n", "typedef struct DcPlanetCreateInfo {");
    fprintf(file, "%s\n", "    const char *data_path;");
    fprintf(file, "%s\n", "    uint32_t mesh_cache_size_mb; // combined cache size in MiB, 0 uses renderer default.");
    fprintf(file, "%s\n", "} DcPlanetCreateInfo;");
    fprintf(file, "%s\n", "");
    fprintf(file, "%s\n", "typedef struct DcPlanetBreadcrumbsPoints {");
    fprintf(file, "%s\n", "    const DcVec3d *points;");
    fprintf(file, "%s\n", "    uint32_t count;");
    fprintf(file, "%s\n", "    DcPlanetCrs crs;");
    fprintf(file, "%s\n", "} DcPlanetBreadcrumbsPoints;");
    fprintf(file, "%s\n", "");
    fprintf(file, "%s\n", "typedef enum DcPlanetViewFlags {");
    fprintf(file, "%s\n", "    DC_PLANET_VIEW_FLAGS_NONE = 0,");
    fprintf(file, "%s\n", "    DC_PLANET_VIEW_FLAGS_WIREFRAME = 1 << 0,");
    fprintf(file, "%s\n", "    DC_PLANET_VIEW_FLAGS_SHOW_LEVELS = 1 << 1,");
    fprintf(file, "%s\n", "    DC_PLANET_VIEW_FLAGS_SHOW_ORIGIN = 1 << 2,");
    fprintf(file, "%s\n", "    DC_PLANET_VIEW_FLAGS_SHOW_CHUNKS = 1 << 3,");
    fprintf(file, "%s\n", "    DC_PLANET_VIEW_FLAGS_FLATTEN = 1 << 4,");
    fprintf(file, "%s\n", "} DcPlanetViewFlags;");
    fprintf(file, "%s\n", "");
    fprintf(file, "%s\n", "typedef struct DcPlanetViewOptions {");
    fprintf(file, "%s\n", "    int flags;");
    fprintf(file, "%s\n", "    float tau;");
    fprintf(file, "%s\n", "} DcPlanetViewOptions;");
    fprintf(file, "%s\n", "");

    //- write api tables

    fprintf(file, "%s\n", "// One XML <Arg> value passed into a DrawFunction.");
    fprintf(file, "%s\n", "typedef struct DcDrawFuncArg {");
    fprintf(file, "%s\n", "    DcValueType type;");
    fprintf(file, "%s\n", "    const char *as_string;");
    fprintf(file, "%s\n", "    int as_int;");
    fprintf(file, "%s\n", "    double as_double;");
    fprintf(file, "%s\n", "    bool as_bool;");
    fprintf(file, "%s\n", "} DcDrawFuncArg;");
    fprintf(file, "%s\n", "");

    fprintf(file, "%s\n", "// Full XML argument list passed into a DrawFunction.");
    fprintf(file, "%s\n", "typedef struct DcDrawFuncArgs {");
    fprintf(file, "%s\n", "    uint32_t count;");
    fprintf(file, "%s\n", "    const DcDrawFuncArg *values;");
    fprintf(file, "%s\n", "} DcDrawFuncArgs;");
    fprintf(file, "%s\n", "");

    fprintf(file, "%s\n", "// draw functions are only valid inside DrawFunction callbacks.");
    fprintf(file, "%s\n", "// use DcAppContext APIs for app-owned resources outside drawing.");
    fprintf(file, "%s\n", "typedef struct DcDrawApi {");
    fprintf(file, "%s\n", "    // Current draw area.");
    fprintf(file, "%s\n", "    const DcDrawArea *(*get_area)(DcDrawContext *draw_ctx);");
    fprintf(file, "%s\n", "");
    fprintf(file, "%s\n", "    // Basic draw functions.");
    fprintf(file, "%s\n", "    void (*line)(DcDrawContext *draw_ctx, DcVec2 p0, DcVec2 p1, DcStroke stroke);");
    fprintf(file, "%s\n", "    void (*polyline)(DcDrawContext *draw_ctx, const DcVec2 *points, uint32_t point_count, DcStroke stroke);");
    fprintf(file, "%s\n", "    void (*polygon)(DcDrawContext *draw_ctx, const DcVec2 *points, uint32_t point_count, DcStroke stroke);");
    fprintf(file, "%s\n", "    void (*convex_polygon_filled)(DcDrawContext *draw_ctx, const DcVec2 *points, uint32_t point_count, DcVec4 color);");
    fprintf(file, "%s\n", "    void (*rounded_polygon)(DcDrawContext *draw_ctx, const DcVec2 *points, uint32_t point_count, float corner_radius, DcStroke stroke);");
    fprintf(file, "%s\n", "    void (*rounded_convex_polygon_filled)(DcDrawContext *draw_ctx, const DcVec2 *points, uint32_t point_count, float corner_radius, DcVec4 color);");
    fprintf(file, "%s\n", "    void (*quad)(DcDrawContext *draw_ctx, DcVec2 p0, DcVec2 p1, DcVec2 p2, DcVec2 p3, DcStroke stroke);");
    fprintf(file, "%s\n", "    void (*quad_filled)(DcDrawContext *draw_ctx, DcVec2 p0, DcVec2 p1, DcVec2 p2, DcVec2 p3, DcVec4 color);");
    fprintf(file, "%s\n", "    void (*rounded_quad)(DcDrawContext *draw_ctx, DcVec2 p0, DcVec2 p1, DcVec2 p2, DcVec2 p3, float corner_radius, DcStroke stroke);");
    fprintf(file, "%s\n", "    void (*rounded_quad_filled)(DcDrawContext *draw_ctx, DcVec2 p0, DcVec2 p1, DcVec2 p2, DcVec2 p3, float corner_radius, DcVec4 color);");
    fprintf(file, "%s\n", "    void (*image)(DcDrawContext *draw_ctx, DcTextureId texture_id, DcVec2 position, DcVec2 size, DcVec4 tint);");
    fprintf(file, "%s\n", "    void (*sphere_textured)(DcDrawContext *draw_ctx, DcTextureId texture_id, DcVec2 center, float radius, DcVec3 rpy, DcRotationOrder order, DcVec4 tint);");
    fprintf(file, "%s\n", "    void (*rect)(DcDrawContext *draw_ctx, DcVec2 position, DcVec2 size, DcStroke stroke);");
    fprintf(file, "%s\n", "    void (*rect_filled)(DcDrawContext *draw_ctx, DcVec2 position, DcVec2 size, DcVec4 color);");
    fprintf(file, "%s\n", "    void (*rounded_rect)(DcDrawContext *draw_ctx, DcVec2 position, DcVec2 size, float corner_radius, DcStroke stroke);");
    fprintf(file, "%s\n", "    void (*rounded_rect_filled)(DcDrawContext *draw_ctx, DcVec2 position, DcVec2 size, float corner_radius, DcVec4 color);");
    fprintf(file, "%s\n", "    void (*circle)(DcDrawContext *draw_ctx, DcVec2 center, float radius, DcStroke stroke);");
    fprintf(file, "%s\n", "    void (*circle_filled)(DcDrawContext *draw_ctx, DcVec2 center, float radius, DcVec4 color);");
    fprintf(file, "%s\n", "    void (*ellipse)(DcDrawContext *draw_ctx, DcVec2 center, DcVec2 radius, DcStroke stroke);");
    fprintf(file, "%s\n", "    void (*ellipse_filled)(DcDrawContext *draw_ctx, DcVec2 center, DcVec2 radius, DcVec4 color);");
    fprintf(file, "%s\n", "    DcVec2 (*text_size)(DcDrawContext *draw_ctx, const char *text, DcTextStyle style);");
    fprintf(file, "%s\n", "    void (*text)(DcDrawContext *draw_ctx, DcVec2 position, const char *text, DcTextStyle style);");
    fprintf(file, "%s\n", "");
    fprintf(file, "%s\n", "    // Extended draw functions with placement and result metadata.");
    fprintf(file, "%s\n", "    void (*line_ex)(DcDrawContext *draw_ctx, DcVec2 p0, DcVec2 p1, DcStroke stroke, DcVec2 position, DcPlacement placement, DcDrawResult *result);");
    fprintf(file, "%s\n", "    void (*polyline_ex)(DcDrawContext *draw_ctx, const DcVec2 *points, uint32_t point_count, DcStroke stroke, DcVec2 position, DcPlacement placement, DcDrawResult *result);");
    fprintf(file, "%s\n", "    void (*polygon_ex)(DcDrawContext *draw_ctx, const DcVec2 *points, uint32_t point_count, DcStroke stroke, DcVec2 position, DcPlacement placement, DcDrawResult *result);");
    fprintf(file, "%s\n", "    void (*convex_polygon_filled_ex)(DcDrawContext *draw_ctx, const DcVec2 *points, uint32_t point_count, DcVec4 color, DcVec2 position, DcPlacement placement, DcDrawResult *result);");
    fprintf(file, "%s\n", "    void (*rounded_polygon_ex)(DcDrawContext *draw_ctx, const DcVec2 *points, uint32_t point_count, float corner_radius, DcStroke stroke, DcVec2 position, DcPlacement placement, DcDrawResult *result);");
    fprintf(file, "%s\n", "    void (*rounded_convex_polygon_filled_ex)(DcDrawContext *draw_ctx, const DcVec2 *points, uint32_t point_count, float corner_radius, DcVec4 color, DcVec2 position, DcPlacement placement, DcDrawResult *result);");
    fprintf(file, "%s\n", "    void (*quad_ex)(DcDrawContext *draw_ctx, DcVec2 p0, DcVec2 p1, DcVec2 p2, DcVec2 p3, DcStroke stroke, DcVec2 position, DcPlacement placement, DcDrawResult *result);");
    fprintf(file, "%s\n", "    void (*quad_filled_ex)(DcDrawContext *draw_ctx, DcVec2 p0, DcVec2 p1, DcVec2 p2, DcVec2 p3, DcVec4 color, DcVec2 position, DcPlacement placement, DcDrawResult *result);");
    fprintf(file, "%s\n", "    void (*rounded_quad_ex)(DcDrawContext *draw_ctx, DcVec2 p0, DcVec2 p1, DcVec2 p2, DcVec2 p3, float corner_radius, DcStroke stroke, DcVec2 position, DcPlacement placement, DcDrawResult *result);");
    fprintf(file, "%s\n", "    void (*rounded_quad_filled_ex)(DcDrawContext *draw_ctx, DcVec2 p0, DcVec2 p1, DcVec2 p2, DcVec2 p3, float corner_radius, DcVec4 color, DcVec2 position, DcPlacement placement, DcDrawResult *result);");
    fprintf(file, "%s\n", "    void (*image_ex)(DcDrawContext *draw_ctx, DcTextureId texture_id, DcVec2 position, DcVec2 size, DcVec4 tint, DcPlacement placement, DcDrawResult *result);");
    fprintf(file, "%s\n", "    void (*sphere_textured_ex)(DcDrawContext *draw_ctx, DcTextureId texture_id, DcVec2 center, float radius, DcVec3 rpy, DcRotationOrder order, DcVec4 tint, DcPlacement placement, DcDrawResult *result);");
    fprintf(file, "%s\n", "    void (*rect_ex)(DcDrawContext *draw_ctx, DcVec2 position, DcVec2 size, DcStroke stroke, DcPlacement placement, DcDrawResult *result);");
    fprintf(file, "%s\n", "    void (*rect_filled_ex)(DcDrawContext *draw_ctx, DcVec2 position, DcVec2 size, DcVec4 color, DcPlacement placement, DcDrawResult *result);");
    fprintf(file, "%s\n", "    void (*rounded_rect_ex)(DcDrawContext *draw_ctx, DcVec2 position, DcVec2 size, float corner_radius, DcStroke stroke, DcPlacement placement, DcDrawResult *result);");
    fprintf(file, "%s\n", "    void (*rounded_rect_filled_ex)(DcDrawContext *draw_ctx, DcVec2 position, DcVec2 size, float corner_radius, DcVec4 color, DcPlacement placement, DcDrawResult *result);");
    fprintf(file, "%s\n", "    void (*circle_ex)(DcDrawContext *draw_ctx, DcVec2 center, float radius, DcStroke stroke, DcPlacement placement, DcDrawResult *result);");
    fprintf(file, "%s\n", "    void (*circle_filled_ex)(DcDrawContext *draw_ctx, DcVec2 center, float radius, DcVec4 color, DcPlacement placement, DcDrawResult *result);");
    fprintf(file, "%s\n", "    void (*ellipse_ex)(DcDrawContext *draw_ctx, DcVec2 center, DcVec2 radius, DcStroke stroke, DcPlacement placement, DcDrawResult *result);");
    fprintf(file, "%s\n", "    void (*ellipse_filled_ex)(DcDrawContext *draw_ctx, DcVec2 center, DcVec2 radius, DcVec4 color, DcPlacement placement, DcDrawResult *result);");
    fprintf(file, "%s\n", "    void (*text_ex)(DcDrawContext *draw_ctx, DcVec2 position, const char *text, DcTextStyle style, DcPlacement placement, DcDrawResult *result);");
    fprintf(file, "%s\n", "");
    fprintf(file, "%s\n", "    // Container helpers.");
    fprintf(file, "%s\n", "    bool (*container_push)(DcDrawContext *draw_ctx, DcVec2 position, DcVec2 size, DcVec2 virtual_size);");
    fprintf(file, "%s\n", "    bool (*container_push_ex)(DcDrawContext *draw_ctx, DcVec2 position, DcVec2 size, DcVec2 virtual_size, DcPlacement placement, DcDrawResult *result);");
    fprintf(file, "%s\n", "    bool (*container_push_area)(DcDrawContext *draw_ctx, const DcDrawArea *area);");
    fprintf(file, "%s\n", "    void (*container_pop)(DcDrawContext *draw_ctx);");
    fprintf(file, "%s\n", "");
    fprintf(file, "%s\n", "    // Stencil helpers.");
    fprintf(file, "%s\n", "    bool (*stencil_begin)(DcDrawContext *draw_ctx);");
    fprintf(file, "%s\n", "    void (*stencil_add)(DcDrawContext *draw_ctx);");
    fprintf(file, "%s\n", "    void (*stencil_remove)(DcDrawContext *draw_ctx);");
    fprintf(file, "%s\n", "    void (*stencil_draw)(DcDrawContext *draw_ctx);");
    fprintf(file, "%s\n", "    void (*stencil_end)(DcDrawContext *draw_ctx);");
    fprintf(file, "%s\n", "");
    fprintf(file, "%s\n", "    // draws planet views and overlays through dcapp handles.");
    fprintf(file, "%s\n", "    DcDrawPlanetViewHandle (*planet_view_geodetic)(DcDrawContext *draw_ctx, DcPlanetViewHandle view, double lat, double lon, double height, DcVec3 rpy, float fov_degrees, bool orthographic, DcPlanetViewOptions options, DcVec2 position, DcVec2 size, DcPlacement placement, DcDrawResult *result);");
    fprintf(file, "%s\n", "    DcDrawPlanetViewHandle (*planet_view_cartesian)(DcDrawContext *draw_ctx, DcPlanetViewHandle view, DcVec3d camera_position, DcVec3 rpy, float fov_degrees, bool orthographic, DcPlanetViewOptions options, DcVec2 position, DcVec2 size, DcPlacement placement, DcDrawResult *result);");
    fprintf(file, "%s\n", "    bool (*planet_container_push_geodetic)(DcDrawContext *draw_ctx, DcDrawPlanetViewHandle view, double lat, double lon, double height, DcPlanetLocalTransform transform);");
    fprintf(file, "%s\n", "    void (*planet_container_pop)(DcDrawContext *draw_ctx);");
    fprintf(file, "%s\n", "    void (*planet_line_local)(DcDrawContext *draw_ctx, const DcVec2 *points, uint32_t point_count, DcStroke stroke);");
    fprintf(file, "%s\n", "    void (*planet_polygon_local)(DcDrawContext *draw_ctx, const DcVec2 *points, uint32_t point_count, DcStroke stroke);");
    fprintf(file, "%s\n", "    void (*planet_convex_polygon_filled_local)(DcDrawContext *draw_ctx, const DcVec2 *points, uint32_t point_count, DcVec4 color);");
    fprintf(file, "%s\n", "    void (*planet_sphere_geodetic)(DcDrawContext *draw_ctx, DcDrawPlanetViewHandle view, double lat, double lon, double height, float radius, DcVec4 color);");
    fprintf(file, "%s\n", "    void (*planet_sphere_cartesian)(DcDrawContext *draw_ctx, DcDrawPlanetViewHandle view, DcVec3d position, float radius, DcVec4 color);");
    fprintf(file, "%s\n", "    void (*planet_line_geodetic)(DcDrawContext *draw_ctx, DcDrawPlanetViewHandle view, const DcVec3d *points, uint32_t point_count, DcStroke stroke);");
    fprintf(file, "%s\n", "    void (*planet_line_cartesian)(DcDrawContext *draw_ctx, DcDrawPlanetViewHandle view, const DcVec3d *points, uint32_t point_count, DcStroke stroke);");
    fprintf(file, "%s\n", "    void (*planet_polygon_geodetic)(DcDrawContext *draw_ctx, DcDrawPlanetViewHandle view, const DcVec3d *points, uint32_t point_count, DcStroke stroke);");
    fprintf(file, "%s\n", "    void (*planet_polygon_cartesian)(DcDrawContext *draw_ctx, DcDrawPlanetViewHandle view, const DcVec3d *points, uint32_t point_count, DcStroke stroke);");
    fprintf(file, "%s\n", "    void (*planet_convex_polygon_filled_geodetic)(DcDrawContext *draw_ctx, DcDrawPlanetViewHandle view, const DcVec3d *points, uint32_t point_count, DcVec4 color);");
    fprintf(file, "%s\n", "    void (*planet_convex_polygon_filled_cartesian)(DcDrawContext *draw_ctx, DcDrawPlanetViewHandle view, const DcVec3d *points, uint32_t point_count, DcVec4 color);");
    fprintf(file, "%s\n", "    void (*planet_ellipse_geodetic)(DcDrawContext *draw_ctx, DcDrawPlanetViewHandle view, double lat, double lon, double height, DcVec2 radius, float rotation_degrees, uint32_t segments, float line_width, DcVec4 color);");
    fprintf(file, "%s\n", "    void (*planet_ellipse_cartesian)(DcDrawContext *draw_ctx, DcDrawPlanetViewHandle view, DcVec3d center, DcVec2 radius, float rotation_degrees, uint32_t segments, float line_width, DcVec4 color);");
    fprintf(file, "%s\n", "    void (*planet_ellipse_filled_geodetic)(DcDrawContext *draw_ctx, DcDrawPlanetViewHandle view, double lat, double lon, double height, DcVec2 radius, float rotation_degrees, uint32_t segments, DcVec4 color);");
    fprintf(file, "%s\n", "    void (*planet_ellipse_filled_cartesian)(DcDrawContext *draw_ctx, DcDrawPlanetViewHandle view, DcVec3d center, DcVec2 radius, float rotation_degrees, uint32_t segments, DcVec4 color);");
    fprintf(file, "%s\n", "    void (*planet_image_geodetic)(DcDrawContext *draw_ctx, DcDrawPlanetViewHandle view, double lat, double lon, double height, DcTextureId texture_id, DcVec2 size, float rotation_degrees, float yaw_degrees, bool yaw_enabled, DcVec4 tint);");
    fprintf(file, "%s\n", "    void (*planet_image_cartesian)(DcDrawContext *draw_ctx, DcDrawPlanetViewHandle view, DcVec3d position, DcTextureId texture_id, DcVec2 size, float rotation_degrees, float yaw_degrees, bool yaw_enabled, DcVec4 tint);");
    fprintf(file, "%s\n", "    void (*planet_text_geodetic)(DcDrawContext *draw_ctx, DcDrawPlanetViewHandle view, double lat, double lon, double height, const char *text, DcTextStyle style);");
    fprintf(file, "%s\n", "    void (*planet_text_cartesian)(DcDrawContext *draw_ctx, DcDrawPlanetViewHandle view, DcVec3d position, const char *text, DcTextStyle style);");
    fprintf(file, "%s\n", "    void (*planet_geojson)(DcDrawContext *draw_ctx, DcDrawPlanetViewHandle view, DcPlanetGeojsonHandle geojson, DcPlanetGeojsonStyle style);");
    fprintf(file, "%s\n", "} DcDrawApi;");
    fprintf(file, "%s\n", "");
    fprintf(file, "%s\n", "// Mouse hit registration and event queries available through dc_mouse.");
    fprintf(file, "%s\n", "typedef struct DcMouseApi {");
    fprintf(file, "%s\n", "    // Basic mouse hit registration.");
    fprintf(file, "%s\n", "    void (*rect)(DcDrawContext *draw_ctx, const char *id, DcVec2 position, DcVec2 size);");
    fprintf(file, "%s\n", "    void (*circle)(DcDrawContext *draw_ctx, const char *id, DcVec2 center, float radius);");
    fprintf(file, "%s\n", "    void (*ellipse)(DcDrawContext *draw_ctx, const char *id, DcVec2 center, DcVec2 radius);");
    fprintf(file, "%s\n", "    void (*polygon)(DcDrawContext *draw_ctx, const char *id, const DcVec2 *points, uint32_t point_count, DcVec2 position);");
    fprintf(file, "%s\n", "");
    fprintf(file, "%s\n", "    // Extended mouse hit registration with placement.");
    fprintf(file, "%s\n", "    void (*rect_ex)(DcDrawContext *draw_ctx, const char *id, DcVec2 position, DcVec2 size, DcPlacement placement);");
    fprintf(file, "%s\n", "    void (*circle_ex)(DcDrawContext *draw_ctx, const char *id, DcVec2 center, float radius, DcPlacement placement);");
    fprintf(file, "%s\n", "    void (*ellipse_ex)(DcDrawContext *draw_ctx, const char *id, DcVec2 center, DcVec2 radius, DcPlacement placement);");
    fprintf(file, "%s\n", "    void (*polygon_ex)(DcDrawContext *draw_ctx, const char *id, const DcVec2 *points, uint32_t point_count, DcVec2 position, DcPlacement placement);");
    fprintf(file, "%s\n", "");
    fprintf(file, "%s\n", "    // Target events resolved after the previous frame's hit registration.");
    fprintf(file, "%s\n", "    bool (*hovered)(DcDrawContext *draw_ctx, const char *id);");
    fprintf(file, "%s\n", "    bool (*pressed)(DcDrawContext *draw_ctx, const char *id);");
    fprintf(file, "%s\n", "    // Captured press ended, possibly outside the target.");
    fprintf(file, "%s\n", "    bool (*released)(DcDrawContext *draw_ctx, const char *id);");
    fprintf(file, "%s\n", "    bool (*active)(DcDrawContext *draw_ctx, const char *id);");
    fprintf(file, "%s\n", "    // Captured press ended while the pointer was over the target.");
    fprintf(file, "%s\n", "    bool (*clicked)(DcDrawContext *draw_ctx, const char *id);");
    fprintf(file, "%s\n", "");
    fprintf(file, "%s\n", "    // Current-frame mouse input in the draw context's local space.");
    fprintf(file, "%s\n", "    bool (*down)(DcDrawContext *draw_ctx);");
    fprintf(file, "%s\n", "    const DcMouse *(*get_state)(DcDrawContext *draw_ctx);");
    fprintf(file, "%s\n", "} DcMouseApi;");
    fprintf(file, "%s\n", "");

    fprintf(file, "%s\n", "// texture resources are owned by the app context.");
    fprintf(file, "%s\n", "typedef struct DcTextureApi {");
    fprintf(file, "%s\n", "    DcTextureId (*load_image)(DcAppContext *app_ctx, const char *path, DcVec2 *out_size);");
    fprintf(file, "%s\n", "    bool (*get_size)(DcAppContext *app_ctx, DcTextureId texture_id, DcVec2 *out_size);");
    fprintf(file, "%s\n", "} DcTextureApi;");
    fprintf(file, "%s\n", "");
    fprintf(file, "%s\n", "// planet resources are owned by the app context.");
    fprintf(file, "%s\n", "typedef struct DcPlanetApi {");
    fprintf(file, "%s\n", "    // planet resources live until app shutdown.");
    fprintf(file, "%s\n", "    DcPlanetHandle (*get_planet_by_id)(DcAppContext *app_ctx, const char *id);");
    fprintf(file, "%s\n", "    DcPlanetHandle (*create_planet)(DcAppContext *app_ctx, DcPlanetCreateInfo info);");
    fprintf(file, "%s\n", "    // fails if id already exists.");
    fprintf(file, "%s\n", "    DcPlanetHandle (*create_planet_with_id)(DcAppContext *app_ctx, const char *id, DcPlanetCreateInfo info);");
    fprintf(file, "%s\n", "    bool (*set_texture_geodetic)(DcAppContext *app_ctx, DcPlanetHandle planet, const char *path, double lat, double lon, float meters_per_pixel);");
    fprintf(file, "%s\n", "    bool (*set_texture_cartesian)(DcAppContext *app_ctx, DcPlanetHandle planet, const char *path, DcVec3d position, float meters_per_pixel);");
    fprintf(file, "%s\n", "    bool (*set_texture_projected)(DcAppContext *app_ctx, DcPlanetHandle planet, const char *path, DcVec2d origin, float meters_per_pixel);");
    fprintf(file, "%s\n", "    bool (*set_texture_geodetic_slot)(DcAppContext *app_ctx, DcPlanetHandle planet, uint32_t slot, const char *path, double lat, double lon, float meters_per_pixel);");
    fprintf(file, "%s\n", "    bool (*set_texture_cartesian_slot)(DcAppContext *app_ctx, DcPlanetHandle planet, uint32_t slot, const char *path, DcVec3d position, float meters_per_pixel);");
    fprintf(file, "%s\n", "    bool (*set_texture_projected_slot)(DcAppContext *app_ctx, DcPlanetHandle planet, uint32_t slot, const char *path, DcVec2d origin, float meters_per_pixel);");
    fprintf(file, "%s\n", "    bool (*clear_texture)(DcPlanetHandle planet, uint32_t slot);");
    fprintf(file, "%s\n", "    bool (*set_light_direction)(DcPlanetHandle planet, DcVec3 direction);");
    fprintf(file, "%s\n", "    DcPlanetViewHandle (*create_view_geodetic)(DcAppContext *app_ctx, DcPlanetHandle planet, uint32_t width, uint32_t height);");
    fprintf(file, "%s\n", "    DcPlanetViewHandle (*create_view_cartesian)(DcAppContext *app_ctx, DcPlanetHandle planet, uint32_t width, uint32_t height);");
    fprintf(file, "%s\n", "    bool (*set_view_shaders)(DcPlanetViewHandle view, const char *vertex_shader, const char *fragment_shader);");
    fprintf(file, "%s\n", "    DcPlanetGeojsonHandle (*load_geojson)(DcAppContext *app_ctx, const char *path);");
    fprintf(file, "%s\n", "    DcPlanetBreadcrumbsHandle (*create_breadcrumbs)(DcAppContext *app_ctx, DcPlanetCrs crs, uint32_t max_points, float point_spacing);");
    fprintf(file, "%s\n", "    // returns true only when the position is appended.");
    fprintf(file, "%s\n", "    bool (*update_breadcrumbs_geodetic)(DcPlanetBreadcrumbsHandle breadcrumbs, DcPlanetHandle planet, DcVec3d position);");
    fprintf(file, "%s\n", "    bool (*update_breadcrumbs_cartesian)(DcPlanetBreadcrumbsHandle breadcrumbs, DcVec3d position);");
    fprintf(file, "%s\n", "    void (*clear_breadcrumbs)(DcPlanetBreadcrumbsHandle breadcrumbs);");
    fprintf(file, "%s\n", "    DcPlanetBreadcrumbsPoints (*get_breadcrumbs_points)(DcPlanetBreadcrumbsHandle breadcrumbs);");
    fprintf(file, "%s\n", "} DcPlanetApi;");
    fprintf(file, "%s\n", "");

    fprintf(file, "%s\n", "// app-level functions require an explicit app context.");
    fprintf(file, "%s\n", "typedef struct DcAppApi {");
    fprintf(file, "%s\n", "    void *(*get_variable)(DcAppContext *app_ctx, const char *name);");
    fprintf(file, "%s\n", "} DcAppApi;");
    fprintf(file, "%s\n", "");
    fprintf(file, "%s\n", "// runtime hooks filled in by dcapp before user display_init().");
    fprintf(file, "%s\n", "");
    fprintf(file, "%s\n", "typedef struct DcInit {");
    fprintf(file, "%s\n", "    DcAppContext *app_ctx;");
    fprintf(file, "%s\n", "    const DcAppApi *app;");
    fprintf(file, "%s\n", "    const DcDrawApi *draw;");
    fprintf(file, "%s\n", "    const DcMouseApi *mouse;");
    fprintf(file, "%s\n", "    const DcTextureApi *texture;");
    fprintf(file, "%s\n", "    const DcPlanetApi *planet;");
    fprintf(file, "%s\n", "} DcInit;");
    fprintf(file, "%s\n", "");

    //- write callback declarations
    fprintf(file, "%s\n", "#if defined(_WIN32)");
    fprintf(file, "%s\n", "#define DCAPP_LOGIC_EXPORT __declspec(dllexport)");
    fprintf(file, "%s\n", "#elif defined(__GNUC__) || defined(__clang__)");
    fprintf(file, "%s\n", "#define DCAPP_LOGIC_EXPORT __attribute__((visibility(\"default\")))");
    fprintf(file, "%s\n", "#else");
    fprintf(file, "%s\n", "#define DCAPP_LOGIC_EXPORT");
    fprintf(file, "%s\n", "#endif");
    fprintf(file, "%s\n", "");
    fprintf(file, "%s\n", "#ifdef __cplusplus");
    fprintf(file, "%s\n", "extern \"C\" {");
    fprintf(file, "%s\n", "#endif");
    fprintf(file, "%s\n", "");
    fprintf(file, "%s\n", "// lifecycle callbacks get app_ctx for app-owned resources and optional user_data.");
    fprintf(file, "%s\n", "DCAPP_LOGIC_EXPORT void display_pre_init(const DcInit *init);");
    fprintf(file, "%s\n", "DCAPP_LOGIC_EXPORT void display_init(DcAppContext *app_ctx, void **user_data);");
    fprintf(file, "%s\n", "DCAPP_LOGIC_EXPORT void display_draw(DcAppContext *app_ctx, void *user_data);");
    fprintf(file, "%s\n", "DCAPP_LOGIC_EXPORT void display_close(DcAppContext *app_ctx, void *user_data);");
    fprintf(file, "%s\n", "");

    if (callbacks.count > 0) {
        fprintf(file, "%s\n", "// Callbacks referenced by XML Function and DrawFunction nodes.");
    }
    for (size_t ii = 0; ii < callbacks.count; ii++) {
        const DcLogicCallback *callback = &callbacks.values[ii];
        if (callback->type == DC_LOGIC_CALLBACK_TYPE_FUNCTION) {
            fprintf(
                file,
                "DCAPP_LOGIC_EXPORT void %s(DcAppContext *app_ctx, void *user_data);\n",
                callback->name);
        } else {
            fprintf(
                file,
                "DCAPP_LOGIC_EXPORT void %s(DcDrawContext *draw_ctx, const DcDrawFuncArgs *args, void *user_data);\n",
                callback->name);
        }
    }
    if (callbacks.count > 0) fprintf(file, "%s\n", "");

    fprintf(file, "%s\n", "#ifdef __cplusplus");
    fprintf(file, "%s\n", "}");
    fprintf(file, "%s\n", "#endif");
    fprintf(file, "%s\n", "");

    fprintf(file, "%s\n", "#if defined(_DCAPP_LOGIC_EXTERN_) && !defined(DCAPP_LOGIC_EXTERN)");
    fprintf(file, "%s\n", "#define DCAPP_LOGIC_EXTERN");
    fprintf(file, "%s\n", "#endif");
    fprintf(file, "%s\n", "");
    fprintf(file, "%s\n", "#ifndef DCAPP_LOGIC_EXTERN");
    fprintf(file, "%s\n", "");
    fprintf(file, "%s\n", "#ifdef __cplusplus");
    fprintf(file, "%s\n", "extern \"C\" {");
    fprintf(file, "%s\n", "#endif");
    fprintf(file, "%s\n", "");
    fprintf(file, "%s\n", "// api tables are filled by dcapp before display_init().");
    fprintf(file, "%s\n", "DcAppContext *dc_app_ctx;");
    fprintf(file, "%s\n", "const DcAppApi *dc_app;");
    fprintf(file, "%s\n", "const DcDrawApi *dc_draw;");
    fprintf(file, "%s\n", "const DcMouseApi *dc_mouse;");
    fprintf(file, "%s\n", "const DcTextureApi *dc_texture;");
    fprintf(file, "%s\n", "const DcPlanetApi *dc_planet;");
    fprintf(file, "%s\n", "");

    //- write generated variable pointers
    if (var_count > DC_APP_VARIABLE_REGISTRY_FIRST_INDEX) {
        fprintf(file, "%s\n", "// XML variable pointers resolved during display_pre_init().");
    }
    for (DcAppVariableRegistryVariableIndex var_index = DC_APP_VARIABLE_REGISTRY_FIRST_INDEX; var_index < var_count; var_index++) {
        const char *var_name = dc_app_variable_registry_get_variable_name(lookup, var_index);
        DcAppVariableRegistryValueIndex value_index = dc_app_variable_registry_get_variable_value_index(lookup, var_index);
        DcAppValue *value = dc_app_variable_registry_get_value(lookup, value_index);
        switch (value->type) {
            case DC_APP_VALUE_TYPE_STRING:
                fprintf(file, "char   (*%s)[%u];\n", var_name, value->string_capacity);
                break;
            case DC_APP_VALUE_TYPE_DOUBLE:
                fprintf(file, "double *%s;\n", var_name);
                break;
            case DC_APP_VALUE_TYPE_INTEGER:
                fprintf(file, "int    *%s;\n", var_name);
                break;
            case DC_APP_VALUE_TYPE_BOOLEAN:
                fprintf(file, "bool   *%s;\n", var_name);
                break;
            default:
                DC_LOG_ERROR("GenHeader", "Invalid variable value type %d", value->type);
                break;
        }
    }
    if (var_count > DC_APP_VARIABLE_REGISTRY_FIRST_INDEX) fprintf(file, "%s\n", "");

    //- write api and variable initialization
    fprintf(file, "%s\n", "// Legacy lookup helper for variables declared in XML.");
    fprintf(file, "%s\n", "// Deprecated: use generated variable pointers instead.");
    fprintf(file, "%s\n", "void *dc_get_variable(const char *name) {");
    fprintf(file, "%s\n", "    return dc_app->get_variable(dc_app_ctx, name);");
    fprintf(file, "%s\n", "}");
    fprintf(file, "%s\n", "");
    fprintf(file, "%s\n", "// Internal setup called before display_init().");
    fprintf(file, "%s\n", "DCAPP_LOGIC_EXPORT void display_pre_init(const DcInit *init) {");
    fprintf(file, "%s\n", "    if (!init) return;");
    fprintf(file, "%s\n", "    dc_app_ctx = init->app_ctx;");
    fprintf(file, "%s\n", "    dc_app = init->app;");
    fprintf(file, "%s\n", "    dc_draw = init->draw;");
    fprintf(file, "%s\n", "    dc_mouse = init->mouse;");
    fprintf(file, "%s\n", "    dc_texture = init->texture;");
    fprintf(file, "%s\n", "    dc_planet = init->planet;");

    for (DcAppVariableRegistryVariableIndex var_index = DC_APP_VARIABLE_REGISTRY_FIRST_INDEX; var_index < var_count; var_index++) {
        const char *var_name = dc_app_variable_registry_get_variable_name(lookup, var_index);
        DcAppVariableRegistryValueIndex value_index = dc_app_variable_registry_get_variable_value_index(lookup, var_index);
        DcAppValue *value = dc_app_variable_registry_get_value(lookup, value_index);
        switch (value->type) {
            case DC_APP_VALUE_TYPE_STRING:
                fprintf(file, "    %s = (char (*)[%u])dc_get_variable(\"%s\");\n", var_name, value->string_capacity, var_name);
                break;
            case DC_APP_VALUE_TYPE_DOUBLE:
                fprintf(file, "    %s = (double *)dc_get_variable(\"%s\");\n", var_name, var_name);
                break;
            case DC_APP_VALUE_TYPE_INTEGER:
                fprintf(file, "    %s = (int *)dc_get_variable(\"%s\");\n", var_name, var_name);
                break;
            case DC_APP_VALUE_TYPE_BOOLEAN:
                fprintf(file, "    %s = (bool *)dc_get_variable(\"%s\");\n", var_name, var_name);
                break;
            default:
                DC_LOG_ERROR("GenHeader", "Invalid variable value type %d", value->type);
                break;
        }
    }

    fprintf(file, "%s\n", "}");
    fprintf(file, "%s\n", "");

    // close the implementation linkage guard
    fprintf(file, "%s\n", "#ifdef __cplusplus");
    fprintf(file, "%s\n", "}");
    fprintf(file, "%s\n", "#endif");
    fprintf(file, "%s\n", "");

    //- write the extern translation unit view
    fprintf(file, "%s\n", "#else");
    fprintf(file, "%s\n", "");

    // open extern declarations with c linkage
    fprintf(file, "%s\n", "#ifdef __cplusplus");
    fprintf(file, "%s\n", "extern \"C\" {");
    fprintf(file, "%s\n", "#endif");
    fprintf(file, "%s\n", "");
    fprintf(file, "%s\n", "// Deprecated: use generated variable pointers instead.");
    fprintf(file, "%s\n", "void *dc_get_variable(const char *name);");
    fprintf(file, "%s\n", "extern DcAppContext *dc_app_ctx;");
    fprintf(file, "%s\n", "extern const DcAppApi *dc_app;");
    fprintf(file, "%s\n", "extern const DcDrawApi *dc_draw;");
    fprintf(file, "%s\n", "extern const DcMouseApi *dc_mouse;");
    fprintf(file, "%s\n", "extern const DcTextureApi *dc_texture;");
    fprintf(file, "%s\n", "extern const DcPlanetApi *dc_planet;");
    fprintf(file, "%s\n", "");

    if (var_count > DC_APP_VARIABLE_REGISTRY_FIRST_INDEX) {
        fprintf(file, "%s\n", "// XML variable pointers shared from the main logic translation unit.");
    }
    for (DcAppVariableRegistryVariableIndex var_index = DC_APP_VARIABLE_REGISTRY_FIRST_INDEX; var_index < var_count; var_index++) {
        const char *var_name = dc_app_variable_registry_get_variable_name(lookup, var_index);
        DcAppVariableRegistryValueIndex value_index = dc_app_variable_registry_get_variable_value_index(lookup, var_index);
        DcAppValue *value = dc_app_variable_registry_get_value(lookup, value_index);
        switch (value->type) {
            case DC_APP_VALUE_TYPE_STRING:
                fprintf(file, "extern char   (*%s)[%u];\n", var_name, value->string_capacity);
                break;
            case DC_APP_VALUE_TYPE_DOUBLE:
                fprintf(file, "extern double *%s;\n", var_name);
                break;
            case DC_APP_VALUE_TYPE_INTEGER:
                fprintf(file, "extern int    *%s;\n", var_name);
                break;
            case DC_APP_VALUE_TYPE_BOOLEAN:
                fprintf(file, "extern bool   *%s;\n", var_name);
                break;
            default:
                DC_LOG_ERROR("GenHeader", "Invalid variable value type %d", value->type);
                break;
        }
    }
    if (var_count > DC_APP_VARIABLE_REGISTRY_FIRST_INDEX) fprintf(file, "%s\n", "");

    fprintf(file, "%s\n", "#ifdef __cplusplus");
    fprintf(file, "%s\n", "}");
    fprintf(file, "%s\n", "#endif");
    fprintf(file, "%s\n", "");

    //- close the generated header
    fprintf(file, "%s\n", "#endif");
    fprintf(file, "%s\n", "#endif");

    fclose(file);

    // replace the header only when its contents changed, so builds that depend on it
    // (like a sim's logic library) only rebuild when they need to
    size_t old_size = 0;
    size_t new_size = 0;
    unsigned char *old_contents = dc_utils_load_binary_file(logic_filepath, &old_size);
    unsigned char *new_contents = dc_utils_load_binary_file(temp_filepath, &new_size);
    bool unchanged = old_contents && new_contents && old_size == new_size && memcmp(old_contents, new_contents, new_size) == 0;
    free(old_contents);
    free(new_contents);

    if (unchanged) {
        remove(temp_filepath);
    } else {
        remove(logic_filepath); // rename does not replace an existing file on windows
        if (rename(temp_filepath, logic_filepath) != 0) {
            perror("DCAPP main(): Unable to write header");
            return 1;
        }
    }
    return 0;
}

//~ xml discovery

// collect callback names for generated declarations
static void _register_callback(xmlNodePtr xml_node, DcLogicCallbackType type, DcLogicCallbacks *callbacks) {
    xmlChar *raw_name = xmlGetProp(xml_node, BAD_CAST "Name");
    if (!raw_name || raw_name[0] == '\0') {
        DC_LOG_ERROR(
            "GenHeader",
            "<%s> is missing a callback Name",
            (const char *)xml_node->name);
        callbacks->failed = true;
        if (raw_name) xmlFree(raw_name);
        return;
    }
    if (!dc_utils_string_is_c_identifier((const char *)raw_name)) {
        DC_LOG_ERROR(
            "GenHeader",
            "<%s> Name '%s' is not a valid C identifier for a generated symbol",
            (const char *)xml_node->name,
            (const char *)raw_name);
        callbacks->failed = true;
        xmlFree(raw_name);
        return;
    }

    // reject names reused across incompatible callback signatures
    for (size_t ii = 0; ii < callbacks->count; ii++) {
        if (strcmp(callbacks->values[ii].name, (const char *)raw_name) != 0) continue;
        if (callbacks->values[ii].type != type) {
            DC_LOG_ERROR(
                "GenHeader",
                "Callback '%s' is used by both <Function> and <DrawFunction>",
                (const char *)raw_name);
            callbacks->failed = true;
        }
        xmlFree(raw_name);
        return;
    }

    if (callbacks->count == callbacks->capacity) {
        size_t new_capacity = callbacks->capacity ? callbacks->capacity * 2 : 8;
        void *new_values = realloc(callbacks->values, new_capacity * sizeof(*callbacks->values));
        if (!new_values) {
            DC_LOG_ERROR("GenHeader", "Unable to allocate callback declarations");
            callbacks->failed = true;
            xmlFree(raw_name);
            return;
        }
        callbacks->values = new_values;
        callbacks->capacity = new_capacity;
    }

    size_t name_length = strlen((const char *)raw_name);
    char *name = malloc(name_length + 1);
    if (!name) {
        DC_LOG_ERROR("GenHeader", "Unable to allocate callback name");
        callbacks->failed = true;
        xmlFree(raw_name);
        return;
    }

    memcpy(name, raw_name, name_length + 1);
    callbacks->values[callbacks->count++] = (DcLogicCallback){
        .name = name,
        .type = type,
    };
    xmlFree(raw_name);
}

void _process_node_children(xmlNodePtr xml_node, DcAppVariableRegistryContext *lookup, DcLogicCallbacks *callbacks) {
    xmlNodePtr xml_child_node = xml_node->children;
    while (xml_child_node) {
        _process_node(xml_child_node, lookup, callbacks);
        xml_child_node = xml_child_node->next;
    }
}

void _process_node(xmlNodePtr xml_node, DcAppVariableRegistryContext *lookup, DcLogicCallbacks *callbacks) {

    switch (dc_app_xml_element_type_from_xml_node(xml_node)) {

        // ignore non-element nodes
        case DC_APP_XML_ELEMENT_TYPE_NONELEM: {
            return;
        }

        case DC_APP_XML_ELEMENT_TYPE_VARIABLE: {

            //- validate the generated variable name
            xmlChar *raw_name = xmlNodeGetContent(xml_node);
            char clean_name[DC_APP_VALUE_STRING_BUFFER_SIZE];
            bool valid_name = false;
            if (raw_name) {
                strncpy(clean_name, (const char *)raw_name, DC_APP_VALUE_STRING_BUFFER_SIZE - 1);
                clean_name[DC_APP_VALUE_STRING_BUFFER_SIZE - 1] = '\0';
                xmlFree(raw_name);
                dc_utils_trim_whitespace_inplace(clean_name);
                if (clean_name[0] == '\0') {
                    DC_LOG_ERROR("GenHeader", "Empty variable name in <Variable> definition");
                    callbacks->failed = true;
                } else if (!dc_utils_string_is_c_identifier(clean_name)) {
                    DC_LOG_ERROR(
                        "GenHeader",
                        "<Variable> name '%s' is not a valid C identifier for a generated symbol",
                        clean_name);
                    callbacks->failed = true;
                } else {
                    valid_name = true;
                }
            } else {
                DC_LOG_ERROR("GenHeader", "Node content missing in <Variable> definition");
                clean_name[0] = '\0';
                callbacks->failed = true;
            }

            xmlChar *raw_type = xmlGetProp(xml_node, BAD_CAST "Type");
            DcAppValueType type = DC_APP_VALUE_TYPE_STRING;
            if (raw_type) {
                char clean_type[DC_APP_VALUE_STRING_BUFFER_SIZE];
                strncpy(clean_type, (const char *)raw_type, DC_APP_VALUE_STRING_BUFFER_SIZE - 1);
                clean_type[DC_APP_VALUE_STRING_BUFFER_SIZE - 1] = '\0';
                xmlFree(raw_type);
                type = (DcAppValueType)dc_utils_string_to_integer(clean_type);
            }

            // capacity sizes the generated string declaration (initial values do not affect declarations)
            uint32_t capacity = DC_APP_VALUE_DEFAULT_VARIABLE_CAPACITY;
            xmlChar *raw_capacity = xmlGetProp(xml_node, BAD_CAST "Capacity");
            if (raw_capacity) {
                int parsed_capacity = dc_utils_string_to_integer((const char *)raw_capacity);
                if (parsed_capacity > 1) {
                    capacity = (uint32_t)parsed_capacity;
                } else {
                    DC_LOG_ERROR("GenHeader", "Invalid Capacity '%s' for '%s'", (const char *)raw_capacity, clean_name);
                    callbacks->failed = true;
                }
                xmlFree(raw_capacity);
            }

            if (!valid_name) {
                break;
            }

            DcAppValue value = {};
            value.type = type;
            value.string_capacity = capacity;
            DcAppVariableRegistryValueIndex value_index = dc_app_variable_registry_register_value(lookup, &value);
            dc_app_variable_registry_register_variable(lookup, clean_name, value_index);
            break;
        }

        case DC_APP_XML_ELEMENT_TYPE_FUNCTION: {
            _register_callback(xml_node, DC_LOGIC_CALLBACK_TYPE_FUNCTION, callbacks);
            _process_node_children(xml_node, lookup, callbacks);
            break;
        }

        case DC_APP_XML_ELEMENT_TYPE_DRAW_FUNCTION: {
            _register_callback(xml_node, DC_LOGIC_CALLBACK_TYPE_DRAW_FUNCTION, callbacks);
            _process_node_children(xml_node, lookup, callbacks);
            break;
        }

        default: {
            _process_node_children(xml_node, lookup, callbacks);
            break;
        }
    }
}
