# dcapp build (GNU make, Linux / macOS / Windows)
#
#   make                                   build everything (release)
#   make release | debug | profile | asan  build everything in that configuration
#                                          (asan: AddressSanitizer + UBSan, linux only)
#   make dcapp | genheader | validate | chunkgen | snapshot | samples | bench
#                                          build one part; combine with a configuration,
#                                          e.g. make profile dcapp
#   make genheader XML=<display.xml> [ARGS="..."]   also generate that display's header
#   make validate  XML=<display.xml> [ARGS="..."]   also validate that display
#   make CFLAGS="-O2 -g"                   replace the optimization/debug flags
#   make clean                             remove all build outputs
#
# On Windows, make sets up the Visual Studio (cl.exe) environment itself.

#-----------------------------------------------------------------------------
# windows: if cl.exe isn't set up yet, rerun this make inside vcvarsall.bat
#-----------------------------------------------------------------------------

ifeq ($(OS),Windows_NT)
ifndef VSCMD_VER
    RERUN_IN_VS := 1
endif
endif

ifdef RERUN_IN_VS

SHELL := cmd.exe
VS_PATH := $(shell "${ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe" -latest -property installationPath)
GOALS := $(or $(MAKECMDGOALS),all)

.PHONY: $(GOALS) rerun-in-vs
$(GOALS): rerun-in-vs

rerun-in-vs:
	$(if $(VS_PATH),,$(error Visual Studio not found; install it or run from an x64 Native Tools Command Prompt))
	call "$(VS_PATH)\VC\Auxiliary\Build\vcvarsall.bat" amd64 >nul && $(MAKE) $(MAKECMDGOALS)

else

# the configuration comes from a release / debug / profile / asan goal, else CONFIG= (CI passes it)
CONFIGS := release debug profile asan
GOAL_CONFIG := $(filter $(CONFIGS),$(MAKECMDGOALS))
ifneq ($(word 2,$(GOAL_CONFIG)),)
    $(error pick one configuration, not: $(GOAL_CONFIG))
endif
ifneq ($(GOAL_CONFIG),)
    override CONFIG := $(GOAL_CONFIG)
endif
CONFIG ?= release
ifeq ($(filter $(CONFIG),$(CONFIGS)),)
    $(error unknown configuration '$(CONFIG)', use one of: $(CONFIGS))
endif

# pilotlight only has debug and release; profile and asan use its release build
PL_CONFIG := $(if $(filter debug,$(CONFIG)),debug,release)

OUT := pilotlight/out
OBJ := build/$(CONFIG)

#-----------------------------------------------------------------------------
# platform settings
#-----------------------------------------------------------------------------

ifeq ($(OS),Windows_NT)
    PLATFORM := win32
else ifeq ($(shell uname -s),Darwin)
    PLATFORM := macos
else
    PLATFORM := linux
endif

ifeq ($(CONFIG)-$(filter linux,$(PLATFORM)),asan-)
    $(error the asan configuration is only set up for linux)
endif

INCLUDES := -Isrc -Iextensions -Ishaders -Ipilotlight/src -Ipilotlight/libs \
            -Ipilotlight/extensions -Ipilotlight/shaders

