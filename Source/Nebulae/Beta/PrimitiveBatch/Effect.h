#ifndef NEBULAE_BETA_PRIMITIVEBATCH_EFFECT_H_
#define NEBULAE_BETA_PRIMITIVEBATCH_EFFECT_H_

#include <Nebulae/Common/Common.h>

#include <Nebulae/Alpha/RenderStream/RenderStream.h>
#include <Nebulae/Alpha/RenderSystem/OperationType.h>

#include <Nebulae/Beta/Material/Pass.h>

#include <cstddef>

namespace Nebulae
{

class HardwareBuffer;
class HardwareShader;
class InputLayout;
class RenderSystem;

class Effect
///
/// Built-in shader /*supports optional texture mapping, vertex coloring, directional lighting*/.
///
{
public:
  typedef std::shared_ptr<RenderSystem> RenderSystemPtr;

private:
  Pass m_pass;           ///< Shaders and their uniforms. The render system owns the shaders.
  RenderStream m_stream; ///< Reused for each draw.

  Matrix4 m_world;
  Matrix4 m_view;
  Matrix4 m_projection;

public:
  Effect();

  void Init( RenderSystemPtr renderDevice );
  /// Draws \a vertexCount vertices of the buffer with this effect's shaders and matrices.
  void Draw( RenderSystemPtr renderDevice, HardwareBuffer* vertexBuffer, InputLayout* inputLayout, std::size_t stride,
             std::size_t vertexCount, OperationType topology );

  const HardwareShader* GetVertexShader() const;
  const HardwareShader* GetPixleShader() const;

  void SetWorld( Matrix4 value );
  void SetView( Matrix4 value );
  void SetProjection( Matrix4 value );
  void SetMatrices( Matrix4 world, Matrix4 view, Matrix4 projection );
};

} // namespace Nebulae

#endif // NEBULAE_BETA_PRIMITIVEBATCH_EFFECT_H_