#ifndef NEBULOUS_SAMPLES_BETAANIMATEDMESH_MESH_SCENE_H_
#define NEBULOUS_SAMPLES_BETAANIMATEDMESH_MESH_SCENE_H_

#include <Nebulae/Alpha/Alpha.h>
#include <Nebulae/Beta/Animation/AnimationPlayer.h>
#include <Nebulae/Beta/Camera/Camera.h>
#include <Nebulae/Beta/Mesh/Mesh.h>
#include <Nebulae/Beta/RenderQueue/RenderQueue.h>

#include <memory>
#include <optional>

namespace Nebulae::BetaAnimatedMesh
{

struct MeshScene
{
  std::unique_ptr<Mesh> character;
  std::optional<AnimationPlayer> player;
  std::unique_ptr<Mesh> rocket; ///< A static model beside the character.
  Camera camera;
};

/** Loads character.gltf and rocket.gltf and everything needed to draw them, and starts the character waving. */
bool InitScene( const std::shared_ptr<RenderSystem>& renderSystem, FileSystem& fileSystem, MeshScene& scene );

/** Records the draw of the character in its current pose, with the rocket turned by angle radians. */
void BuildSceneStream( const MeshScene& scene, float angle, RenderStream& stream );

} // namespace Nebulae::BetaAnimatedMesh

#endif // NEBULOUS_SAMPLES_BETAANIMATEDMESH_MESH_SCENE_H_
