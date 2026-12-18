# dcapp

dcapp is a PilotLight application for XML-defined instrument panels,
simulation controls, terrain views, and other real-time displays. XML defines
the display tree; optional C logic handles procedural drawing, calculations,
state, and I/O.

<p>
  <a href="documentation/images/drawing.png"><img src="documentation/images/drawing.png" alt="dcapp primitives sample: shapes, line patterns and joins, spheres, images, text, and transparency" width="100%"></a>
</p>
<p>
  <a href="documentation/images/flight-display.png"><img src="documentation/images/flight-display.png" alt="dcapp flight display sample" width="100%"></a>
</p>

## Install

Pick your platform and follow it top to bottom.

<details>
<summary><b>Linux</b></summary>

**1. Install the tools and libraries**

Debian / Ubuntu:

```bash
sudo apt install build-essential git curl libxml2-dev libcurl4-openssl-dev \
    libgdal-dev libx11-dev libx11-xcb-dev libxkbcommon-x11-dev \
    libxcb-cursor-dev libxcb-xfixes0-dev libxcb-keysyms1-dev libxcursor-dev \
    libxrandr-dev libxinerama-dev libgl-dev libxi-dev
```

Fedora / RHEL:

```bash
sudo dnf install gcc gcc-c++ make git curl libX11-devel xcb-util-devel \
    libxkbcommon-x11-devel xcb-util-cursor-devel libxcb-devel \
    xcb-util-keysyms-devel libXcursor-devel libXrandr-devel libXinerama-devel \
    mesa-libGL-devel libXi-devel gdal-devel libcurl-devel libxml2-devel
```

**2. Build**

```bash
git clone --recursive -b dcapp-pl https://github.com/nasa/dcapp.git
cd dcapp
make
```

The first build downloads the Vulkan SDK if you don't already have a usable one.

**3. Run**

```bash
./bin/dcapp.sh
```

</details>

<details>
<summary><b>macOS</b></summary>

**1. Install the libraries**

Requires Xcode Command Line Tools and [Homebrew](https://brew.sh).

```bash
brew install libxml2 curl gdal
```

**2. Build**

```bash
git clone --recursive -b dcapp-pl https://github.com/nasa/dcapp.git
cd dcapp
make
```

The first build downloads the Vulkan SDK if you don't already have a usable one.

**3. Run**

```bash
./bin/dcapp.sh
```

</details>

<details>
<summary><b>Windows</b></summary>

**1. Install the tools**

In PowerShell (the first three commands update those tools if you already have
them; to keep your current versions, add `--no-upgrade`). If you already have
Visual Studio 2026, skip the last command and make sure the **Desktop
development with C++** workload is checked in Visual Studio Installer.

```powershell
winget install -e --id Git.Git
winget install -e --id ezwinports.make
winget install -e --id KhronosGroup.VulkanSDK
winget install -e --id Microsoft.VisualStudio.Community --override "--wait --passive --add Microsoft.VisualStudio.Workload.NativeDesktop --includeRecommended"
```

**2. Get the code and install the libraries**

Open a new PowerShell window so it picks up the new tools:

```powershell
git clone --recursive -b dcapp-pl https://github.com/nasa/dcapp.git
cd dcapp
& "C:\Program Files\Microsoft Visual Studio\18\Community\VC\vcpkg\vcpkg.exe" install
```

This builds libxml2, curl, and GDAL from source, so it is slow the first time.
Rerun it only when `vcpkg.json` changes.

**3. Build**

```powershell
make
```

**4. Run**

```powershell
bin\dcapp.bat
```

</details>

With no arguments, dcapp opens the welcome sample. Pass an XML path to open
another display. Three to start with:

```bash
./bin/dcapp.sh samples/primitives/primitives.xml  # every shape, image, and text option
./bin/dcapp.sh samples/procedural/procedural.xml  # the smallest C drawing example
./bin/dcapp.sh samples/pfd/pfd.xml                # a flight display drawn from C logic
```

See [Getting Started](documentation/getting-started.md) for build options, tools, and samples. The
[documentation index](documentation/index.md) links to the XML, logic,
integration, and project internals references.

## Credits

- Mike McFarlane, original creator
- Nathan Reagan, maintainer
- Jonathan Hoffstadt, maintainer and creator of PilotLight

## License

[NASA Open Source Agreement v1.3](LICENSE)
