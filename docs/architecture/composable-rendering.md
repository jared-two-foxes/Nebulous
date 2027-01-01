# Composable rendering in Nebulous

**Status** — The queue baseline is [PR #25](https://github.com/jared-two-foxes/Nebulous/pull/25). Alpha parameter blocks and particle defaults are implemented. Higher-level submission types and performance targets remain proposals.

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

1. [SceneGraph::Submit](../../Source/Nebulae/Beta/Scene/SceneGraph.cpp) appends visible objects and registered sources. [SceneObject](../../Source/Nebulae/Beta/Scene/SceneObject.cpp) expands each material into passes and runs slot providers for drawable items. [ParticleGroup](../../Source/Nebulae/Beta/Particle/ParticleGroup.cpp) writes items directly after sorting particles within the group. All draws in one group submission share an appearance block.
2. [RenderQueue](../../Source/Nebulae/Beta/RenderQueue/RenderQueue.h) stores [DrawItem](../../Source/Nebulae/Beta/RenderQueue/DrawItem.h) values. Each captures a geometry description, optional world matrix and uniform payloads. The queue can outlive the submitting scene object. The pass, declaration, layout, buffers and textures are borrowed and must remain valid through their use.
3. [StreamCompiler](../../Source/Nebulae/Beta/RenderQueue/StreamCompiler.cpp) stable-sorts by layer and transparency. Equal keys retain insertion order. It reads the camera and pass at compilation, resolves names against the pass schema and emits complete state for each draw. Item values override world and camera defaults.
4. Alpha executes the ordered [RenderStream](../../Source/Nebulae/Alpha/RenderStream/RenderStream.h). State commands affect subsequent draws. Reordering work belongs in the queue before encoding.

The queue can mix producers because compilation no longer follows pointers into a scene graph. The stream can also come from an Alpha-only application. Keep these two boundaries explicit.

Screen-space drawing takes the same route. `OverlayRenderer` submits one stream for each quad, so quads reach the
backend in call order. `SpriteBatch` keeps runs of vertices in draw order. A quad joins an earlier run with the same
texture only if it overlaps nothing added since, so overlapping quads stack in call order. `Draw` uploads each run and
submits one stream for it; nothing is submitted before then.
Neither writes a render state packet: `WidgetRenderer` still sets blending, depth testing and clipping itself. Both
bind each pass once during `Init`, because the OpenGL backend links a program only when it is first bound and its
uniforms cannot be reflected before that.

The matrices from `Matrix4::MakeOrthoMatrix` multiply column vectors, so screen-space vertex shaders must write
`projection * vertex`. The complex quad shader, which draws bevels and borders, still writes the other order and also
ignores the corner uniforms, so borders do not appear on the OpenGL backend.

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

## Parameter blocks as a public Alpha interface

Declare inputs once and update them through typed keys. An application can use the same values with multiple programs without writing a callback, owning a scene object or learning the packet format. This interface is available independently of the benchmark results. [ParameterBlock.h](../../Source/Nebulae/Alpha/Shaders/ParameterBlock.h) defines the Alpha API.

### Prepare once

The example assumes a reflected `UniformDefinitionMap schema` for the linked program. A shader with a different set of locations can use its own bindings with the same layout. Keys, blocks and bindings come back as `std::optional`.

```cpp
ParameterLayout layout;
auto world = layout.Add<Matrix4>( "world" );
auto tint = layout.Add<Vector4>( "tint" );
auto diffuse = layout.Add<Texture*>( "diffuseTexture" );
auto values = ParameterBlock::Create( layout );
auto program = ParameterBindings::Create( layout, schema );
if ( !world || !tint || !diffuse || !values || !program )
  return false;
values->Set( *diffuse, texture );
```

### Update and record

```cpp
values->Set( *world, transform );
values->Set( *tint, colour );
program->Write( *values, stream );
```

Select the matching program before writing and issue the draw afterwards. Direct stream recording stays available. For a matrix array declare `auto bones = layout.Add<Matrix4>( "bones", 48 )` before creating the block and call `values->SetArray( *bones, matrices )` with exactly 48 matrices. The layout owns the count. A shorter or longer write returns `false` and preserves the previous value. Check the device's uniform limits separately.

- The first block or binding freezes the layout. Copies share its identity. Adding to a frozen or moved-from layout returns no key, and a moved-from layout yields no block or bindings. A key from an unrelated layout is rejected even if the name matches. Prepare on one thread before sharing.
- Each block copies the layout’s initial bytes. Numeric entries start at zero and resource references start at null. Every entry participates, so use a smaller layout to override only selected parameters.
- Texture references share the same storage as numeric values. Only single 2D samplers are supported. Set each texture before drawing and keep it alive through execution. GL skips a null reference and can leave a previous texture bound.
- Bindings assign consecutive texture units in sampler declaration order, starting at zero. Alpha callers can reserve earlier units with `ParameterBindings::Create( layout, schema, firstTextureUnit )`. Beta starts at zero.
- Alpha and Beta try the exact reflected name first, then the alternate spelling `bones` or `bones[0]`. Declaring both names in a layout is an error.
- Alpha checks names, types, locations and array capacities during binding preparation. Rebuild bindings after relinking. Writing snapshots numeric bytes into the stream.
- Parameter blocks do not throw. Operations that yield a value return `std::optional`: `ParameterLayout::Add`, `ParameterBlock::Create`, `ParameterBindings::Create` and `ReadTexture`. `Set`, `SetArray` and `Write` have no value to return and report success as `bool`. A moved-from block rejects writes.
- Beta accepts a shared default block through `item.parameters = values->Snapshot()`. Capture once, then reuse the same snapshot for related items. Only `ParameterSnapshot` handles can be queued. An lvalue snapshot copies the values, while `std::move(*values).Snapshot()` transfers storage. Later edits cannot change that snapshot. Only compatible entries in the current pass participate. Camera, world and explicit per-draw values take precedence in that order. An array override must cover at least the number of elements already supplied by a lower scope and fit the reflected capacity. A shorter override is ignored in full, so the complete default is uploaded even after a different preceding draw.
- The particle path builds one block per nonempty group submission, with size, offset, UV bounds and texture. Each draw keeps its own world matrix. The compiler still resolves names per draw and emits full packets. Sharing saves repeated construction at submission. The effect on total frame time is unmeasured.

### Size limits and rejection

A packet header stores the packet size in 16 bits, so one packet holds at most `RenderStream::MaxPacketBytes` (65532) bytes, counting header, payload and padding. A `PacketSetUniform` payload is limited to that value less the packet struct (`UniformBinder::MaxPayloadBytes`), for example 1023 `Matrix4` elements on a 64-bit build. Shader and device uniform limits are usually lower and are not checked here.

| Call | Rejected input | Result | State afterwards |
| --- | --- | --- | --- |
| `RenderStream::Write`, `WritePayload` | Packet larger than `MaxPacketBytes` | returns `false` | Stream unchanged |
| `RenderStream::WritePayload` | Null payload with a nonzero length | returns `false` | Stream unchanged |
| `UniformBinder::SetArray` | Null values, zero count or payload larger than `MaxPayloadBytes` | returns `false` | Bindings unchanged |
| `UniformBinder::SetArray` | Unknown name or mismatched type in the schema | returns `false` | Bindings unchanged |
| `ParameterLayout::Add` | Moved-from or frozen layout, empty name, duplicate name, zero count, resource array or array that cannot fit a uniform packet | returns `std::nullopt` | Layout unchanged |
| `ParameterBlock::Set`, `SetArray` | Moved-from block, foreign key, null values or a count other than the declared one | returns `false` | Block unchanged |
| `ParameterBlock::Create` | Moved-from layout | returns `std::nullopt` | No block |
| `ParameterBindings::Create` | Moved-from layout, negative first unit, texture unit overflow, or a missing or incompatible shader parameter | returns `std::nullopt` | No bindings |
| `ParameterBindings::Write` | A moved-from block or one from another layout | returns `false` | Stream unchanged |
| `ParameterBindings::ReadTexture` | Value is not a texture | returns `std::nullopt` | None |

### Matrix arrays

* GL reflects `uniform mat4 bones[2]` as `bones[0]`, with type `UT_MATRIX_4X4`, `arraySize` 2 and the location of the first element. Lookups accept `bones` or `bones[0]`. `arraySize` is the active length, which can be shorter than the declared one if the shader does not use the last elements.
* `Matrix3` and `Matrix4` are row-major in memory and are uploaded with transpose set, so the element at (row, column) is `m[column][row]` in GLSL.
* A `PacketSetUniform` of `count` matrices carries `count * 36` or `count * 64` payload bytes. The interpreter skips a packet whose payload does not match and carries on.
* `UniformBinder::SetArray` checks the name and type, not the array length. A shorter write replaces the leading elements. GL ignores elements past the end of an array. `StreamCompiler` drops a binding that is longer than the array, and `ParameterBlock` requires the exact count.
* The typed `SetUniformBinding` setters upload one value: the first element of an array.

`//tests:alpha_tests` covers this with stubbed GL entry points. `//tests:alpha_matrix_gl_tests` (Linux, tagged `manual`, needs a display) checks it by reading pixels from the real GL3 renderer. It has been run on Mesa software rendering only.

### Remaining decisions

- Can providers become optional adapters that populate blocks? Check invocation timing, pass-dependent values, wrapped sprite callbacks and animation playback before retiring any API.
- Which snapshots should be copied, shared or versioned? Compare allocation cost, retained memory and mutation safety. Include the cost of validating stale handles.
- Which relationships need separate build targets? Audit public includes and link dependencies alongside the scene, camera and particle examples.

## Verification and rollout

The [feature sample plan](../roadmap/samples-developer-experience.md) defines the first Alpha checks, dependencies and measurement criteria.

Keep direct packets and the existing binder as comparison paths. Record the revision, compiler, build mode, hardware and workload. Warm up resource caches, reserve queue capacity and measure at least 100 steady-state frames. Report median and tail times for submission and compilation separately, allocations and bytes, peak transient memory, packet counts and stream size. Keep backend execution separate.

| Workload | Question |
| --- | --- |
| 1,000 sprites sharing a material, then unique UVs | How much data can be reused without changing output? |
| 10,000 particles sharing a texture | What does repeated binding cost with no callback dispatch? |
| Identical values supplied directly and through callbacks | What overhead comes from providers alone? |
| Two passes with distinct vertex shaders | Are layout selection and per-pass bindings correct? |
| One quad with optional facilities disabled | What fixed costs remain for the smallest Beta client? |

Compare one change at a time against the same workload. Target zero heap allocations and name lookups for prepared parameter updates, and zero allocations for submission within reserved item and byte capacity. Track capacity growth separately. Treat these as targets until measured.

Run `bazel test //tests:alpha_tests //tests:beta_tests --test_output=errors`. Extend [compiler tests](../../tests/Beta/beta_test_streamcompiler.cpp) for snapshot mutation, queue reuse, mixed producers, sort stability and scope precedence. Compare emitted values and rendered results, including transparent draws and animation across textures. Use the results to prioritise storage, lookup and compilation improvements. Preserve compatibility while consumers migrate.

Introduce the submission API alongside existing producers, migrate one quad and one particle group, then assess scene integration. Defer batching, instancing and redundant state elimination to separate experiments. Follow the [rendering roadmap](../roadmap/rendering-sprite-overlay.md) and the [backend verification gates](vulkan-baseline.md).
