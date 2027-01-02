# Mesh and glTF

`Mesh` draws indexed triangle submeshes. `ParseGltf` and `LoadGltf` read a subset of glTF 2.0 into memory without a
graphics device; each `GltfPrimitive` is ready for `Mesh::AddSubMesh`, and `CreatePngTexture` makes its texture.

## Skinning

`Mesh::AddSkinnedSubMesh` takes a vertex's joints and weights, and `MakeJointPalette` turns a pose into the matrices
for one instance, which `Mesh::EmitDrawItems` attaches to every skinned draw. At most `MaxSkinningJoints` (60) joints
can be skinned. The vertex shader reads `a_blendindices` and `a_blendweights` and declares `uniform mat4 joints[60]`;
`Samples/BetaAnimatedMesh/skinned_vs.glsl` is an example.

## What is read

- `.gltf` with buffers in files beside it or in base64 data URIs, and `.glb` with its binary chunk.
- The default scene's node tree. Node transforms are applied to the vertices of unskinned meshes. A file without scenes
  has all of its meshes read, untransformed.
- Triangle lists with `POSITION` and `NORMAL` as floats, optional `TEXCOORD_0` as floats (zero if absent), and 8 or
  16 bit indices.
- `JOINTS_0` and `WEIGHTS_0`, kept for skinning.
- Each skin as a `Skeleton`, with one `AnimationClip` per animation: translation, rotation and scale tracks with linear
  or step keys, all as floats. Transforms of nodes between two joints are kept as a fixed offset.
- Texture coordinates are converted to the engine's convention, with `v` running up from the bottom of the image.
- The base colour factor and base colour texture. The texture has to be a PNG.

## What is rejected

The load returns nothing and logs why: missing or short buffers, accessors outside their buffer, other component types,
32 bit or missing indices, indices out of range, missing normals, other primitive modes, sparse accessors, required
extensions, non-finite values, more than 65536 vertices in a primitive, node graphs that are not trees, file names that
are absolute or contain `..`, models of more than about four million vertices, cubic spline interpolation in a file with
skins, vertex joint indices that the skin does not have, skinned meshes with more than 60 joints, and skins of more than
1024 joints.

## What is ignored

Morph targets, animation of anything but a skin's joints (so files without skins have no animation), cameras, lights, other vertex attributes, other material properties and texture
samplers. Textures are drawn with clamped edges and nearest filtering, so texture coordinates outside 0 to 1 do not
repeat.

## Limitation

Images are decoded by the engine's PNG reader, which ends the process on a corrupt PNG. Only the signature is checked
while parsing.