ifeq ($(PLATFORM),win32)
    SHELL := cmd.exe
    O     := obj
    EXE   := .exe
    LIB_PREFIX :=
    DLL   := .dll
    SAMPLE_LIB := logic.dll

    VCPKG := vcpkg_installed/x64-windows
    INCLUDES += -I$(VCPKG)/include -I$(VCPKG)/include/libxml2
    BASE_CFLAGS := -nologo -Zc:preprocessor -std:c11 -W4 -WX -wd4201 -wd4100 -wd4996 -wd4505 -wd4189 -wd5105 -wd4115
    # -Z7 keeps debug info in each .obj, since parallel cl.exe calls can't share one .pdb
    ifeq ($(CONFIG),debug)
        CFLAGS ?= -Od -MDd -Z7
    else ifeq ($(CONFIG),profile)
        # release optimization plus symbols and frame pointers, for profilers
        CFLAGS ?= -O2 -MD -DNDEBUG -Z7 -Oy-
    else
        CFLAGS ?= -O2 -MD -DNDEBUG
    endif
    LDFLAGS   := -incremental:no -noimplib -noexp -LIBPATH:$(VCPKG)/lib
    ifneq ($(filter debug profile,$(CONFIG)),)
        LDFLAGS += -DEBUG
    endif
    XML_LIBS  := libxml2.lib
    CURL_LIBS := libcurl.lib
    GDAL_LIBS := gdal.lib

    # $(call ...) helpers, since cmd.exe has no mkdir -p / rm -rf and wants backslashes
    win      = $(subst /,\,$(1))
    # parallel jobs can both find the directory missing; the one that loses the race gets
    # "already exists" from mkdir, which is not a failure (ver resets the exit code)
    MKDIR    = if not exist "$(call win,$(1))" (mkdir "$(call win,$(1))" 2>nul || ver >nul)
    RM       = del /Q $(call win,$(1))
    RMDIR    = if exist "$(call win,$(1))" rmdir /S /Q "$(call win,$(1))"

    COMPILE  = cl $(BASE_CFLAGS) $(CFLAGS) $(INCLUDES) -c $< -Fo"$@"
    LINK_DLL = cl -nologo $(filter %.$(O),$^) -LD -Fe"$@" -link $(LDFLAGS) $(LIBS)
    LINK_EXE = cl -nologo $(filter %.$(O),$^) -Fe"$@" -link $(LDFLAGS) $(LIBS)
    PL_BUILD = cd pilotlight\src && build_win32.bat -c $(PL_CONFIG)
    PL_BUILD_SCRIPT := pilotlight/src/build_win32.bat
else
    O     := o
    EXE   :=
    LIB_PREFIX := lib
    BASE_CFLAGS := -std=gnu11 -fPIC -MMD -MP -Werror=shadow -Werror=format -Werror=format-security
    ifeq ($(CONFIG),debug)
        CFLAGS ?= -g -O0
    else ifeq ($(CONFIG),profile)
        # release optimization plus symbols and frame pointers, for perf and heaptrack
        CFLAGS ?= -O2 -DNDEBUG -g -fno-omit-frame-pointer
    else ifeq ($(CONFIG),asan)
        # asserts stay on; -O1 keeps it fast enough to run displays. ubsan's added null checks
        # make gcc's format-overflow check misfire (null format string), so it's off here
        CFLAGS ?= -O1 -g -fno-omit-frame-pointer -fsanitize=address,undefined -Wno-format-overflow
    else
        CFLAGS ?= -O2 -DNDEBUG
    endif
    XML_LIBS  := -lxml2
    CURL_LIBS := -lcurl
    GDAL_LIBS := -lgdal

    win   = $(1)
    MKDIR = mkdir -p $(1)
    RM    = rm -f $(1)
    RMDIR = rm -rf $(1)

    COMPILE  = $(CC) $(BASE_CFLAGS) $(CFLAGS) $(INCLUDES) -c $< -o $@
    LINK_DLL = $(CC) -shared $(filter %.$(O),$^) $(LDFLAGS) $(LIBS) -o $@
    LINK_EXE = $(CC) $(filter %.$(O),$^) $(LDFLAGS) $(LIBS) -o $@
endif

ifeq ($(PLATFORM),linux)
    CC  := gcc
    DLL := .so
    SAMPLE_LIB := liblogic.so
    BASE_CFLAGS += -Werror=format-truncation -Werror=format-overflow
    INCLUDES += -I/usr/include/libxml2 -I/usr/include/gdal
    LDFLAGS := -ldl -lm
    ifeq ($(CONFIG),asan)
        LDFLAGS += -fsanitize=address,undefined
        # genheader runs during the build, and a leak report would fail it
        export ASAN_OPTIONS ?= detect_leaks=0
    endif
    PL_BUILD = cd pilotlight/src && VULKAN_SDK=$(VULKAN_SDK) bash build_linux.sh -c $(PL_CONFIG)
    PL_BUILD_SCRIPT := pilotlight/src/build_linux.sh scripts/vulkandeps.txt
