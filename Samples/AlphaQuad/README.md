# AlphaQuad

A 2x2 checkerboard drawn over the whole window, using the Alpha layer only.

## Running

```
bazel run //Samples/AlphaQuad:alpha_quad                  # interactive: runs until the window is closed
bazel run //Samples/AlphaQuad:alpha_quad -- --frames 60   # presents 60 frames, then exits
```

`N` in `--frames N` is from 1 to 1000000. A successful run prints nothing. Warnings and errors go to the console
and the full log to `nebulous_debug.log`. On Windows the sample is a GUI program, so read its exit code rather than
its console output.

| Exit code | Meaning |
| -- | -- |
| 0 | All requested frames were presented, or the interactive window was closed |
| 1 | Platform, window, renderer or resource setup failed |
| 2 | Unrecognised arguments; a usage line is printed |
| 3 | The window was asked to close before `N` frames were presented |

The frame loop stops after `N` frames. It does not time out a driver call that hangs, so a script that needs a time
limit should set its own (for example `timeout 60`).

## Checks

| Command | What it uses | Checks |
| -- | -- | -- |
| `bazel test //tests:alphaquad_tests` | Source files only | Sample layout, shaders and build rules |
| `bazel test //tests:alphaquad_behavioral_tests` | Mock renderer and platform | Six-vertex draw, arguments, exit codes, exact frame count, early quit, teardown |
| `bazel test //tests:alphaquad_gl_tests` (Linux) | Real OpenGL renderer | Pixels of the checkerboard, texture orientation, nearest sampling, frame loop, teardown |

The mocked tests draw nothing. Only `alphaquad_gl_tests` and running the sample exercise OpenGL. The GL test is
tagged `manual`, so `bazel test //...` leaves it out.

On a headless Linux host:

```
xvfb-run -a -s "-screen 0 1024x768x24" bazel test --test_env=DISPLAY --test_env=XAUTHORITY \
  --test_output=all //tests:alphaquad_gl_tests
```

Expected output is the `GL renderer:` line followed by `[  PASSED  ] 3 tests.`

CI runs the two mocked suites on Windows and Linux, and the GL test and a 60-frame run on Linux.

## Dependencies

- Bazel 7 or later.
- Linux: GCC 14 (`CC=gcc-14 CXX=g++-14`), `libsdl2-dev`, `libgl-dev`; for headless runs also `xvfb`, `xauth` and
  `libgl1-mesa-dri`.
- Windows: MSVC and an OpenGL 3 capable driver.

## Recorded pixel check

`alphaquad_gl_tests` passed on Ubuntu 24.04 under Xvfb with Mesa 25.2 software rendering. It has not been run on a
hardware GPU or on Windows.

Vulkan coverage is tracked separately in BOT-100 and BOT-101.
