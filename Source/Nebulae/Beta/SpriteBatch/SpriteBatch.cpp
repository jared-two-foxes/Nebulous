
#include "SpriteBatch.h"

#include <Nebulae/Alpha/InputLayout/InputLayout.h>
#include <Nebulae/Alpha/InputLayout/VertexDeceleration.h>
#include <Nebulae/Alpha/RenderSystem/RenderSystem.h>
#include <Nebulae/Alpha/Shaders/HardwareShader.h>
#include <Nebulae/Alpha/Texture/SubTexture.h>
#include <Nebulae/Alpha/Texture/Texture.h>

#include <Nebulae/Beta/Material/Material.h>
#include <Nebulae/Beta/Overlay/ScreenDraw.h>


using namespace Nebulae;


SpriteBatch::SpriteBatch( const RenderSystemPtr& renderDevice ) : m_renderDevice( renderDevice ) {}

SpriteBatch::~SpriteBatch() = default;

bool SpriteBatch::Init()
{
  NE_ASSERT( m_renderDevice, "Valid RenderDevice is not set for the SpriteBatch Init function" );

  if ( !m_renderDevice || !m_renderDevice->IsInitialized() )
  {
    return false;
  }

  //
  // Setup the material for rendering gui components.
  //
  HardwareShader* vertexShader = m_renderDevice->FindShaderByName( "batch_vs.glsl" );
  if ( nullptr == vertexShader )
  {
    vertexShader = m_renderDevice->CreateShader( "batch_vs.glsl", VERTEX_SHADER );
  }

  HardwareShader* pixelShader = m_renderDevice->FindShaderByName( "batch_fs.glsl" );
  if ( nullptr == pixelShader )
  {
    pixelShader = m_renderDevice->CreateShader( "batch_fs.glsl", PIXEL_SHADER );
  }


  if ( !vertexShader || !vertexShader->IsLoaded() || !pixelShader || !pixelShader->IsLoaded() )
    return false;

  m_material = std::make_unique<Material>( "materials//batch.material" );
  Pass* pass = m_material->CreatePass();
  pass->SetVertexShader( vertexShader );
  pass->SetPixelShader( pixelShader );
  if ( !ReflectScreenPass( *m_renderDevice, *pass ) )
  {
    NE_LOG_WARN( "SpriteBatch", "Failed to reflect the batch shaders; their uniforms will not be set." );
  }


  //
  // Create the buffers.
  //
  HardwareBuffer* pBuffer = m_renderDevice->FindBufferByName( "BatchBuffer" );
  if ( pBuffer == nullptr )
  {
    pBuffer = m_renderDevice->CreateBuffer( "BatchBuffer", HBU_DYNAMIC_WRITE_ONLY,
                                            MAX_VERTICES_PER_BUFFER * sizeof( QuadVertex ), HBB_VERTEX, nullptr );
  }


  //
  // Attempt to grab the input layout
  //
  VertexDeceleration* pVertexDecl = new VertexDeceleration( 4 );
  pVertexDecl->AddElement( VET_FLOAT4, VES_POSITION, 0 );
  pVertexDecl->AddElement( VET_FLOAT4, VES_DIFFUSE, 0 );
  pVertexDecl->AddElement( VET_FLOAT4, VES_TEXTURE_COORDINATES, 0 );

  InputLayout* pInputLayout = m_renderDevice->FindInputLayoutByUsage( pVertexDecl, vertexShader );
  if ( pInputLayout == nullptr )
  {
    pInputLayout = m_renderDevice->CreateInputLayout( "BatchLayout", pVertexDecl, vertexShader );
  }

  delete pVertexDecl;
  m_buffer = pBuffer;
  m_inputLayout = pInputLayout;

  return ( ( m_material != nullptr ) && ( pBuffer != nullptr ) && ( pInputLayout != nullptr ) );
}