endif

ifeq ($(PLATFORM),macos)
    CC  := clang
    DLL := .dylib
    SAMPLE_LIB := liblogic.dylib
    BREW := $(shell brew --prefix)
    BASE_CFLAGS += -fmodules -ObjC
    INCLUDES += -I$(BREW)/opt/libxml2/include/libxml2 -I$(BREW)/opt/gdal/include
    LDFLAGS := -L$(BREW)/lib -Wl,-rpath,$(BREW)/lib -Wl,-rpath,/usr/local/lib \
               -framework Metal -framework MetalKit -framework Cocoa -framework IOKit \
               -framework CoreVideo -framework QuartzCore
    PL_BUILD = cd pilotlight/src && VULKAN_SDK=$(VULKAN_SDK) bash build_macos.sh -c $(PL_CONFIG)
    PL_BUILD_SCRIPT := pilotlight/src/build_macos.sh scripts/vulkandeps.txt
endif

ifneq ($(filter-out clean help,$(or $(MAKECMDGOALS),all)),)
ifeq ($(PLATFORM),win32)
# windows: use the LunarG Vulkan SDK the user installed
define VULKAN_SDK_MISSING
the Vulkan SDK wasn't found (VULKAN_SDK isn't set).
    Install it from https://vulkan.lunarg.com/sdk/home, then open a new terminal
    so VULKAN_SDK is set, and rerun make
endef
ifeq ($(strip $(VULKAN_SDK)),)
    $(error $(VULKAN_SDK_MISSING))
endif
else
# linux / macos: $VULKAN_SDK if usable, else ~/.local/share/dcapp/vulkandeps/<pinned version>, else download it
VULKAN_SDK := $(shell bash scripts/get-vulkan.sh)
ifeq ($(VULKAN_SDK),)
    $(error no usable Vulkan SDK, see the get-vulkan messages above)
endif
endif
endif

#-----------------------------------------------------------------------------
# pilotlight: run its own build script only when one of its files changed
#-----------------------------------------------------------------------------

