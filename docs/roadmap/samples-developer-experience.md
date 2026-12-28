# Feature samples as acceptance tests

**Current work** — [Alpha rendering feature samples](https://linear.app/twofoxes/project/nebulous-alpha-rendering-feature-samples-faa6e3d258e84978) starts at the direct Alpha path. The [composable rendering design](../architecture/composable-rendering.md) explains the longer-term direction. Only the first increment below has been promoted to Linear.

## How to specify a feature

Start with the smallest application a developer would write to exercise one useful capability. Review its public API and dependencies before implementing engine changes. Keep the sample runnable after delivery as documentation and regression coverage. A single sample can exercise several classes. Internal algorithms still need focused unit tests.

Write the following into each sample README and acceptance criteria.

| Question | Evidence |
| --- | --- |
| What can the user do? | Build and run commands, assets, controls, expected output and failure behaviour |
| What does adoption cost? | Required Bazel targets, optional facilities omitted and any setup or storage paid for when disabled |
| How can the feature regress? | A bounded test with meaningful assertions, a failure exit code and a clean shutdown |
| What actually ran? | Distinguish CPU tests, mocked backend calls, real renderer execution and visual inspection |
| Which costs matter? | A repeatable workload and measurements when there is a performance question |

Keep interactive mode useful by default. For automation use a fixed frame count, fixed timestep for motion and a seed where randomness matters. Exercise the same production setup and draw path. Test early quit and failed initialization. Verify packet values and ordering without requiring a display. Use a supported graphics host for pixel checks or a documented visual checklist. A successful build alone establishes no rendering behaviour.

Keep samples readable and separately buildable. Share platform bootstrap only where it leaves dependencies and resource ownership visible. Check the dependency graph as well as includes. A direct Alpha sample can use Common and a runtime renderer plugin without linking Beta.

## First increment — Alpha

Baseline at [be3cc4b](https://github.com/jared-two-foxes/Nebulous/commit/be3cc4b). [BasicRig](../../Samples/BasicRig/main.cpp) already clears a window. [AlphaQuad](../../Samples/AlphaQuad/quad_resources.cpp) builds a textured six-vertex stream and renders until quit. Its [source checks](../../tests/AlphaQuad_test.cpp) and [behavioural tests](../../tests/AlphaQuadBehavioral_test.cpp) provide an existing starting point. The [Application cube](../../Samples/Application/ExampleScreen.cpp) imports Beta, so it cannot establish Alpha independence.

| Work | Acceptance evidence | Depends on |
| --- | --- | --- |
| [BOT-188](https://linear.app/twofoxes/issue/BOT-188) Uniform and packet sizes | Check count times element size and the aligned header plus payload before narrowing. A rejected write leaves earlier and subsequent packets readable. | Existing Alpha tests |
| [BOT-189](https://linear.app/twofoxes/issue/BOT-189) AlphaQuad | Extend the existing checkerboard with a bounded run, exact frame count, orientation, sampler and shutdown checks. Preserve interactive use. | Can start alongside BOT-188 |
| [BOT-193](https://linear.app/twofoxes/issue/BOT-193) Typed parameter blocks | Declare keys once, record Alpha packets, share particle defaults and retain direct rendering. | Start immediately alongside packet safety |
| [BOT-190](https://linear.app/twofoxes/issue/BOT-190) Matrix arrays | Exercise two distinguishable matrices through reflection, binding, stream encoding and GL dispatch. Check names, counts, transpose convention and invalid inputs. | BOT-188 |
| [BOT-191](https://linear.app/twofoxes/issue/BOT-191) AlphaCube | Use typed parameter keys for transform updates. A procedural indexed cube exercises changing transforms, depth and winding at fixed frames. Keep the Application sample working. | BOT-189, BOT-190 and BOT-193 |
| [BOT-192](https://linear.app/twofoxes/issue/BOT-192) Measurement | Compare direct, binder and block paths with equivalent output. Record usability and performance findings to guide refinements. | BOT-191 |

Run the existing baseline from the repository root.

```sh
bazel test //tests:alpha_tests //tests:alphaquad_tests //tests:alphaquad_behavioral_tests --test_output=errors
bazel run //Samples/AlphaQuad:alpha_quad
```

The second command needs a graphics session. AlphaCube and finite-frame controls are planned. Document their actual invocation when implemented. Keep the desktop OpenGL path working. Vulkan bring-up and platform-specific verification remain in BOT-99 through BOT-103.

**Exit criteria.** Both samples build on supported Windows and Linux configurations, bounded checks pass, real graphics coverage and limitations are recorded, and the measurement report identifies follow-up improvements. Report CPU preparation, encoding and submission separately with allocation counts, bytes and packet counts. Record the environment and compare equivalent output over at least 100 warmed-up frames. Avoid machine-dependent timing gates. This baseline cannot establish the cost of Beta callbacks or queue compilation.

## Later candidates

Promote the next capability only after checking current code and identifying the acceptance gap.

- **BetaRenderQueue and materials** — Submit geometry directly without a graph, camera object or mesh asset. Compare equivalent Alpha output. Measure provider invocation separately from binding, copying and compilation.
- **BetaParticles** — Run simulation independently, then submit shared quad and group parameters. Check two views before compilation, ordering across groups and allocation behaviour under load.
- **BetaAnimatedMesh** — Select clips, edit a playback queue, repeat, skip and pause. Validate sampled poses without graphics, then skin indexed submeshes using a shared matrix palette. Keep playback and rendering queues independent.
- **Scene hierarchy, text and overlays** — Demonstrate optional composition, including transforms without a renderer and text without a full GUI.

Reuse the existing samples where possible. The former SA-451 migration window has closed. The teaching and coverage goals from SA-494 through SA-499 remain useful. Add further examples such as dynamic geometry or render targets only when they demonstrate a distinct capability.
