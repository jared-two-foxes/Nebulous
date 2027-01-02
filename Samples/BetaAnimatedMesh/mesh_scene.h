#ifndef NEBULOUS_SAMPLES_BETAANIMATEDMESH_MESH_SCENE_H_
#define NEBULOUS_SAMPLES_BETAANIMATEDMESH_MESH_SCENE_H_

#include <Nebulae/Alpha/Alpha.h>
#include "Samples/BetaAnimatedMesh/controls.h"

#include <Nebulae/Beta/Camera/Camera.h>
#include <Nebulae/Alpha/Texture/SubTexture.h>
#include <Nebulae/Beta/Font/FontRenderer.h>
#include <Nebulae/Beta/Mesh/Mesh.h>
#include <Nebulae/Beta/RenderQueue/RenderQueue.h>
#include <Nebulae/Beta/SpriteBatch/SpriteBatch.h>

#include <memory>
#include <optional>

namespace Nebulae::BetaAnimatedMesh
{

struct MeshScene
{
  std::unique_ptr<Mesh> doll; ///< One mesh, drawn once for each doll.
  std::optional<Controls> controls;
  std::unique_ptr<Mesh> rocket; ///< A static model beside the dolls.
  Camera camera;
  std::unique_ptr<SpriteBatch> batcher;
  std::unique_ptr<FontRenderer> text;
};

/** Loads the models, font and everything needed to draw them, and starts one doll waving and the other marching. */
bool InitScene( const std::shared_ptr<RenderSystem>& renderSystem, FileSystem& fileSystem, MeshScene& scene );

/** Records the draw of the dolls in their current poses, with the rocket turned by angle radians. */
void BuildSceneStream( const MeshScene& scene, float angle, RenderStream& stream );

/** Writes each doll's status at the top of the window and the keys at the bottom, over what has been drawn. */
void DrawStatus( RenderSystem& renderSystem, MeshScene& scene );

} // namespace Nebulae::BetaAnimatedMesh

#endif // NEBULOUS_SAMPLES_BETAANIMATEDMESH_MESH_SCENE_H_
