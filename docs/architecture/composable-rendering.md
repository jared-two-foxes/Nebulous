# Composable rendering in Nebulous

**Status** — Design direction for review. The implementation baseline is [PR #25](https://github.com/jared-two-foxes/Nebulous/pull/25) at `6b736f2`. Proposed types and performance targets below are provisional.

## What an application should be able to choose

Alpha exposes rendering commands and GPU resources. Beta should make common work easier while letting applications choose their own scene representation, rendering features and data layout. Use the render queue as the primary Beta path. Keep direct Alpha command recording available.

| Application | Components it should need | What it should be able to omit |
| --- | --- | --- |
| Record a procedural draw directly | Alpha resources, render stream and render system | All of Beta |
| Draw a textured quad | Geometry, material, parameter values, queue and compiler | Mesh asset, graph, camera object and provider callbacks |
| Render an application-owned entity list | Application visibility logic and the same submission path | Engine scene objects and nodes |
| Mix a scene with particles | Scene traversal and particle submission into one queue | A scene object for each particle |
| Update a spatial hierarchy for audio or simulation | Nodes and transform propagation | Renderer, materials and queue |

These are design tests. Today the scene graph accepts a render system and exposes rendering operations. Queue submission already works without a graph. Full independence in the other direction remains a goal.

An unused feature should require no setup, per-instance storage or frame processing. Check header and build dependencies separately from runtime costs. A single Beta library can hide dependencies even when a sample runs without constructing a component.

## How a frame works today

1. [SceneGraph::Submit](../../Source/Nebulae/Beta/Scene/SceneGraph.cpp) appends visible objects and registered sources. [SceneObject](../../Source/Nebulae/Beta/Scene/SceneObject.cpp) expands each material into passes and runs slot providers for drawable items. [ParticleGroup](../../Source/Nebulae/Beta/Particle/ParticleGroup.cpp) writes items directly after sorting particles within the group.
2. [RenderQueue](../../Source/Nebulae/Beta/RenderQueue/RenderQueue.h) stores [DrawItem](../../Source/Nebulae/Beta/RenderQueue/DrawItem.h) values. Each captures a geometry description, optional world matrix and uniform payloads. The queue can outlive the submitting scene object. The pass, declaration, layout, buffers and textures are borrowed and must remain valid through their use.
3. [StreamCompiler](../../Source/Nebulae/Beta/RenderQueue/StreamCompiler.cpp) stable-sorts by layer and transparency. Equal keys retain insertion order. It reads the camera and pass at compilation, resolves names against the pass schema and emits complete state for each draw. Item values override world and camera defaults.
4. Alpha executes the ordered [RenderStream](../../Source/Nebulae/Alpha/RenderStream/RenderStream.h). State commands affect subsequent draws. Reordering work belongs in the queue before encoding.

The queue can mix producers because compilation no longer follows pointers into a scene graph. The stream can also come from an Alpha-only application. Keep these two boundaries explicit.

## Proposed submission boundary

A producer should supply lightweight [Geometry](../../Source/Nebulae/Beta/Scene/Geometry.h), a material, a layer and any instance data. A quad needs a vertex declaration, buffers, topology and counts. A mesh asset may supply several such descriptions. Loading, bounds, skeletons and submeshes are optional asset concerns.

| Stage | Responsibility |
| --- | --- |
| Producer | Choose geometry, material and layer. Supply transforms and values when needed. Keep sprite and particle state local. |
| Queue | Capture submissions, preserve insertion order and own transient snapshots. Permit multiple independent producers. |
| Preparation and compilation | Expand passes, resolve compatible layouts, derive sort keys, order draws, validate bindings and encode commands. |
| Alpha backend | Execute commands without knowledge of materials, nodes or sprites. |

Use `RenderItem` as a working name for a submission. Keep `DrawItem` as the candidate internal representation of one prepared pass. A two-pass material should require one submission. Preserve pass dependencies and transparent ordering when sorting. Measure whether a separate array of prepared items is worthwhile before adding one.

**First correctness case.** [SpriteDrawable](../../Source/Nebulae/Beta/Scene/SpriteDrawable.cpp) selects a layout using pass zero. Subsequent passes reuse that layout, although [Alpha's layout lookup](../../Source/Nebulae/Alpha/RenderSystem/RenderSystem.cpp) compares both declaration and vertex shader. Exercise a two-pass sprite with different vertex shaders. Resolve or cache the layout for each compatible pair and verify both geometry packets. Keep layout creation out of the steady-state draw loop.

A scene adapter could traverse nodes and submit values. A camera helper could supply view and projection parameters. The queue should require neither. Keep convenience entry points such as `SceneGraph::Render` during migration.

## Parameter blocks under investigation

A provider computes values. A block stores them. Separate these responsibilities so applications can supply existing data directly and still use procedural callbacks where useful.

Current hotspot candidates include callback dispatch, [UniformBinder](../../Source/Nebulae/Alpha/Shaders/UniformBinder.h) payload vectors and the compiler's temporary map and payload copies. Particles already bypass provider callbacks yet still rebuild four vector bindings and a sampler per particle per pass. This gives us a way to isolate storage costs. No profile has established which cost dominates.

Prototype three operations independently.

1. **Prepare a layout.** Resolve names into typed identifiers, sizes, alignment and offsets. Validate type, array length and layout identity. Keep texture references distinct from numeric bytes.
2. **Update a block.** Allocate storage during preparation. Write changed values in place using identifiers. A block is CPU-side data and does not imply a GPU uniform buffer.
3. **Bind to a pass.** Map a layout to the reflected shader schema. Reuse mappings while the layout and shader remain compatible. Invalidate them when either changes. Preserve existing handling of absent or incompatible bindings and test diagnostics separately.

### Example lifetime for a particle group

Before submission, the group updates its texture, UV bounds, size and offset. The queue captures those values once and returns a frame-local handle. Each particle submits the same quad and handle with its own transform. A later change to the group must leave earlier draws unchanged. Capture a new snapshot for subsequent submissions. Clearing the queue invalidates handles and permits storage reuse. Referenced textures still need to survive execution.

View, material and instance blocks are useful conventions. Allow zero or more blocks and define precedence explicitly. A candidate rule is that the last compatible binding wins, preserving item overrides. Test sampler collisions and type mismatches before adopting the rule.

### Decisions to make after prototyping

- Does an Alpha-only caller benefit from block storage and binding? Place the smallest reusable pieces in Alpha only if that use case holds. Keep direct stream writes available.
- Can providers become optional adapters that populate blocks? Check invocation timing, pass-dependent values, wrapped sprite callbacks and animation playback before retiring any API.
- Which snapshots should be copied, shared or versioned? Compare allocation cost, retained memory and mutation safety. Include the cost of validating stale handles.
- Which relationships need separate build targets? Audit public includes and link dependencies alongside the scene, camera and particle examples.

## Verification and rollout

The [feature sample plan](../roadmap/samples-developer-experience.md) defines the first Alpha checks, dependencies and measurement criteria.

Start with the existing path. Record the revision, compiler, build mode, hardware and workload. Warm up resource caches, reserve queue capacity and measure at least 100 steady-state frames. Report median and tail times for submission and compilation separately, allocations and bytes, peak transient memory, packet counts and stream size. Keep backend execution separate.

| Workload | Question |
| --- | --- |
| 1,000 sprites sharing a material, then unique UVs | How much data can be reused without changing output? |
| 10,000 particles sharing a texture | What does repeated binding cost with no callback dispatch? |
| Identical values supplied directly and through callbacks | What overhead comes from providers alone? |
| Two passes with distinct vertex shaders | Are layout selection and per-pass bindings correct? |
| One quad with optional facilities disabled | What fixed costs remain for the smallest Beta client? |

Compare one change at a time against the same workload. Target zero heap allocations and name lookups for prepared parameter updates, and zero allocations for submission within reserved item and byte capacity. Track capacity growth separately. Treat these as targets until measured.

Run `bazel test //tests:alpha_tests //tests:beta_tests --test_output=errors`. Extend [compiler tests](../../tests/Beta/beta_test_streamcompiler.cpp) for snapshot mutation, queue reuse, mixed producers, sort stability and scope precedence. Compare emitted values and rendered results, including transparent draws and animation across textures. Keep the existing path available until the replacement passes correctness checks and shows a measured benefit.

Introduce the submission API alongside existing producers, migrate one quad and one particle group, then assess scene integration. Defer batching, instancing and redundant state elimination to separate experiments. Follow the [rendering roadmap](../roadmap/rendering-sprite-overlay.md) and the [backend verification gates](vulkan-baseline.md).
