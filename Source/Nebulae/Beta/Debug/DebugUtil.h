#ifndef NEBULAE_BETA_DEBUG_DEBUGUTIL_H_
#define NEBULAE_BETA_DEBUG_DEBUGUTIL_H_

#include <Nebulae/Common/Common.h>

#include <Nebulae/Alpha/RenderStream/RenderStream.h>

#include <vector>

namespace Nebulae
{

class Camera;
class HardwareBuffer;
class InputLayout;
class Material;
class RenderSystem;

class DebugUtil
///
/// A utility class that assists in drawing debug lines.
///
{
public:
  typedef std::shared_ptr<RenderSystem> RenderSystemPtr;
  typedef std::shared_ptr<Nebulae::Camera> CameraPtr;

private:
  struct Vertex
  {
    float position[3];
    float colour[4];
  };

  std::vector<Vertex> m_vertices; ///< Two per line, uploaded when drawn.
  RenderSystemPtr m_renderSystem;
  Material* m_material;
  HardwareBuffer* m_vertexBuffer;
  InputLayout* m_inputLayout;
  RenderStream m_stream; ///< Reused for each draw.

public:
  DebugUtil( RenderSystemPtr renderer );

  void Init();

  void Reset();

  void AddLine( const Vector4& p1, const Vector4& p2, const Vector4& colour );
  void AddCircle( const Vector4& position, const Real radius, const Vector4& colour );

  void Draw( const CameraPtr& camera );
};

} // namespace Nebulae

#endif // NEBULAE_BETA_DEBUG_DEBUGUTIL_H_