# recursive wildcard: $(call rwildcard,dirs,patterns)
rwildcard = $(foreach d,$(wildcard $(addsuffix /*,$(1))),$(call rwildcard,$(d),$(2)) $(filter $(subst *,%,$(2)),$(d)))

PL_SOURCES := $(call rwildcard,pilotlight/src pilotlight/extensions pilotlight/libs,*.c *.h *.cpp *.m *.inc)
PL_STAMP   := $(OUT)/.pilotlight-$(CONFIG).stamp

# pilotlight/out holds one config at a time, so building this config throws
# away the other config's stamp; switching back then rebuilds pilotlight
OTHER_PL_STAMPS := $(filter-out $(PL_STAMP),$(wildcard $(OUT)/.pilotlight-*.stamp))

$(PL_STAMP): $(PL_SOURCES) $(PL_BUILD_SCRIPT)
	$(if $(OTHER_PL_STAMPS),$(call RM,$(OTHER_PL_STAMPS)))
	$(PL_BUILD)
	echo built> $(call win,$@)

#-----------------------------------------------------------------------------
# dcapp
#-----------------------------------------------------------------------------

DCAPP_SOURCES := \
    src/app/data_link.c src/app/display_builder.c src/app/display_logic.c \
    src/app/display_model.c src/app/display_runtime.c src/app/draw.c src/app/font.c \
    src/app/pixelstream.c src/app/planet.c src/app/texture.c src/app/value.c \
    src/app/variable_registry.c src/app/xml_element.c src/app/xml_preprocessor.c \
    src/edge.c src/geo.c src/geojson.c src/sock.c src/trick.c \
    src/pixelstream/mjpeg.c src/pixelstream/shmem.c \
    src/utils/env.c src/utils/file.c src/utils/library.c src/utils/log.c \
    src/utils/math.c src/utils/string.c src/utils/time.c \
    apps/dcapp.c

GENHEADER_SOURCES := \
    src/app/xml_preprocessor.c src/app/xml_element.c src/app/variable_registry.c \
    src/app/value.c src/utils/env.c src/utils/file.c src/utils/log.c src/utils/math.c \
    src/utils/string.c apps/dcapp_genheader.c

VALIDATE_SOURCES := \
    src/app/xml_preprocessor.c src/app/xml_element.c src/utils/env.c src/utils/file.c \
    src/utils/log.c src/utils/math.c src/utils/string.c apps/dcapp_validate.c

CHUNKGEN_SOURCES := apps/dcapp_planet_chunkgen.c src/utils/file.c src/utils/log.c

SNAPSHOT_SOURCES := \
    apps/dcapp_planet_snapshot.c src/geo.c src/utils/file.c src/utils/log.c \
    src/utils/math.c src/utils/string.c

# source list -> object list, e.g. src/app/draw.c -> build/release/src/app/draw.o
objs = $(patsubst %.c,$(OBJ)/%.$(O),$(1))

DC_DRAW_EXT         := $(OUT)/$(LIB_PREFIX)dc_draw_ext$(DLL)
DC_DRAW_BACKEND_EXT := $(OUT)/$(LIB_PREFIX)dc_draw_backend_ext$(DLL)
PLANET_PROC_EXT     := $(OUT)/$(LIB_PREFIX)pl_planet_processor_ext$(DLL)
PLANET_EXT          := $(OUT)/$(LIB_PREFIX)pl_planet_ext$(DLL)
DCAPP               := $(OUT)/$(LIB_PREFIX)dcapp$(DLL)
GENHEADER           := $(OUT)/dcapp-genheader$(EXE)
VALIDATE            := $(OUT)/dcapp-validate$(EXE)
CHUNKGEN            := $(OUT)/$(LIB_PREFIX)dcapp-planet-chunkgen$(DLL)
SNAPSHOT            := $(OUT)/$(LIB_PREFIX)dcapp-planet-snapshot$(DLL)

APPS := $(DC_DRAW_EXT) $(DC_DRAW_BACKEND_EXT) $(PLANET_PROC_EXT) $(PLANET_EXT) \
        $(DCAPP) $(GENHEADER) $(VALIDATE) $(CHUNKGEN) $(SNAPSHOT)

$(DC_DRAW_EXT):         $(call objs,extensions/dc_draw_ext.c)
$(DC_DRAW_BACKEND_EXT): $(call objs,extensions/dc_draw_backend_ext.c)
$(PLANET_PROC_EXT):     $(call objs,extensions/pl_planet_processor_ext.c)
$(PLANET_EXT):          $(call objs,extensions/pl_planet_ext.c)
$(DCAPP):               $(call objs,$(DCAPP_SOURCES))
$(GENHEADER):           $(call objs,$(GENHEADER_SOURCES))
$(VALIDATE):            $(call objs,$(VALIDATE_SOURCES))
$(CHUNKGEN):            $(call objs,$(CHUNKGEN_SOURCES))
$(SNAPSHOT):            $(call objs,$(SNAPSHOT_SOURCES))

$(DCAPP):     LIBS = $(XML_LIBS) $(CURL_LIBS)
$(GENHEADER): LIBS = $(XML_LIBS)
$(VALIDATE):  LIBS = $(XML_LIBS)
$(CHUNKGEN):  LIBS = $(GDAL_LIBS)

# relink everything after pilotlight rebuilds (including a CONFIG switch)
$(APPS): $(PL_STAMP)

$(filter %$(DLL),$(APPS)):
	$(LINK_DLL)

$(GENHEADER) $(VALIDATE):
	$(LINK_EXE)

$(OBJ)/%.$(O): %.c
	@$(call MKDIR,$(@D))
	$(COMPILE)

ifeq ($(PLATFORM),win32)
# cl.exe has no -MMD, so every object depends on every dcapp header
$(call objs,$(sort $(DCAPP_SOURCES) $(GENHEADER_SOURCES) $(VALIDATE_SOURCES) $(CHUNKGEN_SOURCES) $(SNAPSHOT_SOURCES) \
    extensions/dc_draw_ext.c extensions/dc_draw_backend_ext.c extensions/pl_planet_processor_ext.c extensions/pl_planet_ext.c)): \
    $(call rwildcard,src extensions apps shaders,*.h) $(PL_STAMP)

# the exes and dlls need the vcpkg dlls next to them
VCPKG_STAMP := $(OUT)/.vcpkg-dlls.stamp
$(VCPKG_STAMP): $(wildcard $(VCPKG)/bin/*.dll) $(PL_STAMP)
	xcopy /Y /I /Q "$(call win,$(VCPKG))\bin\*.dll" "$(call win,$(OUT))\"
	echo copied> $(call win,$@)
$(APPS): $(VCPKG_STAMP)
else
# header dependencies written by -MMD
-include $(wildcard $(OBJ)/*/*.d $(OBJ)/*/*/*.d)
endif

#-----------------------------------------------------------------------------
# samples: generate each logic header from its xml, then build its logic library
#-----------------------------------------------------------------------------

SAMPLES := api-test pfd planet procedural ripple-grid starfield
SAMPLE_LIBS := $(foreach s,$(SAMPLES),samples/$(s)/logic/$(SAMPLE_LIB))

samples/api-test/logic/$(SAMPLE_LIB):    samples/api-test/api-test.xml
samples/pfd/logic/$(SAMPLE_LIB):         samples/pfd/pfd.xml
samples/planet/logic/$(SAMPLE_LIB):      samples/planet/planet.xml
samples/procedural/logic/$(SAMPLE_LIB):  samples/procedural/procedural.xml
samples/ripple-grid/logic/$(SAMPLE_LIB): samples/ripple-grid/ripple-grid.xml
samples/starfield/logic/$(SAMPLE_LIB):   samples/starfield/starfield.xml

# the pfd's logic.c includes one file per instrument, so rebuild when any of them change
samples/pfd/logic/$(SAMPLE_LIB): $(filter-out %/dcapp.h,$(wildcard samples/pfd/logic/*.c samples/pfd/logic/*.h))

ifeq ($(PLATFORM),win32)
samples/%/logic/$(SAMPLE_LIB): samples/%/logic/logic.c $(GENHEADER)
	$(call win,$(GENHEADER)) samples/$*/$*.xml
	cl $(BASE_CFLAGS) $(CFLAGS) $< -Fe"$@" -Fo"$(@D)/" -LD -link $(LDFLAGS) \
	    -EXPORT:display_pre_init -EXPORT:display_init -EXPORT:display_draw -EXPORT:display_close
else
samples/%/logic/$(SAMPLE_LIB): samples/%/logic/logic.c $(GENHEADER)
	$(GENHEADER) samples/$*/$*.xml
	$(CC) -shared -std=gnu11 -fPIC $(CFLAGS) $< $(LDFLAGS) -o $@
endif

#-----------------------------------------------------------------------------
# bench: the same for each benchmark scene that has logic
#-----------------------------------------------------------------------------

BENCH_LIBS := $(patsubst %/logic.c,%/$(SAMPLE_LIB),$(wildcard bench/scenes/*/logic/logic.c))

ifeq ($(PLATFORM),win32)
bench/scenes/%/logic/$(SAMPLE_LIB): bench/scenes/%/logic/logic.c bench/scenes/%/scene.xml $(GENHEADER)
	$(call win,$(GENHEADER)) bench/scenes/$*/scene.xml
	cl $(BASE_CFLAGS) $(CFLAGS) $< -Fe"$@" -Fo"$(@D)/" -LD -link $(LDFLAGS) \
	    -EXPORT:display_pre_init -EXPORT:display_init -EXPORT:display_draw -EXPORT:display_close
else
bench/scenes/%/logic/$(SAMPLE_LIB): bench/scenes/%/logic/logic.c bench/scenes/%/scene.xml $(GENHEADER)
	$(GENHEADER) bench/scenes/$*/scene.xml
	$(CC) -shared -std=gnu11 -fPIC $(CFLAGS) $< $(LDFLAGS) -o $@
endif

#-----------------------------------------------------------------------------
# top level targets
#-----------------------------------------------------------------------------

.DEFAULT_GOAL := all
.PHONY: all build clean help $(CONFIGS) dcapp genheader validate chunkgen snapshot samples bench

all build: $(APPS) $(SAMPLE_LIBS) $(BENCH_LIBS)

# the configuration was picked above; build the other goals named with it, or everything
$(CONFIGS): $(if $(filter-out $(CONFIGS),$(MAKECMDGOALS)),,all)

# one part each, with the extensions it loads at runtime
dcapp:    $(DCAPP) $(DC_DRAW_EXT) $(DC_DRAW_BACKEND_EXT) $(PLANET_PROC_EXT) $(PLANET_EXT)
chunkgen: $(CHUNKGEN) $(PLANET_PROC_EXT)
snapshot: $(SNAPSHOT) $(DC_DRAW_EXT) $(DC_DRAW_BACKEND_EXT) $(PLANET_PROC_EXT) $(PLANET_EXT)
samples:  $(SAMPLE_LIBS)
bench:    $(BENCH_LIBS)

# logic libraries live next to their xml, not in build/<configuration>, so rebuild them
# when the configuration changes (an asan logic library can't load into a release dcapp)
$(SAMPLE_LIBS) $(BENCH_LIBS): $(PL_STAMP)

# genheader and validate build their tool; with XML= they build everything and then run it
# (see documentation/logic.md, submodule make targets)
genheader: $(if $(XML),all,$(GENHEADER))
validate:  $(if $(XML),all,$(VALIDATE))

clean:
	$(call RMDIR,build)
	$(call RMDIR,pilotlight/out)
	$(call RMDIR,pilotlight/out-temp)
	$(call RMDIR,pilotlight/shader-temp)
	$(call RMDIR,pilotlight/cache)
	$(if $(wildcard samples/*/logic/$(SAMPLE_LIB) samples/*/logic/dcapp.h),$(call RM,$(wildcard samples/*/logic/$(SAMPLE_LIB) samples/*/logic/dcapp.h)))
	$(if $(wildcard bench/scenes/*/logic/$(SAMPLE_LIB) bench/scenes/*/logic/dcapp.h),$(call RM,$(wildcard bench/scenes/*/logic/$(SAMPLE_LIB) bench/scenes/*/logic/dcapp.h)))

ifeq ($(PLATFORM),win32)
genheader:
	$(if $(XML),bin\dcapp-genheader.bat "$(abspath $(XML))" $(ARGS))

validate:
	$(if $(XML),bin\dcapp-validate.bat "$(abspath $(XML))" $(ARGS))
else
genheader:
	$(if $(XML),./bin/dcapp-genheader.sh "$(abspath $(XML))" $(ARGS))

validate:
	$(if $(XML),./bin/dcapp-validate.sh "$(abspath $(XML))" $(ARGS))
endif

help:
	@echo "make                                       build everything (release)"
	@echo "make release|debug|profile|asan            build everything in that configuration"
	@echo "make dcapp|genheader|validate|chunkgen|snapshot|samples|bench"
	@echo "                                           build one part, e.g. make profile dcapp"
	@echo "make genheader XML=<file> [ARGS=...]       also generate a display's logic header"
	@echo "make validate  XML=<file> [ARGS=...]       also validate a display"
	@echo "make CFLAGS=...                            replace the optimization/debug flags"
	@echo "make clean                                 remove build outputs"

endif # RERUN_IN_VS
