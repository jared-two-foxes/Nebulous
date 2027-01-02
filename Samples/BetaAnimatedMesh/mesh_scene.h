#ifndef NEBULOUS_SAMPLES_BETAANIMATEDMESH_MESH_SCENE_H_
#define NEBULOUS_SAMPLES_BETAANIMATEDMESH_MESH_SCENE_H_

#include <Nebulae/Alpha/Alpha.h>
#include <Nebulae/Beta/Camera/Camera.h>
#include <Nebulae/Beta/Mesh/Mesh.h>
#include <Nebulae/Beta/RenderQueue/RenderQueue.h>

#include <memory>
#include <vector>

namespace Nebulae::BetaAnimatedMesh
{

constexpr float RingRadius = 1.0f; ///< From the middle of the torus to the middle of its tube.
constexpr float TubeRadius = 0.4f;

struct TorusData
{
  std::vector<MeshVertex> vertices;
  std::vector<uint16> indices;
};

/** A torus around the Z axis, wound counter-clockwise seen from outside. */
TorusData BuildTorus( int segments, int sides );

struct MeshScene
{
  std::unique_ptr<Mesh> mesh;
  Camera camera;
};

bool InitScene( const std::shared_ptr<RenderSystem>& renderSystem, MeshScene& scene );

/** Records the draw of the torus, turned by angle radians. */
void BuildSceneStream( const MeshScene& scene, float angle, RenderStream& stream );

} // namespace Nebulae::BetaAnimatedMesh

#endif // NEBULOUS_SAMPLES_BETAANIMATEDMESH_MESH_SCENE_H_
