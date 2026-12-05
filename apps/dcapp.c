#include "pl.h"
#define PL_MATH_INCLUDE_FUNCTIONS
#include "pl_math.h"

#include "pl_draw_ext.h"
#include "pl_gpu_allocators_ext.h"
#include "pl_graphics_ext.h"
#include "pl_platform_ext.h"
#include "pl_screen_log_ext.h"
#include "pl_shader_ext.h"
#include "pl_starter_ext.h"
#include "pl_vfs_ext.h"

#include "dc_draw_backend_ext.h"
#include "dc_draw_ext.h"

#include "app/xml_preprocessor.h"
#include "app/data_link.h"
#include "app/draw.h"
#include "app/draw_api.h"
#include "app/display_runtime.h"
#include "app/font.h"
#include "app/display_logic_api.h"
#include "app/display_logic.h"
#include "app/variable_registry.h"
#include "app/node.h"
#include "app/pixelstream.h"
#include "app/planet.h"
#include "app/planet_api.h"
#include "app/display_model.h"
#include "app/texture.h"
#include "app/texture_api.h"
#include "app/display_builder.h"
#include "app/value.h"

#define PL_JSON_IMPLEMENTATION
#include "pl_json.h"

#include "utils/log.h"
#include "utils/time.h"

#include <libxml/parser.h>

#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// bench: peak resident memory comes from the operating system
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <psapi.h>
#else
#include <sys/resource.h>
#endif

//~ application state

typedef struct _BenchSample {
    double total_ms; // frame start to the next frame start
    double begin_ms; // inside the starter's begin_frame
    double end_ms;   // inside the starter's end_main_pass and end_frame (submit, present)
} _BenchSample;

// subsystems own the state behind this composition root
struct DcAppContext {
    DcAppXmlPreprocessorContext *config;
    plWindow *pl_window;

    DcAppDisplayModelContext *scene;
    DcAppFontContext *fonts;
    DcAppTextureContext *textures;
    DcAppPixelstreamContext *pixelstreams;
    DcAppPlanetContext *planets;
    DcAppDisplayLogicContext *logic;
    DcAppDataLinkContext *data_link;
    DcAppDrawContext *draw;
    DcAppDisplayRuntimeContext *renderer;

    //- bench (--bench-frames): per-frame timings held in memory and written once at exit
    uint32_t bench_frames; // 0 when not benchmarking
    uint32_t bench_count;  // completed samples
    const char *bench_out;
    _BenchSample *bench_samples;
    double bench_frame_start; // start of the frame whose sample is still open
    bool bench_sample_open;
    double bench_load_start;    // entry to the first pl_app_load
    double bench_load_ms;       // bench_load_start to the start of the first frame
    size_t bench_peak_vram;     // most device memory pilotlight had allocated, in bytes
    size_t bench_peak_host_gfx; // most host-visible graphics memory, in bytes
};

typedef struct DcAppContext _AppData;

static const plMemoryI *_ext_memory = NULL;
static const plWindowI *_ext_windows = NULL;
static const plFileI *_ext_file = NULL;
static const plStarterI *_ext_starter = NULL;
static const plIOI *_ext_ioi = NULL;
static const plGraphicsI *_ext_gfx = NULL;
static const plGPUAllocatorsI *_ext_gpu_allocators = NULL;
static const plVfsI *_ext_vfs = NULL;
static const plShaderI *_ext_shader = NULL;
static const plScreenLogI *_ext_screen_log = NULL;
static const dcDrawI *_ext_dc_draw = NULL;
static const dcDrawBackendI *_ext_dc_draw_backend = NULL;

#define PL_ALLOC(x) _ext_memory->tracked_realloc(NULL, (x), __FILE__, __LINE__)
#define PL_FREE(x) _ext_memory->tracked_realloc((x), 0, __FILE__, __LINE__)

//~ declarations

PL_EXPORT void *pl_app_load(plApiRegistryI *api_registry, _AppData *app_data);
PL_EXPORT void pl_app_shutdown(_AppData *app_data);
PL_EXPORT void pl_app_resize(plWindow *window, _AppData *app_data);
PL_EXPORT void pl_app_update(_AppData *app_data);

static void _load_apis(plApiRegistryI *api_registry);
static void _pre_init_logic(_AppData *app_data);
static void _bootstrap_runtime(DcAppContext *app_context, DcAppDisplayBuilderContext *xml_ctx, DcAppNode *window_node);
static void *_get_variable(DcAppContext *app_ctx, const char *name);
static double _get_update_rate(_AppData *app_data);
static void _refresh_values(DcAppVariableRegistryContext *lookup);

