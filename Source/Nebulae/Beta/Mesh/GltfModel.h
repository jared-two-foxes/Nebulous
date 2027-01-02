#ifndef NEBULAE_BETA_MESH_GLTFMODEL_H_
#define NEBULAE_BETA_MESH_GLTFMODEL_H_

#include <Nebulae/Common/Common.h>
#include <Nebulae/Beta/Animation/AnimationClip.h>
#include <Nebulae/Beta/Animation/Skeleton.h>
#include <Nebulae/Beta/Mesh/Mesh.h>

#include <array>
#include <functional>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace Nebulae
{

class FileSystem;

// Reading a subset of glTF 2.0 into memory.  No graphics device is involved.  See README.md in this directory for what
// is read, ignored and rejected.

struct GltfMaterial
{
  std::array<float, 4> baseColor{ 1.0f, 1.0f, 1.0f, 1.0f };
  std::vector<uint8> baseColorPng; ///< The encoded texture image; empty for an untextured material.
};

/** One submesh, ready for Mesh::AddSubMesh. */
struct GltfPrimitive
{
  std::vector<MeshVertex> vertices;
  std::vector<uint16> indices;
  std::vector<std::array<uint16, 4>> joints; ///< Empty, or one per vertex.
  std::vector<std::array<float, 4>> weights; ///< Empty, or one per vertex.
  std::size_t material = 0;                  ///< Index into GltfModel::materials.
  std::optional<std::size_t> skin;           ///< Index into GltfModel::skins; joints refer to its skeleton.
};

/** A skeleton and every animation in the file as it moves that skeleton. */
struct GltfSkin
{
  Skeleton skeleton;
  std::vector<AnimationClip> clips; ///< In the file's order of animations.
};

struct GltfModel
{
  std::vector<GltfPrimitive> primitives;
  std::vector<GltfMaterial> materials;
  std::vector<GltfSkin> skins;
};

/** Returns the bytes of a file that a glTF file refers to, or nothing if it cannot be read. */
using GltfResourceReader = std::function<std::optional<std::vector<uint8>>( const std::string& uri )>;

/** Parses the contents of a .gltf or .glb file.
 *
 *  @return
 *    The model, or nothing if the file is malformed or outside the subset; the reason is logged.
 */
std::optional<GltfModel> ParseGltf( std::span<const uint8> file, const GltfResourceReader& readResource );

/** Reads and parses path from the default root device.  Referenced files are found relative to it. */
std::optional<GltfModel> LoadGltf( FileSystem& fileSystem, const std::string& path );

} // namespace Nebulae

#endif // NEBULAE_BETA_MESH_GLTFMODEL_H_
