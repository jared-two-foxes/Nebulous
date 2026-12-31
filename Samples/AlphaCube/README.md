# AlphaCube

Two indexed cubes drawn with Alpha only: no scene graph, mesh loader or Beta. The vertices and indices are generated in
code. Transforms are written through typed parameter blocks whose keys and program bindings are prepared once.

## Run

```
bazel run //Samples/AlphaCube:alpha_cube                  # interactive: arrow keys rotate
bazel run //Samples/AlphaCube:alpha_cube -- --frames 60   # fixed timestep, then exit
```

In the bounded mode frame `i` (from 0) is turned `1.5 * i` degrees about the vertical axis, whatever the frame rate.
The keys are ignored.

| Exit code | Meaning |
| --- | --- |
| 0 | Finished, or the window was closed in interactive mode |
| 1 | Setup failed |
| 2 | Bad arguments |
| 3 | The window was closed before the requested frames |

## Visual checklist

The small cube is drawn first and the large, dimmed cube second.

- [ ] Frame 0: a bright red square in the middle, inside a larger dim red square, on black.
- [ ] Frame 30: two faces of each cube, magenta on the left and red on the right.
- [ ] Frame 60: a bright magenta square inside a dim magenta square.
- [ ] The small cube is never covered by the large one.
- [ ] Turning a full circle shows red, magenta, cyan and green. Tilting up and down shows blue and yellow. No face
      disappears or shows its inside.

## Checks

| Target | What it checks | Needs GL |
| --- | --- | --- |
| `//tests:alphacube_tests` | Geometry, winding, arguments, angles, transforms and stream packets | No |
| `//tests:alphacube_gl_tests` | Face colours, frames 0, 30 and 60, depth test on and off, bounded run | Yes (Linux) |

On a headless Linux host:

```
xvfb-run -a -s "-screen 0 1024x768x24" bazel test --test_env=DISPLAY --test_env=XAUTHORITY //tests:alphacube_gl_tests
```

Linux CI runs both targets and the bounded mode on Mesa's software renderer. Windows CI builds the sample and runs the
headless tests only: no check has executed on Windows GL.