static DcAppTextureId _texture_load_image(DcAppContext *app_context, const char *path, DcAppVec2 *out_size);
static bool _texture_get_size(DcAppContext *app_context, DcAppTextureId texture, DcAppVec2 *out_size);

static DcAppPlanetHandle _planet_get_by_id(DcAppContext *app_context, const char *id);
static DcAppPlanetHandle _planet_create(DcAppContext *app_context, DcAppPlanetCreateInfo info);
static DcAppPlanetHandle _planet_create_with_id(DcAppContext *app_context, const char *id, DcAppPlanetCreateInfo info);
static bool _planet_set_texture_geodetic(DcAppContext *app_context, DcAppPlanetHandle planet, const char *path, double lat, double lon, float meters_per_pixel);
static bool _planet_set_texture_cartesian(DcAppContext *app_context, DcAppPlanetHandle planet, const char *path, DcAppVec3d position, float meters_per_pixel);
static bool _planet_set_texture_projected(DcAppContext *app_context, DcAppPlanetHandle planet, const char *path, DcAppVec2d origin, float meters_per_pixel);
static bool _planet_set_texture_geodetic_slot(DcAppContext *app_context, DcAppPlanetHandle planet, uint32_t slot, const char *path, double lat, double lon, float meters_per_pixel);
static bool _planet_set_texture_cartesian_slot(DcAppContext *app_context, DcAppPlanetHandle planet, uint32_t slot, const char *path, DcAppVec3d position, float meters_per_pixel);
static bool _planet_set_texture_projected_slot(DcAppContext *app_context, DcAppPlanetHandle planet, uint32_t slot, const char *path, DcAppVec2d origin, float meters_per_pixel);
static DcAppPlanetViewHandle _planet_create_view_geodetic(DcAppContext *app_context, DcAppPlanetHandle planet, uint32_t width, uint32_t height);
static DcAppPlanetViewHandle _planet_create_view_cartesian(DcAppContext *app_context, DcAppPlanetHandle planet, uint32_t width, uint32_t height);
static DcAppPlanetGeojsonHandle _planet_load_geojson(DcAppContext *app_context, const char *path);
static DcAppPlanetBreadcrumbsHandle _planet_create_breadcrumbs(DcAppContext *app_context, DcAppPlanetCrs crs, uint32_t max_points, float point_spacing);

//~ logic api tables

static const DcAppDisplayLogicApi _app_api = {
    .get_variable = _get_variable,
};

static const DcAppTextureApi _texture_api = {
    .load_image = _texture_load_image,
    .get_size = _texture_get_size,
};

static const DcAppPlanetApi _planet_api = {
    .get_planet_by_id = _planet_get_by_id,
    .create_planet = _planet_create,
    .create_planet_with_id = _planet_create_with_id,
    .set_texture_geodetic = _planet_set_texture_geodetic,
    .set_texture_cartesian = _planet_set_texture_cartesian,
    .set_texture_projected = _planet_set_texture_projected,
    .set_texture_geodetic_slot = _planet_set_texture_geodetic_slot,
    .set_texture_cartesian_slot = _planet_set_texture_cartesian_slot,
    .set_texture_projected_slot = _planet_set_texture_projected_slot,
    .clear_texture = dc_app_planet_clear_texture,
    .set_light_direction = dc_app_planet_set_light_direction,
    .create_view_geodetic = _planet_create_view_geodetic,
    .create_view_cartesian = _planet_create_view_cartesian,
    .set_view_shaders = dc_app_planet_set_view_shaders,
    .load_geojson = _planet_load_geojson,
    .create_breadcrumbs = _planet_create_breadcrumbs,
    .update_breadcrumbs_geodetic = dc_app_planet_update_breadcrumbs_geodetic,
    .update_breadcrumbs_cartesian = dc_app_planet_update_breadcrumbs_cartesian,
    .clear_breadcrumbs = dc_app_planet_clear_breadcrumbs,
    .get_breadcrumbs_points = dc_app_planet_get_breadcrumbs_points,
};

//~ application entry points