void SpriteBatch::AddQuad( GlyphState* state, std::size_t count )
{
  for ( std::size_t i = 0; i < count; ++i )
  {
    if ( !state[i].sub_texture )
    {
      continue;
    }

    const Texture* texture = state[i].sub_texture->GetTexture();

    auto it = m_quads.find( const_cast<Texture*>( texture ) );
    if ( it == m_quads.end() )
    {
      // Push new VertexList pair into array.
      auto result = m_quads.insert( std::make_pair( const_cast<Texture*>( texture ), VertexArray() ) );
      NE_ASSERT( result.second, "Failed to insert List for texture." );
      it = result.first;
    }

    VertexArray& array = ( *it ).second;
    if ( array.remaining < 6 ) //< magic number 6 since each quad has 6 vertices.
    {
      // Have to flush all the arrays.
      Draw();
    }

    const RenderSystem::WindowPtr window = m_renderDevice->GetWindow();
    const int windowHeight = window->GetHeight();

    float w = Real( state[i].lowerRight.x ) - Real( state[i].upperLeft.x );
    float h = Real( state[i].lowerRight.y ) - Real( state[i].upperLeft.y );
    float x1 = Real( state[i].upperLeft.x );
    float y1 = Real( windowHeight ) - Real( state[i].lowerRight.y );
    float x2 = x1 + w;
    float y2 = y1 + h;

    Vector2 minCoord = state[i].sub_texture->GetMinCoord();
    Vector2 maxCoord = state[i].sub_texture->GetMaxCoord();

    float tx1 = minCoord.x;
    float ty1 = minCoord.y;
    float tx2 = maxCoord.x;
    float ty2 = maxCoord.y;

    // todo: Handle case where Vertex fails to add due to exceeding past count bounds.
    array.AddVertex( QuadVertex( Point( static_cast<int>( x1 ), static_cast<int>( y1 ) ), state[i].depth,
                                 state[i].colour, Vector4( tx1, ty1, 0, 0 ) ) ); // float-to-int, pixel coordinates
    array.AddVertex( QuadVertex( Point( static_cast<int>( x2 ), static_cast<int>( y1 ) ), state[i].depth,
                                 state[i].colour, Vector4( tx2, ty1, 0, 0 ) ) ); // float-to-int, pixel coordinates
    array.AddVertex( QuadVertex( Point( static_cast<int>( x1 ), static_cast<int>( y2 ) ), state[i].depth,
                                 state[i].colour, Vector4( tx1, ty2, 0, 0 ) ) ); // float-to-int, pixel coordinates
    array.AddVertex( QuadVertex( Point( static_cast<int>( x2 ), static_cast<int>( y1 ) ), state[i].depth,
                                 state[i].colour, Vector4( tx2, ty1, 0, 0 ) ) ); // float-to-int, pixel coordinates
    array.AddVertex( QuadVertex( Point( static_cast<int>( x2 ), static_cast<int>( y2 ) ), state[i].depth,
                                 state[i].colour, Vector4( tx2, ty2, 0, 0 ) ) ); // float-to-int, pixel coordinates
    array.AddVertex( QuadVertex( Point( static_cast<int>( x1 ), static_cast<int>( y2 ) ), state[i].depth,
                                 state[i].colour, Vector4( tx1, ty2, 0, 0 ) ) ); // float-to-int, pixel coordinates
  }
}

void SpriteBatch::AddQuad( const Nebulae::Point& upperLeft, const Nebulae::Point& lowerRight, const Colour& colour,
                           const SubTexture* texture, Real depth, Real rotation )
{
  GlyphState state( upperLeft, lowerRight );
  state.colour = colour;
  state.sub_texture = texture;
  state.depth = depth;
  state.rotation = rotation;

  AddQuad( &state, 1 );
}

void SpriteBatch::Draw()
{
  NE_ASSERT( m_renderDevice, "Null renderer passed to RenderWidget" );
  NE_ASSERT( m_material->GetPassCount() == 1, "Material is expected to have a single pass." );

  Pass* pass = m_material->GetPass( 0 );
  if ( nullptr == pass )
  {
    return;
  }

  const RenderSystem::WindowPtr window = m_renderDevice->GetWindow();
  NE_ASSERT( window, "Unable to retrieve the window object that the RenderDevice is bound to." );
  const Matrix4 projection = MakeScreenProjection( window->GetWidth(), window->GetHeight() );

  for ( auto& quad : m_quads )
  {
    VertexArray& array = quad.second;
    if ( array.GetUsed() == 0 )
    {
      continue;
    }

    NE_ASSERT( quad.first, "VertexList is not associated with a valid Texture" );

    // The vertices must be in the buffer before the stream that draws them is executed. The textures share one
    // buffer, so each one is uploaded and submitted in turn.
    if ( m_buffer )
    {
      m_buffer->WriteData( 0, MAX_VERTICES_PER_BUFFER * sizeof( QuadVertex ), array.vertices.data(), true );
    }

    UniformBinder uniforms;
    uniforms.Set( "projection", projection );
    uniforms.SetTexture( "diffuseTexture", quad.first, 0 );

    m_stream.Clear();
    WriteScreenDraw( m_stream, *pass, uniforms, m_buffer, m_inputLayout, sizeof( QuadVertex ), array.GetUsed() );
    m_renderDevice->ExecuteStream( m_stream );

    array.Clear();
  }
}
