
#include "DebugUtil.h"

#include <Nebulae/Alpha/Alpha.h>
#include <Nebulae/Alpha/Buffer/HardwareBuffer.h>
#include <Nebulae/Alpha/InputLayout/InputLayout.h>
#include <Nebulae/Alpha/InputLayout/VertexDeceleration.h>
#include <Nebulae/Alpha/RenderSystem/RenderSystem.h>
#include <Nebulae/Alpha/Shaders/HardwareShader.h>
#include <Nebulae/Alpha/Shaders/UniformBinder.h>
#include <Nebulae/Alpha/Texture/Texture.h>

#include <Nebulae/Beta/Camera/Camera.h>
#include <Nebulae/Beta/Material/Material.h>
#include <Nebulae/Beta/Overlay/ScreenDraw.h>

namespace Nebulae
{

#define MAX_DEBUG_LINES 128

DebugUtil::DebugUtil( RenderSystemPtr renderer )
  : m_renderSystem( renderer ),
    m_material( nullptr ),
    m_vertexBuffer( nullptr ),
    m_inputLayout( nullptr )
{
}

void DebugUtil::Init()
{
  //
  // Setup the material for rendering.
  //
  HardwareShader* vertexShader = m_renderSystem->CreateShader( "debug_vs.glsl", VERTEX_SHADER );
  HardwareShader* pixelShader = m_renderSystem->CreateShader( "debug_fs.glsl", PIXEL_SHADER );

  m_material = new Material( "materials//debug.material" );
  Pass* pass = m_material->CreatePass();
  pass->SetVertexShader( vertexShader );
  pass->SetPixelShader( pixelShader );
  if ( !ReflectScreenPass( *m_renderSystem, *pass ) )
  {
    NE_LOG_WARN( "DebugUtil", "Failed to reflect the debug shaders; their uniforms will not be set." );
  }

  const uint32 vertexSize = 7 * sizeof( Real );
  const uint32 bufferSize = MAX_DEBUG_LINES * 2 * vertexSize; // Two ends to a line.

  m_vertexBuffer = m_renderSystem->FindBufferByName( "DebugBuffer" );
  if ( m_vertexBuffer == nullptr )
  {
    // Unable to find an existing buffer, create a new one.
    m_vertexBuffer = m_renderSystem->CreateBuffer( "DebugBuffer", HBU_DYNAMIC, bufferSize, HBB_VERTEX, (void*)nullptr );
  }

  // @todo [jared.watt 25.05.2013] Leaks. Needs to be deleted somewhere.
  VertexDeceleration* pVertexDecl = new VertexDeceleration( 3 );
  pVertexDecl->AddElement( VET_FLOAT3, VES_POSITION, 0 );
  pVertexDecl->AddElement( VET_FLOAT4, VES_DIFFUSE, 0 );

  // Attempt to find a valid input layout
  m_inputLayout = m_renderSystem->FindInputLayoutByUsage( pVertexDecl, vertexShader );
  if ( m_inputLayout == nullptr )
  {
    // Create the layout based upon the materials pass.
    m_inputLayout = m_renderSystem->CreateInputLayout( "DebugLayout", pVertexDecl, vertexShader );
  }

  delete pVertexDecl;
}


void DebugUtil::Reset() { m_vertices.clear(); }


void DebugUtil::AddLine( const Vector4& p1, const Vector4& p2, const Vector4& colour )
{
  if ( m_vertices.size() < MAX_DEBUG_LINES * 2 )
  {
    m_vertices.push_back( { { p1.x, p1.y, p1.z }, { colour.x, colour.y, colour.z, 1.f } } );
    m_vertices.push_back( { { p2.x, p2.y, p2.z }, { colour.x, colour.y, colour.z, 1.f } } );
  }
}


void DebugUtil::AddCircle( const Vector4& position, const Real radius, const Vector4& colour )
{
  static const int CIRCLE_RESOLUTION = 20;

  for ( int i = 0; i < CIRCLE_RESOLUTION; ++i )
  {
    float angle0 = i * float( 2 * M_PI / CIRCLE_RESOLUTION );
    float angle1 = angle0 + float( 2 * M_PI / CIRCLE_RESOLUTION );
    float x0 = position.x + radius * cos( angle0 );
    float z0 = position.z + radius * sin( angle0 );
    float x1 = position.x + radius * cos( angle1 );
    float z1 = position.z + radius * sin( angle1 );

    AddLine( Vector4( x0, 0, z0, 0 ), Vector4( x1, 0, z1, 0 ), colour );
  }
}

void DebugUtil::Draw( const CameraPtr& camera )
{
  NE_ASSERT( m_material != NULL, "Material is not set for Debug drawing util." );

  if ( m_material && !m_vertices.empty() )
  {
    m_vertexBuffer->WriteData( 0, m_vertices.size() * sizeof( Vertex ), m_vertices.data(), true );

    UniformBinder uniforms;
    Matrix4 worldMatrix;
    worldMatrix.SetIdentity();
    uniforms.Set( "world", worldMatrix );
    uniforms.Set( "view", camera->GetViewMatrix() );
    uniforms.Set( "projection", camera->GetProjectionMatrix() );

    m_stream.Clear();
    WriteScreenDraw( m_stream, *m_material->GetPass( 0 ), uniforms, m_vertexBuffer, m_inputLayout, sizeof( Vertex ),
                     m_vertices.size(), OT_LINES );
    m_renderSystem->ExecuteStream( m_stream );
  }
}

} // namespace Nebulae