PL_EXPORT void *pl_app_load(plApiRegistryI *api_registry, _AppData *app_data) {

    if (app_data) {
        // refresh api pointers while preserving hot-reloaded state
        _load_apis(api_registry);
        _pre_init_logic(app_data);
        return app_data;
    }

    const double load_start = dc_utils_time_get();

    //- load extensions and api tables

    const plExtensionRegistryI *extension_registry = pl_get_api_latest(api_registry, plExtensionRegistryI);

    // load pilotlight extensions
    extension_registry->load("pl_unity_ext", NULL, NULL, true);
    extension_registry->load("pl_platform_ext", "pl_load_platform_ext", "pl_unload_platform_ext", false);
    extension_registry->load("pl_shader_ext", "pl_load_shader_ext", "pl_unload_shader_ext", true);
    extension_registry->load("pl_graphics_ext", "pl_load_graphics_ext", "pl_unload_graphics_ext", true);

    // load dcapp rendering extensions
    extension_registry->load("dc_draw_ext", NULL, NULL, true);
    extension_registry->load("dc_draw_backend_ext", NULL, NULL, true);
    extension_registry->load("pl_planet_processor_ext", NULL, NULL, true);
    extension_registry->load("pl_planet_ext", NULL, NULL, true);
    _load_apis(api_registry);

    //- create application state

    app_data = (_AppData *)PL_ALLOC(sizeof(_AppData));
    memset(app_data, 0, sizeof(_AppData));
    app_data->bench_load_start = load_start;

    //- preprocess the display configuration

    plIO *_ext_io = _ext_ioi->get_io();
    if (_ext_io->iArgc < 4) {
        DC_LOG_ERROR("App", "Missing dcapp config file");
        PL_FREE(app_data);
        exit(EXIT_FAILURE);
    }

    // find the preprocessed output before collecting constants
    const char *preprocessed_output = NULL;
    int const_count = 0;
    char **const_args = NULL;

    for (int ii = 4; ii < _ext_io->iArgc; ii++) {
        if (strcmp(_ext_io->apArgv[ii], "--preprocessed") == 0 && ii + 1 < _ext_io->iArgc) {
            preprocessed_output = _ext_io->apArgv[++ii];
        } else if (strcmp(_ext_io->apArgv[ii], "--bench-frames") == 0 && ii + 1 < _ext_io->iArgc) {
            app_data->bench_frames = (uint32_t)strtoul(_ext_io->apArgv[++ii], NULL, 10);
        } else if (strcmp(_ext_io->apArgv[ii], "--bench-out") == 0 && ii + 1 < _ext_io->iArgc) {
            app_data->bench_out = _ext_io->apArgv[++ii];
        }
    }
    if (app_data->bench_frames > 0) {
        if (!app_data->bench_out) app_data->bench_out = "bench.csv";
        app_data->bench_samples = (_BenchSample *)calloc(app_data->bench_frames, sizeof(_BenchSample));
    }

    // collect constant arguments apart from the output option
    if (_ext_io->iArgc > 4) {
        const_args = (char **)malloc(sizeof(char *) * (_ext_io->iArgc - 4));
        for (int ii = 4; ii < _ext_io->iArgc; ii++) {
            const char *arg = _ext_io->apArgv[ii];
            if ((strcmp(arg, "--preprocessed") == 0 || strcmp(arg, "--bench-frames") == 0 || strcmp(arg, "--bench-out") == 0) &&
                ii + 1 < _ext_io->iArgc) {
                ii++; // skip the option's value
                continue;
            }
            const_args[const_count++] = _ext_io->apArgv[ii];
        }
    }

    // create the preprocessor context
    const char *config_filepath = _ext_io->apArgv[3];
    if (const_count > 0) {
        app_data->config = dc_app_xml_preprocessor_context_create(config_filepath, const_args, const_count);
    } else {
        app_data->config = dc_app_xml_preprocessor_context_create(config_filepath, NULL, 0);
    }
    free(const_args);

    // export path roots before expanding xml paths
    dc_app_xml_preprocessor_export_environment(app_data->config);
    if (!dc_app_xml_preprocessor_preprocess(app_data->config)) {
        dc_app_xml_preprocessor_context_destroy(app_data->config);
        PL_FREE(app_data);
        exit(EXIT_FAILURE);
    }

    // create model-side subsystem contexts
    app_data->scene = dc_app_display_model_context_create();
    app_data->planets = dc_app_planet_context_create(dc_app_xml_preprocessor_directory(app_data->config));
    app_data->logic = dc_app_display_logic_context_create();
    app_data->data_link = dc_app_data_link_context_create();

    // resolve the shared variable registry
    DcAppVariableRegistryContext *lookup = dc_app_display_model_get_variable_registry(app_data->scene);

    dc_app_variable_registry_set_suppress_missing_variable(
        lookup,
        dc_app_xml_preprocessor_suppresses_missing_variable(app_data->config));

    // save the expanded xml when requested
    dc_app_xml_preprocessor_save_preprocessed(app_data->config, preprocessed_output);

    DcAppDisplayBuilderContext *xml_ctx = dc_app_display_builder_context_create(
        (DcAppContext *)app_data,
        app_data->scene,
        app_data->logic,
        app_data->data_link,
        dc_app_xml_preprocessor_root_directory(app_data->config),
        _bootstrap_runtime);

    //- build and seal the display model

    xmlNodePtr root = dc_app_xml_preprocessor_root(app_data->config);
    dc_app_display_builder_process_xml_node(
        xml_ctx,
        root,
        NODE_INDEX_UNDEFINED,
        DC_APP_XML_ELEMENT_TYPE_UNDEFINED,
        dc_app_xml_preprocessor_directory(app_data->config));
    // freeze value storage before logic publishes pointers into it
    dc_app_variable_registry_seal(lookup);
    dc_app_display_builder_context_destroy(xml_ctx);

    //- initialize runtime resources and logic

    // initialize planet render instances
    dc_app_display_runtime_initialize_planets(app_data->renderer);

    // link logic values and api tables
    _pre_init_logic(app_data);

    // run the display logic initializer
    dc_app_display_logic_initialize(app_data->logic, (DcAppContext *)app_data);

    return app_data;
}

