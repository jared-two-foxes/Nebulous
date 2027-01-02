#ifndef NEBULAE_BETA_MESH_GLTFTEXTURE_H_
#define NEBULAE_BETA_MESH_GLTFTEXTURE_H_

#include <Nebulae/Common/Common.h>

#include <span>
#include <string>

namespace Nebulae
{

class RenderSystem;
class Texture;

/** Makes a texture from PNG bytes, such as GltfMaterial::baseColorPng.
 *
 *  The render system owns the texture and returns the same one for the same name.  The bytes are decoded by libpng,
 *  which ends the process on a corrupt image.
 *
 *  @return
 *    The texture, or nullptr if it could not be made.
 */
Texture* CreatePngTexture( RenderSystem& renderSystem, const std::string& name, std::span<const uint8> png );

} // namespace Nebulae

#endif // NEBULAE_BETA_MESH_GLTFTEXTURE_H_
