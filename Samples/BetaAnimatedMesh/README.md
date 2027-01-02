# BetaAnimatedMesh

A skinned wooden posing doll waving, loaded from `character.gltf`, beside a turning rocket from `rocket.gltf`. The character is
posed by an `AnimationPlayer` and skinned on the GPU by `skinned_vs.glsl`; the rocket is a static mesh. Both are drawn
through a draw item list and `StreamCompiler`, with no scene graph.

## Model sources and licence

`character.gltf` and `rocket.gltf` were made for this sample by `make_character.py` and `make_rocket.py` in this
directory. They are original work of this repository, contain no third-party geometry or images, and are covered by the
same terms as the rest of the repository.

To change a model, edit its script and run it with `python3` here. What the loader accepts is described in
[`Source/Nebulae/Beta/Mesh/README.md`](../../Source/Nebulae/Beta/Mesh/README.md).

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