PL_EXPORT void pl_app_shutdown(_AppData *app_data) {

    //- stop application logic

    // close logic and unload its shared library
    dc_app_display_logic_context_destroy(app_data->logic, (DcAppContext *)app_data);
    app_data->logic = NULL;

    //- drain gpu work

    plDevice *device = _ext_starter->get_device();

    // wait for gpu work before destroying resources
    _ext_gfx->flush_device(device);

    //- destroy application contexts

    // release display and draw state
    dc_app_display_runtime_context_destroy(app_data->renderer);
    dc_app_draw_context_destroy(app_data->draw);

    // release pixelstream sources and global state
    dc_app_pixelstream_context_destroy(app_data->pixelstreams);

    // release font state
    dc_app_font_context_destroy(app_data->fonts);

    // release texture state
    dc_app_texture_context_destroy(app_data->textures);

    // release planets before the starter cleans up the resource manager
    dc_app_planet_context_destroy(app_data->planets);

    // release trick and edge links
    dc_app_data_link_context_destroy(app_data->data_link);

    // release the model and expanded configuration
    dc_app_display_model_context_destroy(app_data->scene);
    dc_app_xml_preprocessor_context_destroy(app_data->config);

    //- destroy rendering extensions

    // release draw gpu objects and the font atlas
    _ext_dc_draw_backend->cleanup_font_atlas(NULL);
    _ext_dc_draw_backend->cleanup();
    _ext_dc_draw->cleanup();

    // release gpu allocators and the starter
    _ext_gpu_allocators->cleanup(device);
    _ext_starter->cleanup();
    _ext_windows->destroy(app_data->pl_window);
    free(app_data->bench_samples);
    PL_FREE(app_data);
}

PL_EXPORT void pl_app_resize(plWindow *window, _AppData *app_data) {
    (void)window;
    (void)app_data;
    _ext_starter->resize();
}

