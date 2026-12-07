# Getting Started

A dcapp display is an XML file. Loading one runs the following pipeline:

1. read the file and command-line constant overrides;
2. apply constants and expand includes, defaults, styles, and static
   conditionals;
3. validate the preprocessed XML;
4. build the runtime display tree;
5. load the optional C logic library;
6. open the windows and begin drawing.

Runtime variables use `@NAME`. Parse-time constants use `#Name`.

```xml
<DCAPP>
    <Constant Name="PanelWidth">900</Constant>
    <Variable Type="#_variable_double_" InitialValue="0">COUNTER</Variable>

    <Window Title="Example" Width="#PanelWidth" Height="600">
        <Panel VirtualWidth="#PanelWidth" VirtualHeight="600">
            <Set Variable="COUNTER" Operator="#_set_add_">1</Set>
            <Text X="20" Y="560">counter: @COUNTER(%.0f)</Text>
        </Panel>
    </Window>
</DCAPP>
```

The [documentation index](index.md) links to the full XML and logic references.

## Requirements

All platforms need Git.

On Linux and macOS, `make` gets the Vulkan SDK pieces it needs by itself: it
uses `VULKAN_SDK` if that points at a Vulkan 1.4 SDK, otherwise it downloads
the version pinned in `scripts/vulkandeps.txt` into
`~/.local/share/dcapp/vulkandeps/` the first time you build.
`scripts/clean-vulkandeps.sh` removes that download. Without internet access,
see `scripts/get-vulkan.sh` for installing it from a copied archive. On
Windows, install the [Vulkan SDK](https://vulkan.lunarg.com/sdk/home).

To run the bundled build or tools by hand with the same SDK, run
`source scripts/env.sh`. The `bin/` launchers already do this.

On Debian or Ubuntu, install a compiler and the libxml2, curl, GDAL, and
X11/XCB development packages:

```bash
sudo apt install build-essential git curl \
    libxml2-dev libcurl4-openssl-dev libgdal-dev \
    libx11-dev libx11-xcb-dev libxkbcommon-x11-dev libxcb-cursor-dev \
    libxcb-xfixes0-dev libxcb-keysyms1-dev libxcursor-dev libxrandr-dev \
    libxinerama-dev libgl-dev libxi-dev
```

On Fedora or RHEL, install the following:

```bash
sudo dnf install gcc gcc-c++ make git curl \
    libX11-devel xcb-util-devel libxkbcommon-x11-devel \
    xcb-util-cursor-devel libxcb-devel xcb-util-keysyms-devel libXcursor-devel \
    libXrandr-devel libXinerama-devel mesa-libGL-devel libXi-devel gdal-devel \
    libcurl-devel libxml2-devel
```

On macOS, install the Xcode Command Line Tools and the Homebrew dependencies:

```bash
xcode-select --install
brew install libxml2 curl gdal
```

On Windows, install Git, GNU make, the Vulkan SDK, and Visual Studio 2026 with
the C++ workload:

```bat
winget install -e --id Git.Git
winget install -e --id ezwinports.make
winget install -e --id KhronosGroup.VulkanSDK
winget install -e --id Microsoft.VisualStudio.Community --override "--wait --passive --add Microsoft.VisualStudio.Workload.NativeDesktop --includeRecommended"
```

libxml2, curl, and GDAL come from vcpkg, which is included with Visual Studio.
After cloning, run this in PowerShell from the repo root. Rerun it when
`vcpkg.json` changes:

```powershell
& "C:\Program Files\Microsoft Visual Studio\18\Community\VC\vcpkg\vcpkg.exe" install
```

Adjust the path if you have a different Visual Studio edition.

## Build

```bash
git clone --recursive https://github.com/nasa/dcapp.git
cd dcapp
make
```

For an existing clone without submodules:

```bash
git submodule update --init --recursive
```

The default configuration is `release`. Make only rebuilds what changed:
editing one source file recompiles that file and relinks, and PilotLight is
only rebuilt when one of its own files changes.

```bash
make -j8                  # parallel build
make debug                # debug build
make profile              # release build with symbols and frame pointers, for profilers
make asan                 # AddressSanitizer + UBSan build (linux); bin/ launchers preload
                          #   the sanitizer runtime themselves
make dcapp                # build one part: dcapp, genheader, validate, chunkgen,
                          #   snapshot, samples or bench
make profile dcapp        # one part in a configuration
make CFLAGS="-O2 -g"      # replace the optimization/debug flags
make clean                # remove all build outputs
make help                 # list the targets
```

Each configuration keeps its object files in its own `build/<configuration>/`
folder, but all of them link into `pilotlight/out/`, so the last one built is
the one that runs.

On Windows, `make` finds Visual Studio with `vswhere` and sets up the `cl.exe`
environment itself, so `make` works from any command prompt.

Build output goes to `pilotlight/out/`. User-facing wrappers are in `bin/`.

## Tools

| Tool | Purpose |
|------|---------|
| `./bin/dcapp.sh` / `bin\dcapp.bat` | Run a display. With no XML path, opens `samples/welcome/welcome.xml`. |
| `./bin/dcapp-validate.sh` / `bin\dcapp-validate.bat` | Preprocess and validate XML. |
| `./bin/dcapp-genheader.sh` / `bin\dcapp-genheader.bat` | Generate `logic/dcapp.h` for displays with C logic. |
| `./bin/dcapp-planet-chunkgen.sh` / `bin\dcapp-planet-chunkgen.bat` | Convert DEM data into planet terrain chunks. |
| `./bin/dcapp-planet-snapshot.sh` / `bin\dcapp-planet-snapshot.bat` | Render a planet PNG from chunk data without XML. |

## Run a display

With no arguments, dcapp opens the welcome sample:

```bash
./bin/dcapp.sh
```

Pass an XML path to open another display:

```bash
./bin/dcapp.sh samples/primitives/primitives.xml
```

Parse-time constant overrides follow the path:

```bash
./bin/dcapp.sh samples/static-if/static-if.xml DEBUG_MODE=0 PRODUCTION_MODE=1
```

Windows uses the same argument order:

```bat
bin\dcapp.bat
bin\dcapp.bat samples\primitives\primitives.xml
```

## Validate XML

```bash
./bin/dcapp-validate.sh samples/includes/includes.xml
```

Use `--preprocessed` to inspect the XML after constants, styles, includes, and
static conditionals have been resolved:

```bash
./bin/dcapp-validate.sh samples/includes/includes.xml --preprocessed cache/includes.preprocessed.xml
```

## Displays with C logic

These displays need a generated `logic/dcapp.h`:

```bash
./bin/dcapp-genheader.sh samples/starfield/starfield.xml
```

The build scripts generate headers automatically for bundled samples. The
[logic reference](logic.md) covers callbacks and the procedural drawing API.

## Samples

- `samples/primitives` covers the basic drawing elements.
- `samples/layout` covers coordinate spaces, alignment, and pivots.
- `samples/includes` covers reusable XML, defaults, and named styles.
- `samples/buttons` covers button behavior and pointer events; `samples/welcome`
  includes a working slider.
- `samples/procedural` is the smallest C drawing example; `samples/starfield`
  and `samples/ripple-grid` build on it.
- `samples/trick`, `samples/pixelstream-mjpeg`, and `samples/planet` cover the
  larger integrations.

See [Samples](samples.md) for the complete list. `samples/api-test` is a manual
integration test for generated logic headers and callbacks.
