# Bench results

Numbers from `bench/run-all.sh` with default settings: 5 runs per scene, 2,000 frames per run
(31,600 for `08-planet`), first 100 frames dropped, vsync off. Numbers from different machines
are not comparable; each machine gets its own section.

How each cell is reduced from the 5 runs:

- **p50**, **p99**: the median of the five per-run values, in ms of total frame time.
- **max**: the worst single frame in any of the five runs, in ms.
- **load**, **RAM**, **VRAM**, **host gfx**: the median of the five runs.
  - load: entry to the app's load function (legacy: entry to `main`) until the first frame starts, in ms.
  - RAM: peak resident memory of the process, in MB.
  - VRAM, host gfx: the most device and host-visible graphics memory PilotLight had allocated,
    in MB. Legacy has no counter for these.

A difference smaller than the run-to-run spread of a scene (about 1 to 2% of p50 here) is noise.

## Machine: Ryzen 7 7700X, RX 6650 XT, Fedora 44

AMD Ryzen 7 7700X 8-Core, AMD Radeon RX 6650 XT, Mesa 26.2.8 (RADV for Vulkan, radeonsi for
OpenGL), Fedora Linux 44, kernel 7.3.6-200.fc44, governor `performance`, release builds.

### Versions

| Label       | Branch              | Commit    | PilotLight | What it is                                        | Run              |
|-------------|---------------------|-----------|------------|---------------------------------------------------|------------------|
| legacy      | `bench-legacy`      | `cfa5fc2` | none       | `nasa/master` (OpenGL) plus the bench mode        | 2026-12-17 14:01 |
| pre-strings | `bench-pre-strings` | `cf84a14` | `11b626c8` | `91c1226` plus the bench harness                  | 2026-12-17 13:48 |
| baseline    | `dcapp-pl`          | `5d68e85` | `8a8955bd` | after the PilotLight bump and string change (#274) | 2026-12-17 13:35 |

pre-strings and baseline differ by two changes, the PilotLight bump and the string change, so a
difference between them cannot be assigned to either one alone.

Legacy runs only the three scenes that exist in its XML dialect. Its bench mode forces a redraw
on every pass and removes the 20 Hz throttle, which is not how legacy runs normally.

### Frame time (ms)

| Scene              | legacy p50 | legacy p99 | legacy max | pre-strings p50 | pre-strings p99 | pre-strings max | baseline p50 | baseline p99 | baseline max |
|--------------------|-----------:|-----------:|-----------:|----------------:|----------------:|----------------:|-------------:|-------------:|-------------:|
| 01-empty           |      0.056 |      0.156 |      0.564 |           0.087 |           0.119 |           0.159 |        0.089 |        0.122 |        0.628 |
| 02-widgets-static  |      6.542 |      6.760 |      9.128 |           8.693 |           8.767 |           9.377 |        8.626 |        8.694 |        9.366 |
| 03-widgets-live    |          - |          - |          - |           8.906 |           9.115 |          10.259 |        8.908 |        9.057 |        9.946 |
| 04-widgets-logic   |          - |          - |          - |           8.544 |           8.614 |           9.092 |        8.572 |        8.658 |        9.772 |
| 05-triangles-xml   |      5.449 |      5.638 |      7.152 |          13.768 |          14.065 |          16.326 |       13.757 |       13.939 |       15.427 |
| 06-triangles-logic |          - |          - |          - |          12.514 |          12.750 |          13.856 |       12.498 |       12.837 |       14.986 |
| 07-full-mix        |          - |          - |          - |          12.011 |          12.210 |          13.341 |       11.998 |       12.159 |       14.892 |
| 08-planet          |          - |          - |          - |           0.836 |           1.152 |          10.867 |        0.835 |        1.161 |       10.790 |

### Load time and memory

| Scene              | legacy load | legacy RAM | pre-strings load | pre-strings RAM | baseline load | baseline RAM | VRAM  | host gfx |
|--------------------|------------:|-----------:|-----------------:|----------------:|--------------:|-------------:|------:|---------:|
| 01-empty           |        65.7 |       72.5 |            136.3 |            99.3 |         137.3 |         98.9 | 394.8 |    512.1 |
| 02-widgets-static  |       202.9 |       88.3 |            173.8 |           131.2 |         171.4 |        119.8 | 394.8 |    516.9 |
| 03-widgets-live    |           - |          - |            181.1 |           138.1 |         179.7 |        123.9 | 394.8 |    520.3 |
| 04-widgets-logic   |           - |          - |            138.2 |           110.2 |         142.0 |        110.1 | 394.8 |    522.6 |
| 05-triangles-xml   |       517.8 |      105.8 |            218.0 |           159.5 |         218.2 |        136.2 | 394.8 |    513.4 |
| 06-triangles-logic |           - |          - |            138.7 |           101.9 |         139.3 |        101.8 | 394.8 |    513.4 |
| 07-full-mix        |           - |          - |            176.2 |           134.4 |         176.5 |        122.0 | 394.8 |    524.6 |
| 08-planet          |           - |          - |            217.3 |           102.5 |         215.3 |        102.2 | 522.8 |   1024.5 |

VRAM and host gfx are the same in pre-strings and baseline for every scene, so they are shown once.

### Changes

One entry per change measured against the baseline above, newest last.

Before and after are p50 frame time in ms, reduced from 5 runs as above.

| Date       | Commit    | Change                                                  | Scene              | Before |  After |
|------------|-----------|---------------------------------------------------------|--------------------|-------:|-------:|
| 2026-12-17 | `f6df6c1` | reused point buffers instead of allocating per primitive | 02-widgets-static  |  8.626 |  2.606 |
|            |           |                                                         | 03-widgets-live    |  8.908 |  2.808 |
|            |           |                                                         | 04-widgets-logic   |  8.572 |  2.521 |
|            |           |                                                         | 05-triangles-xml   | 13.757 |  1.665 |
|            |           |                                                         | 06-triangles-logic | 12.498 |  0.534 |
|            |           |                                                         | 07-full-mix        | 11.998 |  3.694 |

`01-empty` and `08-planet` did not change (0.087 and 0.832 ms after). Load time, peak RAM and
VRAM did not change in any scene. Heap allocations per frame went from about 5,000 (widget
scenes), 10,000 (triangle scenes) and 7,500 (full mix) to about 12, the same as the empty scene.
