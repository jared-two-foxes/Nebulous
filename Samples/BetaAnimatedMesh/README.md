# BetaAnimatedMesh

A lit torus, built in code, drawn as an indexed `Mesh` through a draw item list and `StreamCompiler`. There is no scene
graph. Loading a model and animating it arrive with later tickets; for now the torus only turns.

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
