#ifndef NEBULAE_BETA_RENDERQUEUE_UNIFORMPROVIDER_H_
#define NEBULAE_BETA_RENDERQUEUE_UNIFORMPROVIDER_H_

#include <Nebulae/Alpha/Shaders/UniformBinder.h>

#include <functional>

namespace Nebulae
{

/// UniformProvider — functional callback that binds uniforms for a draw call.
///
/// A provider captures everything it needs (transforms, sprite state) and calls Set/SetTexture on the binder.
/// The signature has no Camera parameter: StreamCompiler builds the camera provider for each view with
/// MakeCameraProvider.
///
/// Lifetime rule: captured raw pointers (Camera*, SubTexture*, state structs) must outlive the provider's
/// registration.
///
/// SceneObject::AddProvider and SetSlotProvider register providers by key, so registering a key again replaces
/// the previous provider.
using UniformProvider = std::function<void( UniformBinder& )>;

} // namespace Nebulae

#endif // NEBULAE_BETA_RENDERQUEUE_UNIFORMPROVIDER_H_
