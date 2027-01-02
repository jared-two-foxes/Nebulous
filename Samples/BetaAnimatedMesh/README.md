# BetaAnimatedMesh

A lit rocket, loaded from `rocket.gltf` and drawn as an indexed `Mesh` through a draw item list and `StreamCompiler`.
There is no scene graph. Animation arrives with later tickets; for now the model only turns.

## Model source and licence

`rocket.gltf` was made for this sample by `make_rocket.py` in this directory. It is original work of this repository,
contains no third-party geometry or images, and is covered by the same terms as the rest of the repository.

To change the model, edit the script and run `python3 make_rocket.py` here. What the loader accepts is described in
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