PL_EXPORT void pl_app_update(_AppData *app_data) {

    //- begin the frame

    // bench: this frame's start closes the previous frame's sample
    const bool bench = app_data->bench_frames > 0;
    const double frame_start = bench ? dc_utils_time_get() : 0.0;
    if (bench && app_data->bench_count == 0 && !app_data->bench_sample_open) {
        app_data->bench_load_ms = (frame_start - app_data->bench_load_start) * 1000.0;
    }
    if (bench && app_data->bench_sample_open) {
        app_data->bench_samples[app_data->bench_count++].total_ms = (frame_start - app_data->bench_frame_start) * 1000.0;
        app_data->bench_sample_open = false;

        // the run is complete: write every sample and stop
        if (app_data->bench_count == app_data->bench_frames) {
            FILE *file = fopen(app_data->bench_out, "w");
            if (file) {
                // peak resident memory: kilobytes on linux, bytes on macos and windows
                double peak_ram_mb = 0.0;
#ifdef _WIN32
                PROCESS_MEMORY_COUNTERS counters;
                if (GetProcessMemoryInfo(GetCurrentProcess(), &counters, sizeof(counters))) {
                    peak_ram_mb = (double)counters.PeakWorkingSetSize / (1024.0 * 1024.0);
                }
#else
                struct rusage usage;
                if (getrusage(RUSAGE_SELF, &usage) == 0) {
#ifdef __APPLE__
                    peak_ram_mb = (double)usage.ru_maxrss / (1024.0 * 1024.0);
#else
                    peak_ram_mb = (double)usage.ru_maxrss / 1024.0;
#endif
                }
#endif
                fprintf(file, "# load_ms=%.1f peak_ram_mb=%.1f peak_vram_mb=%.1f peak_host_gfx_mb=%.1f\n", app_data->bench_load_ms, peak_ram_mb,
                        (double)app_data->bench_peak_vram / (1024.0 * 1024.0), (double)app_data->bench_peak_host_gfx / (1024.0 * 1024.0));
                fprintf(file, "frame,total_ms,begin_ms,end_ms\n");
                for (uint32_t ii = 0; ii < app_data->bench_count; ii++) {
                    const _BenchSample *sample = &app_data->bench_samples[ii];
                    fprintf(file, "%u,%.6f,%.6f,%.6f\n", ii, sample->total_ms, sample->begin_ms, sample->end_ms);
                }
                fclose(file);
            } else {
                DC_LOG_ERROR("App", "Could not write bench output '%s'", app_data->bench_out);
            }
            _ext_ioi->get_io()->bRunning = false;
            return;
        }
    }

    // let the starter defer frames during swapchain recreation
    if (!_ext_starter->begin_frame()) {
        return;
    }
    const double begin_ms = bench ? (dc_utils_time_get() - frame_start) * 1000.0 : 0.0;

    DcAppVariableRegistryContext *lookup = dc_app_display_model_get_variable_registry(app_data->scene);

    //- update application state

    // apply external writes before refreshing cached values
    dc_app_data_link_update(app_data->data_link, lookup);

    // ingest pixelstream frames
    dc_app_pixelstream_update(app_data->pixelstreams);

    // advance display logic
    dc_app_display_logic_update(app_data->logic, (DcAppContext *)app_data, _get_update_rate(app_data));

    // synchronize cached value representations
    _refresh_values(lookup);

    // assemble frame input
    plVec2 mouse_position = _ext_ioi->get_mouse_pos();

    DcAppDrawFrameInput draw_input = {
        .mouse_position = mouse_position,
        .mouse_position_valid = isfinite(mouse_position.x) && isfinite(mouse_position.y),
        .mouse_down = _ext_ioi->is_mouse_down(PL_MOUSE_BUTTON_LEFT),
    };
    for (int ii = 0; ii < PL_KEY_COUNT; ii++) {
        draw_input.keys_down[ii] = _ext_ioi->is_key_down(PL_KEY_NAMED_KEY_BEGIN + ii);
    }

    //- build the frame

    // begin backend dynamic data allocation
    _ext_dc_draw_backend->new_frame();

    // reset draw batches with current input
    dc_app_draw_context_begin(app_data->draw, draw_input);

    // prepare planet textures and definitions
    dc_app_display_runtime_update_planets(app_data->renderer);

    // render the display node tree
    dc_app_display_runtime_render(app_data->renderer, app_data->draw);
    dc_app_draw_context_end(app_data->draw);

    // apply deferred sets atomically after traversal
    dc_app_display_runtime_flush_deferred_sets(app_data->renderer);

    // recover any unpopped variable stacks
    dc_app_variable_registry_reset_variable_stacks(lookup);

    //- submit the frame

    // begin the main render pass
    plCommandBuffer *command_buffer = _ext_starter->begin_main_pass();

    // submit ordered draw batches
    dc_app_draw_context_submit(app_data->draw, command_buffer);

    // the starter submits and presents in end_main_pass, since the main pass is explicit
    const double end_start = bench ? dc_utils_time_get() : 0.0;
    _ext_starter->end_main_pass();

    // finish starter frame ownership last
    _ext_starter->end_frame();

    // bench: open this frame's sample; its total is set when the next frame starts
    if (bench) {
        _BenchSample *sample = &app_data->bench_samples[app_data->bench_count];
        sample->begin_ms = begin_ms;
        sample->end_ms = (dc_utils_time_get() - end_start) * 1000.0;
        app_data->bench_frame_start = frame_start;
        app_data->bench_sample_open = true;

        const size_t vram = _ext_gfx->get_local_memory_in_use();
        const size_t host_gfx = _ext_gfx->get_host_memory_in_use();
        if (vram > app_data->bench_peak_vram) app_data->bench_peak_vram = vram;
        if (host_gfx > app_data->bench_peak_host_gfx) app_data->bench_peak_host_gfx = host_gfx;
    }

    // commit interaction state for the next frame
    dc_app_draw_context_commit(app_data->draw);
}

//~ runtime setup

