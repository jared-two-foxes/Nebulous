#ifndef NEBULAE_BETA_MESH_MESH_H_
#define NEBULAE_BETA_MESH_MESH_H_

#include <Nebulae/Common/Common.h>
#include <Nebulae/Alpha/InputLayout/VertexDeceleration.h>
#include <Nebulae/Alpha/Shaders/ParameterSnapshot.h>
#include <Nebulae/Beta/Mesh/JointPalette.h>
#include <Nebulae/Beta/RenderQueue/RenderQueue.h>
#include <Nebulae/Beta/Scene/Geometry.h>

#include <array>
#include <memory>
#include <optional>
#include <span>
#include <vector>

namespace Nebulae
{

class InputLayout;
class Material;
class RenderSystem;

/** A vertex of a static mesh.  Shaders read these as a_vertex, a_normal and a_texcoord. */
struct MeshVertex
{
  float position[3];
  float normal[3];
  float texcoord[2];
};

/** The joints that move a vertex, and how much each does.  Shaders read these as a_blendindices and a_blendweights. */
struct MeshSkinWeights
{
  std::array<uint16, 4> joints;
  std::array<float, 4> weights;
};

/** Triangle lists with 16-bit indices, drawn once per pass of each submesh's material.
 *
 *  The mesh owns the buffers it creates and destroys them with itself, so it has to outlive any stream compiled from
 *  its draw items until that stream has been executed.  Materials are shared with the caller.
 */
class Mesh
{
public:
  /// The most vertices that 16-bit indices can address.
  static constexpr std::size_t MaxVertexCount = 65536;

  explicit Mesh( std::shared_ptr<RenderSystem> renderSystem );
  ~Mesh();

  Mesh( const Mesh& ) = delete;
  Mesh& operator=( const Mesh& ) = delete;

  /** Copies the data into new buffers.  The material's passes and vertex shaders have to be set up beforehand.
   *  The parameters are this submesh's shader values, such as its colour and texture; textures are borrowed.
   *
   *  @return
   *    The index of the submesh, or nothing if the data or material is unusable; the reason is logged.
   */
  std::optional<std::size_t> AddSubMesh( std::span<const MeshVertex> vertices, std::span<const uint16> indices,
                                         std::shared_ptr<const Material> material, ParameterSnapshot parameters = {} );

  /** As AddSubMesh, for vertices that joints move.  The material's vertex shaders have to skin them.  Weights are
   *  scaled to add up to one.
   *
   *  @return
   *    Nothing, as for AddSubMesh, or if the weights are not one per vertex, are negative, not finite or all zero, or
   *    use a joint at or past MaxSkinningJoints.
   */
  std::optional<std::size_t> AddSkinnedSubMesh( std::span<const MeshVertex> vertices,
                                                std::span<const MeshSkinWeights> skin, std::span<const uint16> indices,
                                                std::shared_ptr<const Material> material,
                                                ParameterSnapshot parameters = {} );

  std::size_t GetSubMeshCount() const;

  /** Appends one draw item per submesh per pass, placed by world.
   *
   *  The palette is this instance's pose, shared by all of its skinned submeshes.  Skinned submeshes are left out if
   *  it is missing or has fewer matrices than they use.
   */
  void EmitDrawItems( RenderQueue& items, const Matrix4& world, int layer = 0,
                      const JointPalette& palette = nullptr ) const;

private:
  struct SubMesh
  {
    Geometry geometry;
    std::shared_ptr<const Material> material;
    std::vector<InputLayout*> inputLayouts; ///< One per pass.
    ParameterSnapshot parameters;
    std::size_t jointCount = 0; ///< Joints the palette needs; zero for a submesh that is not skinned.
  };

  std::optional<std::size_t> Add( const VertexDeceleration& declaration, const void* vertexData,
                                  std::size_t vertexCount, std::size_t vertexSize, std::span<const uint16> indices,
                                  std::shared_ptr<const Material> material, ParameterSnapshot parameters );

  std::shared_ptr<RenderSystem> m_renderSystem;
  std::unique_ptr<VertexDeceleration> m_vertexDecl;
  std::unique_ptr<VertexDeceleration> m_skinnedVertexDecl;
  std::vector<SubMesh> m_subMeshes;
}; // Mesh

} // namespace Nebulae

#endif // NEBULAE_BETA_MESH_MESH_H_
