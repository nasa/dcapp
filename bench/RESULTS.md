# Bench results

Each row in the tables below is one measured version of dcapp; each column is one bench scene.
To record a new measurement, add a row to **Versions** and one row to each results table.

## How the numbers are produced

`bench/run-all.sh` with default settings: 5 runs per scene, 2,000 frames per run (31,600 for
`08-planet`), first 100 frames dropped, vsync off, release build.

| Value        | Unit | How it is reduced from the 5 runs                                              |
|--------------|------|--------------------------------------------------------------------------------|
| p50, p99     | ms   | median of the five per-run percentiles of total frame time                     |
| max          | ms   | worst single frame in any of the five runs                                     |
| load         | ms   | median; entry to the app's load function (legacy: `main`) to first frame start |
| RAM          | MB   | median; peak resident memory of the process                                    |
| VRAM         | MB   | median; most device memory PilotLight had allocated (not available in legacy)  |

A p50 difference smaller than about 2% is inside the run-to-run spread and counts as noise.
Numbers from different machines are not comparable; each machine gets its own section.

## Scenes

| No. | Scene              | What it draws                                                      |
|-----|--------------------|--------------------------------------------------------------------|
| 01  | 01-empty           | an empty window                                                    |
| 02  | 02-widgets-static  | 1,000 cells of rectangle, ellipse, text, line, polygon; fixed values |
| 03  | 03-widgets-live    | the same grid from XML, values driven by a logic library           |
| 04  | 04-widgets-logic   | the same grid drawn entirely from a logic library                  |
| 05  | 05-triangles-xml   | 10,000 filled triangles from XML                                   |
| 06  | 06-triangles-logic | 10,000 filled triangles drawn from a logic library                 |
| 07  | 07-full-mix        | the live grid plus arcs, images, stencils, rotation and blinking   |
| 08  | 08-planet          | a planet view with a moving camera                                 |

Legacy can only run 01, 02 and 05, the scenes that exist in its XML dialect.

## Machine: Ryzen 7 7700X, RX 6650 XT, Fedora 44

AMD Ryzen 7 7700X 8-Core, AMD Radeon RX 6650 XT, Mesa 26.2.8 (RADV for Vulkan, radeonsi for
OpenGL), Fedora Linux 44, kernel 7.3.6-200.fc44, governor `performance`.

### Versions

Oldest first. `baseline` is the first measured version of the PilotLight dcapp; each version
after it is a change on top of the row above it.