static void _pre_init_logic(_AppData *app_data) {
    // expose only dcapp-owned api tables to logic
    const DcAppDisplayLogicInit init = {
        .app_ctx = (DcAppContext *)app_data,
        .app = &_app_api,
        .draw = dc_app_draw_api(),
        .mouse = dc_app_mouse_api(),
        .texture = &_texture_api,
        .planet = &_planet_api,
    };
    dc_app_display_logic_pre_init(app_data->logic, &init);
}

static void _bootstrap_runtime(DcAppContext *app_context, DcAppDisplayBuilderContext *xml_ctx, DcAppNode *window_node) {
    _AppData *app_data = (_AppData *)app_context;

    //- mount runtime paths
    _ext_vfs->mount_directory("/shaders-terrain", "../../shaders", PL_VFS_MOUNT_FLAGS_NONE);
    _ext_vfs->mount_directory("/assets", "../../data", PL_VFS_MOUNT_FLAGS_NONE);
    _ext_vfs->mount_directory("/cache", "cache", PL_VFS_MOUNT_FLAGS_NONE);
    _ext_vfs->mount_directory("/shaders", "../shaders", PL_VFS_MOUNT_FLAGS_NONE);
    _ext_vfs->mount_directory("/tiles", "../../data", PL_VFS_MOUNT_FLAGS_NONE);

    // pilotlight writes compiled shaders and converted textures under /cache
    _ext_file->create_directory("cache");
    _ext_file->create_directory("cache/shaders");
    _ext_file->create_directory("cache/textures");

    //- create the display window
    plWindowDesc window_desc = {};
    window_desc.pcTitle = window_node->window.title;
    window_desc.uWidth = window_node->window.fullscreen && window_node->window.init_dimension.x < 1.0f
                             ? 1280u
                             : (uint32_t)window_node->window.init_dimension.x;
    window_desc.uHeight = window_node->window.fullscreen && window_node->window.init_dimension.y < 1.0f
                              ? 720u
                              : (uint32_t)window_node->window.init_dimension.y;
    window_desc.iXPos = (int)window_node->window.init_position.x;
    window_desc.iYPos = (int)window_node->window.init_position.y;
    _ext_windows->create(window_desc, &(app_data->pl_window));

    if (window_node->window.fullscreen) {
        plFullScreenDesc fullscreen_desc = {};
        fullscreen_desc.tMode = PL_FULLSCREEN_MODE_BORDERLESS;
        fullscreen_desc.iMonitor = -1;
        _ext_windows->set_fullscreen(app_data->pl_window, &fullscreen_desc);
    }

    _ext_windows->show(app_data->pl_window);

    //- initialize rendering

    // let the starter initialize shared rendering extensions
    plStarterInit tStarterInit = {
        .eFlags = PL_STARTER_FLAGS_ALL_EXTENSIONS & (~PL_STARTER_FLAGS_SHADER_EXT) | PL_STARTER_FLAGS_MSAA | PL_STARTER_FLAGS_DEPTH_BUFFER,
        .ptWindow = app_data->pl_window};
    // bench: vsync would hold every frame to the display's refresh interval
    if (app_data->bench_frames > 0) tStarterInit.eFlags |= PL_STARTER_FLAGS_VSYNC_OFF;
    _ext_starter->initialize(tStarterInit);

#ifdef NDEBUG
    _ext_screen_log->set_flags(PL_SCREEN_LOG_FLAGS_HIDE_MESSAGES);
#endif

    // resolve the initialized device
    plDevice *device = _ext_starter->get_device();

    // initialize dc draw outside the starter extension set
    dcDrawInit tDrawInit = {0};
    _ext_dc_draw->initialize(&tDrawInit);
    _ext_dc_draw_backend->initialize(device);

    // create the default font atlas
    app_data->fonts = dc_app_font_context_create();
    dc_app_display_builder_set_fonts(xml_ctx, app_data->fonts);

    // initialize shader compilation paths
    plShaderOptions shader_options = {};
    shader_options.apcIncludeDirectories[0] = "/shaders/";
    shader_options.apcIncludeDirectories[1] = "/shaders-terrain/";
    shader_options.apcDirectories[0] = "/shaders/";
    shader_options.apcDirectories[1] = "/shaders-terrain/";
    shader_options.eFlags = PL_SHADER_FLAGS_AUTO_OUTPUT | PL_SHADER_FLAGS_INCLUDE_DEBUG | PL_SHADER_FLAGS_ALWAYS_COMPILE;
    _ext_shader->initialize(&shader_options);

    // finalize starter render resources
    _ext_starter->finalize();

    app_data->textures = dc_app_texture_context_create(dc_app_xml_preprocessor_directory(app_data->config));

    //- connect application render contexts

    // create pixelstream and draw state
    app_data->pixelstreams = dc_app_pixelstream_context_create(app_data->textures);
    app_data->draw = dc_app_draw_context_create(
        dc_app_font_default(app_data->fonts),
        app_data->textures);
    app_data->renderer = dc_app_display_runtime_context_create(
        app_context,
        app_data->scene,
        app_data->fonts,
        app_data->textures,
        app_data->planets,
        app_data->pixelstreams,
        app_data->logic);

    dc_app_display_builder_set_textures(xml_ctx, app_data->textures);
    dc_app_display_builder_set_pixelstreams(xml_ctx, app_data->pixelstreams);
}

