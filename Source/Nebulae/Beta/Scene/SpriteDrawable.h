#ifndef NEBULAE_BETA_SCENE_SPRITEDRAWABLE_H_
#define NEBULAE_BETA_SCENE_SPRITEDRAWABLE_H_

#include <memory>

namespace Nebulae
{

class Material;
class RenderSystem;
class SceneObject;
class SubTexture;

enum SpriteAtlasFlags
{
  SAF_NONE = 0,
  SAF_FLIPX = 1,
  SAF_FLIPY = 2
};

namespace SpriteDrawable
{
struct FrameState;

// Retain this handle for animation or before decorating the sprite_frame callback.
// Prepare reuses the registered FrameProvider. Replacing that key removes its association.
std::shared_ptr<FrameState> Prepare( RenderSystem& renderer, Material& material, SceneObject& object );

// Returns true when the first valid frame becomes available.
bool UpdateFrame( FrameState& state, const SubTexture& frame, int flags );
} // namespace SpriteDrawable

} // namespace Nebulae

#endif // NEBULAE_BETA_SCENE_SPRITEDRAWABLE_H_
