
#include "SpriteBatch.h"

#include <Nebulae/Alpha/InputLayout/InputLayout.h>
#include <Nebulae/Alpha/InputLayout/VertexDeceleration.h>
#include <Nebulae/Alpha/RenderSystem/RenderSystem.h>
#include <Nebulae/Alpha/Shaders/HardwareShader.h>
#include <Nebulae/Alpha/Texture/SubTexture.h>
#include <Nebulae/Alpha/Texture/Texture.h>

#include <Nebulae/Beta/Material/Material.h>
#include <Nebulae/Beta/Overlay/ScreenDraw.h>

#include <algorithm>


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

    const RenderSystem::WindowPtr window = m_renderDevice->GetWindow();
    const int windowHeight = window->GetHeight();

    float w = Real( state[i].lowerRight.x ) - Real( state[i].upperLeft.x );
    float h = Real( state[i].lowerRight.y ) - Real( state[i].upperLeft.y );
    float x1 = Real( state[i].upperLeft.x );
    float y1 = Real( windowHeight ) - Real( state[i].lowerRight.y );
    float x2 = x1 + w;
    float y2 = y1 + h;

    const Point lower( static_cast<int>( x1 ), static_cast<int>( y1 ) ); // float-to-int, pixel coordinates
    const Point upper( static_cast<int>( x2 ), static_cast<int>( y2 ) ); // float-to-int, pixel coordinates

    const SubTexture& sprite = *state[i].sub_texture;
    AddVertices( { lower, Point( upper.x, lower.y ), Point( lower.x, upper.y ), upper }, state[i].colour,
                 sprite.GetTexture(), sprite.GetMinCoord(), sprite.GetMaxCoord(), state[i].depth );
  }
}

void SpriteBatch::AddQuad( const std::array<Point, 4>& corners, const Colour& colour, const Texture* texture,
                           const Vector2& minCoord, const Vector2& maxCoord )
{
  const int windowHeight = m_renderDevice->GetWindow()->GetHeight();
  const auto flip = [&]( const Point& point ) { return Point( point.x, windowHeight - point.y ); };

  // The corners arrive from the top: upper left, upper right, lower left, lower right.
  AddVertices( { flip( corners[2] ), flip( corners[3] ), flip( corners[0] ), flip( corners[1] ) }, colour, texture,
               minCoord, maxCoord, 0.0f );
}

void SpriteBatch::AddVertices( const std::array<Point, 4>& corners, const Colour& colour, const Texture* texture,
                               const Vector2& minCoord, const Vector2& maxCoord, Real depth )
{
  Point lower = corners[0];
  Point upper = corners[0];
  for ( const Point& corner : corners )
  {
    lower = Point( std::min( lower.x, corner.x ), std::min( lower.y, corner.y ) );
    upper = Point( std::max( upper.x, corner.x ), std::max( upper.y, corner.y ) );
  }

  Run& run = FindRun( texture, lower, upper );
  const auto addVertex = [&]( int corner, float u, float v )
  { run.vertices.emplace_back( corners[corner], depth, colour, Vector4( u, v, 0, 0 ) ); };
  addVertex( 0, minCoord.x, minCoord.y );
  addVertex( 1, maxCoord.x, minCoord.y );
  addVertex( 2, minCoord.x, maxCoord.y );
  addVertex( 1, maxCoord.x, minCoord.y );
  addVertex( 3, maxCoord.x, maxCoord.y );
  addVertex( 2, minCoord.x, maxCoord.y );
}

SpriteBatch::Run& SpriteBatch::FindRun( const Texture* texture, const Point& lower, const Point& upper )
{
  NE_ASSERT( texture, "Quad is not associated with a valid Texture" );

  const Point quadLower( std::min( lower.x, upper.x ), std::min( lower.y, upper.y ) );
  const Point quadUpper( std::max( lower.x, upper.x ), std::max( lower.y, upper.y ) );

  // Search from the newest run back. The quad may move past a run only if it does not overlap it.
  for ( auto run = m_runs.rbegin(); run != m_runs.rend(); ++run )
  {
    if ( run->texture == texture && run->vertices.size() + 6 <= MAX_VERTICES_PER_BUFFER )
    {
      run->lower = Point( std::min( run->lower.x, quadLower.x ), std::min( run->lower.y, quadLower.y ) );
      run->upper = Point( std::max( run->upper.x, quadUpper.x ), std::max( run->upper.y, quadUpper.y ) );
      return *run;
    }

    // Quads that only share an edge cover no common pixel.
    if ( quadLower.x < run->upper.x && run->lower.x < quadUpper.x && quadLower.y < run->upper.y &&
         run->lower.y < quadUpper.y )
    {
      break;
    }
  }

  m_runs.push_back( { texture, {}, quadLower, quadUpper } );
  return m_runs.back();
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

  for ( const Run& run : m_runs )
  {
    // The vertices must be in the buffer before the stream that draws them is executed. The runs share one buffer,
    // so each one is uploaded and submitted in turn.
    if ( m_buffer )
    {
      m_buffer->WriteData( 0, run.vertices.size() * sizeof( QuadVertex ), run.vertices.data(), true );
    }

    UniformBinder uniforms;
    uniforms.Set( "projection", projection );
    uniforms.SetTexture( "diffuseTexture", run.texture, 0 );

    m_stream.Clear();
    WriteScreenDraw( m_stream, *pass, uniforms, m_buffer, m_inputLayout, sizeof( QuadVertex ), run.vertices.size() );
    m_renderDevice->ExecuteStream( m_stream );
  }

  m_runs.clear();
}