//~ logic api bridges

// variable addresses are stable only after registry sealing
static void *_get_variable(DcAppContext *app_ctx, const char *name) {
    _AppData *app_data = (_AppData *)app_ctx;
    if (!app_data) return NULL;

    // resolve the registered value
    DcAppVariableRegistryContext *lookup = dc_app_display_model_get_variable_registry(app_data->scene);
    DcAppVariableRegistryValueIndex value_index = dc_app_variable_registry_get_variable_value_index_by_name(lookup, name);
    if (value_index == DC_APP_VARIABLE_REGISTRY_VALUE_INDEX_UNDEFINED) return NULL;

    // expose the underlying storage
    DcAppValue *value = dc_app_variable_registry_get_value(lookup, value_index);
    return dc_app_value_get_addr(value);
}

static double _get_update_rate(_AppData *app_data) {

    if (!app_data) return 0.0;

    DcAppNode *window_node = dc_app_display_model_get_node(
        app_data->scene,
        dc_app_display_model_get_window(app_data->scene));
    if (!window_node || window_node->type != NODE_TYPE_WINDOW ||
        window_node->window.update_rate == DC_APP_VARIABLE_REGISTRY_VALUE_INDEX_UNDEFINED) {
        return 0.0;
    }

    DcAppValue *update_rate_value = dc_app_variable_registry_get_value(
        dc_app_display_model_get_variable_registry(app_data->scene),
        window_node->window.update_rate);
    return update_rate_value ? update_rate_value->value_double : 0.0;
}

static void _refresh_values(DcAppVariableRegistryContext *lookup) {
    for (int ii = DC_APP_VARIABLE_REGISTRY_FIRST_INDEX; ii < dc_app_variable_registry_get_variable_count(lookup); ii++) {
        DcAppVariableRegistryValueIndex value_index = dc_app_variable_registry_get_variable_value_index(lookup, ii);
        DcAppValue *value = dc_app_variable_registry_get_value(lookup, value_index);
        dc_app_value_refresh(value);
    }
}

//- texture api

static DcAppTextureId _texture_load_image(DcAppContext *app_context, const char *path, DcAppVec2 *out_size) {
    _AppData *app_data = (_AppData *)app_context;
    return dc_app_texture_load_image(app_data ? app_data->textures : NULL, path, out_size);
}

static bool _texture_get_size(DcAppContext *app_context, DcAppTextureId texture, DcAppVec2 *out_size) {
    _AppData *app_data = (_AppData *)app_context;
    return dc_app_texture_get_size(app_data ? app_data->textures : NULL, texture, out_size);
}

//- planet api

static DcAppPlanetHandle _planet_get_by_id(DcAppContext *app_context, const char *id) {
    _AppData *app_data = (_AppData *)app_context;
    return dc_app_planet_get_planet_by_id(app_data ? app_data->planets : NULL, id);
}

static DcAppPlanetHandle _planet_create(DcAppContext *app_context, DcAppPlanetCreateInfo info) {
    _AppData *app_data = (_AppData *)app_context;
    return dc_app_planet_create_planet(app_data ? app_data->planets : NULL, info);
}

static DcAppPlanetHandle _planet_create_with_id(DcAppContext *app_context, const char *id, DcAppPlanetCreateInfo info) {
    _AppData *app_data = (_AppData *)app_context;
    return dc_app_planet_create_planet_with_id(app_data ? app_data->planets : NULL, id, info);
}

static bool _planet_set_texture_geodetic(DcAppContext *app_context, DcAppPlanetHandle planet, const char *path, double lat, double lon, float meters_per_pixel) {
    _AppData *app_data = (_AppData *)app_context;
    return dc_app_planet_set_texture_geodetic(app_data ? app_data->planets : NULL, planet, path, lat, lon, meters_per_pixel);
}

static bool _planet_set_texture_cartesian(DcAppContext *app_context, DcAppPlanetHandle planet, const char *path, DcAppVec3d position, float meters_per_pixel) {
    _AppData *app_data = (_AppData *)app_context;
    return dc_app_planet_set_texture_cartesian(app_data ? app_data->planets : NULL, planet, path, position, meters_per_pixel);
}

