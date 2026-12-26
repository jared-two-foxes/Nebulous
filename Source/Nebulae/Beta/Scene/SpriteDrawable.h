#ifndef NEBULAE_BETA_SCENE_SPRITEDRAWABLE_H_
#define NEBULAE_BETA_SCENE_SPRITEDRAWABLE_H_

namespace Nebulae
{

class Material;
class RenderSystem;
class SceneObject;
class SubTexture;
struct SpriteFrameState;

enum SpriteAtlasFlags
{
  SAF_NONE = 0,
  SAF_FLIPX = 1,
  SAF_FLIPY = 2
};

namespace SpriteDrawable
{
// One-time world-space billboard setup. The provider reads state owned by object.
void Prepare( RenderSystem& renderer, Material& material, SceneObject& object );

// Change what the existing provider will bind, without touching render slots or resources.
void UpdateFrame( SpriteFrameState& state, const SubTexture& frame, int flags );
} // namespace SpriteDrawable

} // namespace Nebulae

#endif // NEBULAE_BETA_SCENE_SPRITEDRAWABLE_H_
