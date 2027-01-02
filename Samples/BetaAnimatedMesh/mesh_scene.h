#ifndef NEBULOUS_SAMPLES_BETAANIMATEDMESH_MESH_SCENE_H_
#define NEBULOUS_SAMPLES_BETAANIMATEDMESH_MESH_SCENE_H_

#include <Nebulae/Alpha/Alpha.h>
#include <Nebulae/Beta/Camera/Camera.h>
#include <Nebulae/Beta/Mesh/Mesh.h>
#include <Nebulae/Beta/RenderQueue/RenderQueue.h>

#include <memory>

namespace Nebulae::BetaAnimatedMesh
{

struct MeshScene
{
  std::unique_ptr<Mesh> mesh;
  Camera camera;
};

/** Loads rocket.gltf and everything needed to draw it. */
bool InitScene( const std::shared_ptr<RenderSystem>& renderSystem, FileSystem& fileSystem, MeshScene& scene );

/** Records the draw of the model, turned by angle radians about the Y axis. */
void BuildSceneStream( const MeshScene& scene, float angle, RenderStream& stream );

} // namespace Nebulae::BetaAnimatedMesh

#endif // NEBULOUS_SAMPLES_BETAANIMATEDMESH_MESH_SCENE_H_
