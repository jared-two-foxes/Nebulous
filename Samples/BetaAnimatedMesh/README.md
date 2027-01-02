# BetaAnimatedMesh

Loading, playing and skinning a character with the Beta library. Two wooden posing dolls share one mesh, skeleton and set
of clips: one starts waving and the other marching, and each is played on its own. A rocket turns beside them as a static
model. The top of the window shows each doll's state, speed, clip, time and queue.

## Controls

| Key | Acts on the selected doll |
| --- | --- |
| `1` | Queue the wave |
| `2` | Queue the march |
| `N` | Skip to the next clip in the queue |
| `R` | Repeat the clip playing, or stop repeating it |
| `Backspace` | Remove the last clip in the queue |
| `C` | Empty the queue, holding the pose |
| `Space` | Pause or resume |
| `Up` or `+` / `Down` or `-` | Speed up or slow down, from 0.25 to 3 times |

`Tab` selects the other doll. Its status is shown in yellow.

Each doll starts with its clip repeating, so a clip queued behind it waits until you press `N`, or `R` to let the
repeating one finish.

## Run

```
bazel run //Samples/BetaAnimatedMesh:beta_animated_mesh                  # until the window is closed
bazel run //Samples/BetaAnimatedMesh:beta_animated_mesh -- --frames 60   # fixed timestep, then exit
```

| Exit code | Meaning |
| --- | --- |
| 0 | Finished, or the window was closed in interactive mode |
| 1 | Setup failed |
| 2 | Bad arguments |
| 3 | The window was closed before the requested frames were drawn |

## Reading the code

| To see | Look in |
| --- | --- |
| Loading a glTF model and filling a mesh | `FillMesh` and `InitScene` in `mesh_scene.cpp` |
| Drawing two poses from one mesh | `BuildSceneStream` in `mesh_scene.cpp` |
| Queueing, skipping, repeating, pausing and speed | `Controls::Apply` in `controls.cpp` |
| Skinning on the GPU | `skinned_vs.glsl` |

## Supported models

The sample loads a subset of glTF 2.0: triangle lists with 16-bit indices, base colour materials with PNG textures, and
skins of up to 60 joints with linear or step animation. Cubic spline interpolation, animation of unskinned nodes, and
blending between clips are not supported. The full list of what is read and refused is in
[`Source/Nebulae/Beta/Mesh/README.md`](../../Source/Nebulae/Beta/Mesh/README.md).

## Asset sources and licences

`character.gltf` and `rocket.gltf` were made for this sample by `make_character.py` and `make_rocket.py` in this
directory. They are original work of this repository, contain no third-party geometry or images, and are covered by the
same terms as the rest of the repository. To change a model, edit its script and run it with `python3` here.

`fonts/LiberationMono-Regular.ttf` is Liberation Mono, by Red Hat and Google, under the SIL Open Font License 1.1 in
[`fonts/LICENSE`](fonts/LICENSE).
