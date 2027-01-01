#ifndef NEBULAE_BETA_SPRITEATLAS_PIXELCOLLISION_H_
#define NEBULAE_BETA_SPRITEATLAS_PIXELCOLLISION_H_

#include <Nebulae/Common/Common.h>

namespace Nebulae
{

class SubTexture;

/**
 *  Accepts 2 SubTextures which are assumed to the of the same dimension and occupy the same space (ie overlap)
 *  and checks each pixel for any point in which both textures have an alpha value greater than @param alphaValue.
 *  The flags are SpriteAtlasFlags. It reads the textures' images and does not use the renderer.
 *
 *  @return
 *    true  - visible pixel was found for both textures at the same pixel location.
 *    false - no visible pixel collision was determined.
 */
bool CheckForPixelCollision( SubTexture& texture1, int flags1, SubTexture& texture2, int flags2,
                             uint8 alphaValue = 128 );

} // namespace Nebulae

#endif // NEBULAE_BETA_SPRITEATLAS_PIXELCOLLISION_H_
