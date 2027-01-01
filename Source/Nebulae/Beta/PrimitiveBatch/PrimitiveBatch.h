#ifndef NEBULAE_BETA_PRIMITIVEBATCH_PRIMITIVEBATCH_H_
#define NEBULAE_BETA_PRIMITIVEBATCH_PRIMITIVEBATCH_H_

#include <Nebulae/Common/Common.h>

#include <Nebulae/Alpha/Buffer/HardwareBuffer.h>
#include <Nebulae/Alpha/InputLayout/InputLayout.h>
#include <Nebulae/Alpha/InputLayout/VertexDeceleration.h>
#include <Nebulae/Alpha/RenderSystem/RenderSystem.h>
#include <Nebulae/Alpha/Shaders/HardwareShader.h>

#include <Nebulae/Beta/PrimitiveBatch/Effect.h>

#include <string>
#include <vector>

namespace Nebulae
{

/// A different number each call, so batches do not share named render system resources.
inline std::size_t NextPrimitiveBatchId()
{
  static std::size_t id = 0;
  return ++id;
}


template <class VertexType> class PrimitiveBatch
///
/// Helper class to help with rendering standard shapes and structures, is responsible for
/// setting the vertex layout and submitting vertex & index data.
///
{
public:
  static const std::size_t DefaultBatchSize = 2048;

public:
  typedef std::shared_ptr<RenderSystem> RenderSystemPtr;

private:
  RenderSystemPtr m_renderSystem;
  HardwareBuffer* m_vertexBuffer;
  std::vector<VertexType> m_vertices; ///< Vertices waiting for the next flush.
  std::size_t m_maxVertices;
  std::size_t m_id;
  Effect* m_boundEffect;
  VertexDeceleration* m_decleration;
  InputLayout* m_inputLayout;

public:
  PrimitiveBatch( RenderSystemPtr renderSystem, size_t maxIndices = DefaultBatchSize * 3,
                  size_t maxVertices = DefaultBatchSize )
    : m_renderSystem( renderSystem ),
      m_vertexBuffer( nullptr ),
      m_maxVertices( maxVertices ),
      m_id( NextPrimitiveBatchId() ),
      m_boundEffect( nullptr ),
      m_decleration( nullptr ),
      m_inputLayout( nullptr )
  {
    m_vertices.reserve( maxVertices );
    m_vertexBuffer = renderSystem->CreateBuffer( "PrimitiveBatch" + std::to_string( m_id ), HBU_DYNAMIC_WRITE_ONLY,
                                                 maxVertices * sizeof( VertexType ), HBB_VERTEX, nullptr );

    // Create a vertex decleration for this vertex type.
    m_decleration = new VertexDeceleration( 2 );
    m_decleration->AddElement( VET_FLOAT4, VES_POSITION, 0 );
    m_decleration->AddElement( VET_FLOAT4, VES_DIFFUSE, 0 );
  }

  // The render system owns the buffer and the input layout.
  ~PrimitiveBatch() { delete m_decleration; }

  void Begin( Effect* effect )
  {
    if ( m_boundEffect != effect )
    {
      m_boundEffect = effect;

      m_inputLayout = m_renderSystem->CreateInputLayout( "PrimitiveBatchLayout" + std::to_string( m_id ), m_decleration,
                                                         m_boundEffect->GetVertexShader() );
    }

    m_vertices.clear();
  }

  void End() { Flush(); }

  void Flush()
  {
    if ( m_vertices.empty() )
    {
      return;
    }

    m_vertexBuffer->WriteData( 0, m_vertices.size() * sizeof( VertexType ), m_vertices.data(), true );

    // @todo get and reset depth test?
    m_renderSystem->SetDepthTest( false );

    // Draw to backbuffer.
    m_boundEffect->Draw( m_renderSystem, m_vertexBuffer, m_inputLayout, sizeof( VertexType ), m_vertices.size(),
                         OT_LINES );

    // @todo get and reset depth test?
    m_renderSystem->SetDepthTest( true );

    m_vertices.clear();
  }

  void DrawLine( VertexType v1, VertexType v2 )
  {
    if ( m_vertices.size() + 2 > m_maxVertices )
    {
      Flush();
    }

    m_vertices.push_back( v1 );
    m_vertices.push_back( v2 );
  }

  void DrawTriangle( VertexType v1, VertexType v2, VertexType v3 );
  void DrawQuad( VertexType v1, VertexType v2, VertexType v3, VertexType v4 );

  // void Draw( topology, uint32 count, VertexType* vertices );
  // void DrawIndexed( topology, uint32 indexCount, uint16* indices, uint32 vertexCount, VertexType* vertices );
};

} // namespace Nebulae

#endif // NEBULAE_BETA_PRIMITIVEBATCH_PRIMITIVEBATCH_H_
