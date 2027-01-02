#ifndef NEBULAE_BETA_RENDERQUEUE_DRAWITEM_H_
#define NEBULAE_BETA_RENDERQUEUE_DRAWITEM_H_

#include <Nebulae/Alpha/Shaders/UniformBinder.h>
#include <Nebulae/Beta/Scene/Geometry.h>
#include <Nebulae/Alpha/Shaders/ParameterSnapshot.h>
#include <memory>
#include <optional>
#include <vector>

namespace Nebulae
{
class InputLayout;
class Pass;

// Submission copies the draw parameters and uniform payloads. The pass, declaration,
// layout, buffers and textures must remain valid until the stream has executed.
struct DrawItem
{
  int sortKey = 0;
  int submissionOrder = 0;
  const Pass* pass = nullptr;
  Geometry geometry;
  InputLayout* inputLayout = nullptr;
  std::optional<Matrix4> world;
  UniformBinder uniforms;
  // Shared immutable defaults. Explicit per-draw uniforms take precedence.
  ParameterSnapshot parameters;
  // Shared immutable skinning matrices for the 'joints' uniform array.
  std::shared_ptr<const std::vector<Matrix4>> jointPalette;

  bool IsDrawable() const
  {
    return pass && geometry.m_vertexBuffer && inputLayout &&
           ( geometry.m_indexBuffer ? geometry.m_indexCount != 0 : geometry.m_vertexCount != 0 );
  }
};

} // namespace Nebulae

#endif // NEBULAE_BETA_RENDERQUEUE_DRAWITEM_H_