static bool _planet_set_texture_projected(DcAppContext *app_context, DcAppPlanetHandle planet, const char *path, DcAppVec2d origin, float meters_per_pixel) {
    _AppData *app_data = (_AppData *)app_context;
    return dc_app_planet_set_texture_projected_slot(app_data ? app_data->planets : NULL, planet, 0, path, origin, meters_per_pixel);
}

static bool _planet_set_texture_geodetic_slot(DcAppContext *app_context, DcAppPlanetHandle planet, uint32_t slot, const char *path, double lat, double lon, float meters_per_pixel) {
    _AppData *app_data = (_AppData *)app_context;
    return dc_app_planet_set_texture_geodetic_slot(app_data ? app_data->planets : NULL, planet, slot, path, lat, lon, meters_per_pixel);
}

static bool _planet_set_texture_cartesian_slot(DcAppContext *app_context, DcAppPlanetHandle planet, uint32_t slot, const char *path, DcAppVec3d position, float meters_per_pixel) {
    _AppData *app_data = (_AppData *)app_context;
    return dc_app_planet_set_texture_cartesian_slot(app_data ? app_data->planets : NULL, planet, slot, path, position, meters_per_pixel);
}

static bool _planet_set_texture_projected_slot(DcAppContext *app_context, DcAppPlanetHandle planet, uint32_t slot, const char *path, DcAppVec2d origin, float meters_per_pixel) {
    _AppData *app_data = (_AppData *)app_context;
    return dc_app_planet_set_texture_projected_slot(app_data ? app_data->planets : NULL, planet, slot, path, origin, meters_per_pixel);
}

static DcAppPlanetViewHandle _planet_create_view_geodetic(DcAppContext *app_context, DcAppPlanetHandle planet, uint32_t width, uint32_t height) {
    _AppData *app_data = (_AppData *)app_context;
    return dc_app_planet_create_view_geodetic(app_data ? app_data->planets : NULL, planet, width, height);
}

static DcAppPlanetViewHandle _planet_create_view_cartesian(DcAppContext *app_context, DcAppPlanetHandle planet, uint32_t width, uint32_t height) {
    _AppData *app_data = (_AppData *)app_context;
    return dc_app_planet_create_view_cartesian(app_data ? app_data->planets : NULL, planet, width, height);
}

static DcAppPlanetGeojsonHandle _planet_load_geojson(DcAppContext *app_context, const char *path) {
    _AppData *app_data = (_AppData *)app_context;
    return dc_app_planet_load_geojson(app_data ? app_data->planets : NULL, path);
}

static DcAppPlanetBreadcrumbsHandle _planet_create_breadcrumbs(DcAppContext *app_context, DcAppPlanetCrs crs, uint32_t max_points, float point_spacing) {
    _AppData *app_data = (_AppData *)app_context;
    return dc_app_planet_create_breadcrumbs(app_data ? app_data->planets : NULL, crs, max_points, point_spacing);
}

//~ api loading

static void _load_apis(plApiRegistryI *api_registry) {
    _ext_memory = pl_get_api_latest(api_registry, plMemoryI);
    _ext_windows = pl_get_api_latest(api_registry, plWindowI);
    _ext_file = pl_get_api_latest(api_registry, plFileI);
    _ext_starter = pl_get_api_latest(api_registry, plStarterI);
    _ext_ioi = pl_get_api_latest(api_registry, plIOI);
    _ext_gfx = pl_get_api_latest(api_registry, plGraphicsI);
    _ext_gpu_allocators = pl_get_api_latest(api_registry, plGPUAllocatorsI);
    _ext_vfs = pl_get_api_latest(api_registry, plVfsI);
    _ext_shader = pl_get_api_latest(api_registry, plShaderI);
    _ext_screen_log = pl_get_api_latest(api_registry, plScreenLogI);
    _ext_dc_draw = pl_get_api_latest(api_registry, dcDrawI);
    _ext_dc_draw_backend = pl_get_api_latest(api_registry, dcDrawBackendI);
    dc_app_display_model_init(api_registry);
    dc_app_font_init(api_registry);
    dc_app_texture_init(api_registry);
    dc_app_pixelstream_init(api_registry);
    dc_app_planet_init(api_registry);
    dc_app_display_logic_init(api_registry);
    dc_app_data_link_init(api_registry);
    dc_app_draw_init(api_registry);
    dc_app_display_runtime_init(api_registry);
    dc_app_display_builder_init(api_registry);
}