| Version       | Branch              | Commit    | Measured   | What it is                                                |
|---------------|---------------------|-----------|------------|-----------------------------------------------------------|
| legacy        | `bench-legacy`      | `44b9b0d` | 2026-12-17 | `nasa/master` (OpenGL) plus a bench mode                  |
| baseline      | `bench-pre-strings` | `976963b` | 2026-12-17 | `914fcb8` plus the bench harness; PilotLight `11b626c8`   |
| strings       | `dcapp-pl`          | `a6e0967` | 2026-12-17 | adds the string change (#274) and PilotLight `8a8955bd`   |
| point-buffers | `dcapp-pl`          | `b781f86` | 2026-12-17 | reuses point buffers instead of allocating per primitive  |

Notes:

- **legacy**: its bench mode forces a redraw on every pass and removes the 20 Hz throttle, which
  is not how legacy runs normally.
- **strings**: two changes at once on top of baseline (string change and PilotLight bump), so a
  difference from baseline cannot be assigned to either one alone.
- **point-buffers**: heap allocations per frame went from about 5,000 (02 to 04), 10,000 (05, 06)
  and 7,500 (07) to about 12, the same as the empty scene.

### Frame time, p50 (ms)

| Version       |    01 |    02 |    03 |    04 |     05 |     06 |     07 |    08 |
|---------------|------:|------:|------:|------:|-------:|-------:|-------:|------:|
| legacy        | 0.056 | 6.542 |     - |     - |  5.449 |      - |      - |     - |
| baseline      | 0.087 | 8.693 | 8.906 | 8.544 | 13.768 | 12.514 | 12.011 | 0.836 |
| strings       | 0.089 | 8.626 | 8.908 | 8.572 | 13.757 | 12.498 | 11.998 | 0.835 |
| point-buffers | 0.087 | 2.606 | 2.808 | 2.521 |  1.665 |  0.534 |  3.694 | 0.832 |

### Frame time, p99 (ms)

| Version       |    01 |    02 |    03 |    04 |     05 |     06 |     07 |    08 |
|---------------|------:|------:|------:|------:|-------:|-------:|-------:|------:|
| legacy        | 0.156 | 6.760 |     - |     - |  5.638 |      - |      - |     - |
| baseline      | 0.119 | 8.767 | 9.115 | 8.614 | 14.065 | 12.750 | 12.210 | 1.152 |
| strings       | 0.122 | 8.694 | 9.057 | 8.658 | 13.939 | 12.837 | 12.159 | 1.161 |
| point-buffers | 0.120 | 2.686 | 2.876 | 2.593 |  1.709 |  0.578 |  3.829 | 1.143 |

### Frame time, max (ms)

| Version       |    01 |    02 |     03 |    04 |     05 |     06 |     07 |     08 |
|---------------|------:|------:|-------:|------:|-------:|-------:|-------:|-------:|
| legacy        | 0.564 | 9.128 |      - |     - |  7.152 |      - |      - |      - |
| baseline      | 0.159 | 9.377 | 10.259 | 9.092 | 16.326 | 13.856 | 13.341 | 10.867 |
| strings       | 0.628 | 9.366 |  9.946 | 9.772 | 15.427 | 14.986 | 14.892 | 10.790 |
| point-buffers | 0.246 | 3.032 |  3.486 | 3.092 |  2.192 |  0.955 |  4.637 | 10.643 |

### Load time (ms)

| Version       |    01 |    02 |    03 |    04 |    05 |    06 |    07 |    08 |
|---------------|------:|------:|------:|------:|------:|------:|------:|------:|
| legacy        |  65.7 | 202.9 |     - |     - | 517.8 |     - |     - |     - |
| baseline      | 136.3 | 173.8 | 181.1 | 138.2 | 218.0 | 138.7 | 176.2 | 217.3 |
| strings       | 137.3 | 171.4 | 179.7 | 142.0 | 218.2 | 139.3 | 176.5 | 215.3 |
| point-buffers | 139.2 | 174.4 | 183.5 | 138.2 | 223.1 | 138.7 | 178.1 | 219.9 |

### Peak RAM (MB)

| Version       |    01 |    02 |    03 |    04 |    05 |    06 |    07 |    08 |
|---------------|------:|------:|------:|------:|------:|------:|------:|------:|
| legacy        |  72.5 |  88.3 |     - |     - | 105.8 |     - |     - |     - |
| baseline      |  99.3 | 131.2 | 138.1 | 110.2 | 159.5 | 101.9 | 134.4 | 102.5 |
| strings       |  98.9 | 119.8 | 123.9 | 110.1 | 136.2 | 101.8 | 122.0 | 102.2 |
| point-buffers |  99.1 | 119.8 | 123.8 | 110.0 | 136.1 | 101.9 | 122.1 | 102.3 |

### Peak VRAM (MB)

| Version       |    01 |    02 |    03 |    04 |    05 |    06 |    07 |    08 |
|---------------|------:|------:|------:|------:|------:|------:|------:|------:|
| baseline      | 394.8 | 394.8 | 394.8 | 394.8 | 394.8 | 394.8 | 394.8 | 522.8 |
| strings       | 394.8 | 394.8 | 394.8 | 394.8 | 394.8 | 394.8 | 394.8 | 522.8 |
| point-buffers | 394.8 | 394.8 | 394.8 | 394.8 | 394.8 | 394.8 | 394.8 | 522.8 |
