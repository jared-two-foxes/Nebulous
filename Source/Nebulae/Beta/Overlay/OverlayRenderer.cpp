
#include "OverlayRenderer.h"

#include <Nebulae/Alpha/Alpha.h>
#include <Nebulae/Alpha/Buffer/HardwareBuffer.h>
#include <Nebulae/Alpha/InputLayout/InputLayout.h>
#include <Nebulae/Alpha/InputLayout/VertexDeceleration.h>
#include <Nebulae/Alpha/RenderSystem/RenderSystem.h>
#include <Nebulae/Alpha/Shaders/HardwareShader.h>
#include <Nebulae/Alpha/Texture/SubTexture.h>
#include <Nebulae/Alpha/Texture/Texture.h>


#include <Nebulae/Beta/Material/Material.h>
#include <Nebulae/Beta/Overlay/ScreenDraw.h>
#include <Nebulae/Beta/SpriteBatch/SpriteBatch.h>

using namespace Nebulae;

namespace
{
/// Untextured quads sample the centre of white.png: the image around it need not be white.
const Vector2 WhiteTexel( 0.5f, 0.5f );
} // namespace


const float g_fRectVertices[] = { 0.0f, 0.0f, 1.0f, 0.0f, 0.0, 1.0f, 1.0f, 0.0f, 1.0f, 1.0f, 0.0f, 1.0f };


OverlayRenderer::OverlayRenderer( RenderSystemPtr renderSystem, SpriteBatch* batcher )
  : m_renderDevice( renderSystem ), m_basicMaterial( nullptr ), m_complexMaterial( nullptr ), m_batcher( batcher )
{
}

bool OverlayRenderer::Init()
{
  NE_ASSERT( m_renderDevice, "Valid RenderDevice is not set for the OverlayRenderer Initiation function" );

  if ( !m_renderDevice || !m_renderDevice->IsInitialized() )
  {
    return false;
  }

  //
  // Setup the material for rendering gui components.
  //
  HardwareShader* vertexShader = m_renderDevice->FindShaderByName( "gui_quad_vs.glsl" );
  if ( nullptr == vertexShader )
  {
    vertexShader = m_renderDevice->CreateShader( "gui_quad_vs.glsl", VERTEX_SHADER );
  }
  HardwareShader* pixelShader = m_renderDevice->FindShaderByName( "gui_quad_fs.glsl" );
  if ( nullptr == pixelShader )
  {
    pixelShader = m_renderDevice->CreateShader( "gui_quad_fs.glsl", PIXEL_SHADER );
  }


  m_basicMaterial = new Material( "materials//gui_quad.material" );
  Pass* pass = m_basicMaterial->CreatePass();
  pass->SetVertexShader( vertexShader );
  pass->SetPixelShader( pixelShader );
  if ( !ReflectScreenPass( *m_renderDevice, *pass ) )
  {
    NE_LOG_WARN( "OverlayRenderer", "Failed to reflect the quad shaders; their uniforms will not be set." );
  }

  vertexShader = m_renderDevice->FindShaderByName( "gui_complex_quad_vs.glsl" );
  if ( nullptr == vertexShader )
  {
    vertexShader = m_renderDevice->CreateShader( "gui_complex_quad_vs.glsl", VERTEX_SHADER );
  }

  m_complexMaterial = new Material( "materials//gui_quad.material" );
  pass = m_complexMaterial->CreatePass();
  pass->SetVertexShader( vertexShader );
  pass->SetPixelShader( pixelShader );
  if ( !ReflectScreenPass( *m_renderDevice, *pass ) )
  {
    NE_LOG_WARN( "OverlayRenderer", "Failed to reflect the complex quad shaders; their uniforms will not be set." );
  }


  //
  // Create the buffers.
  //
  HardwareBuffer* pBuffer = m_renderDevice->FindBufferByName( "GuiVertexBuffer" );
  if ( pBuffer == nullptr )
  {
    pBuffer = m_renderDevice->CreateBuffer( "GuiVertexBuffer", HBU_STATIC_WRITE_ONLY, 12 * sizeof( float ), HBB_VERTEX,
                                            (void*)&g_fRectVertices[0] );
  }
  m_quadBuffer = pBuffer;

  pBuffer = m_renderDevice->FindBufferByName( "QuadBuffer" );
  if ( pBuffer == nullptr )
  {
    pBuffer = m_renderDevice->CreateBuffer( "QuadBuffer", HBU_DYNAMIC_WRITE_ONLY_DISCARDABLE, 12 * sizeof( float ),
                                            HBB_VERTEX, nullptr );
  }

  VertexDeceleration* pVertexDecl = new VertexDeceleration( 2 );
  pVertexDecl->AddElement( VET_FLOAT2, VES_POSITION, 0 );

  //
  // Attempt to grab the input layout
  //
  InputLayout* pInputLayout = m_renderDevice->FindInputLayoutByUsage( pVertexDecl, vertexShader );
  if ( pInputLayout == nullptr )
  {
    // Create the layout based upon the materials first pass.
    pInputLayout = m_renderDevice->CreateInputLayout( "BasicGuiLayout", pVertexDecl, vertexShader );
  }

  delete pVertexDecl;
  m_quadLayout = pInputLayout;

  return ( ( m_basicMaterial != nullptr ) && ( m_complexMaterial != nullptr ) && ( pBuffer != nullptr ) &&
           ( pInputLayout != nullptr ) );
}

void OverlayRenderer::DrawQuad( RenderSystemPtr renderer, const Nebulae::Point& upperLeft,
                                const Nebulae::Point& lowerRight, const Colour& colour, const SubTexture* subtexture,
                                float depth, float rotation ) const
{
  if ( m_batcher )
  {
    if ( subtexture )
    {
      m_batcher->AddQuad( upperLeft, lowerRight, colour, subtexture, depth, rotation );
    }
    else if ( renderer )
    {
      if ( const Texture* white = GetWhiteTexture( *renderer ) )
      {
        m_batcher->AddQuad( { upperLeft, Point( lowerRight.x, upperLeft.y ), Point( upperLeft.x, lowerRight.y ),
                              lowerRight },
                            colour, white, WhiteTexel, WhiteTexel );
      }
    }
  }
  else
  {
    NE_ASSERT( renderer, "Null renderer passed to RenderWidget" );
    NE_ASSERT( m_basicMaterial->GetPassCount() == 1, "Material is expected to have a single pass." );

    // Early out if renderer is not valid.
    if ( !renderer )
    {
      return;
    }

    Pass* pass = m_basicMaterial->GetPass( 0 );
    if ( nullptr == pass )
    {
      return;
    }

    const RenderSystem::WindowPtr window = renderer->GetWindow();
    const int windowHeight = window->GetHeight();
    const Real colourModifier = 1 / 255.f;
    const Vector2 windowOffset( Real( upperLeft.x ),
                                Real( windowHeight ) - Real( lowerRight.y ) ); //< ll position in render projection.
    const Vector2 size( Real( lowerRight.x ) - Real( upperLeft.x ), Real( lowerRight.y ) - Real( upperLeft.y ) );
    const Vector4 modifiedColour( colour.r * colourModifier, colour.g * colourModifier, colour.b * colourModifier,
                                  colour.a * colourModifier );
    Vector4 texCoord{ 0.0f, 0.0f, 1.0f, 1.0f };

    const Texture* texture = nullptr;

    if ( !subtexture )
    {
      texture = GetWhiteTexture( *renderer );
      texCoord = Vector4( WhiteTexel.x, WhiteTexel.y, WhiteTexel.x, WhiteTexel.y );
    }
    else
    {
      texture = subtexture->GetTexture();

      Vector2 minCoord = subtexture->GetMinCoord();
      Vector2 maxCoord = subtexture->GetMaxCoord();

      texCoord[0] = minCoord.x;
      texCoord[1] = minCoord.y;
      texCoord[2] = maxCoord.x;
      texCoord[3] = maxCoord.y;
    }

    UniformBinder uniforms;
    uniforms.Set( "projection", MakeScreenProjection( window->GetWidth(), windowHeight ) );
    uniforms.Set( "offset", windowOffset );
    uniforms.Set( "size", size );
    uniforms.Set( "angle", rotation );
    uniforms.Set( "colour", modifiedColour );
    uniforms.SetTexture( "diffuseTexture", texture, 0 );
    uniforms.Set( "texcoord", texCoord );
    uniforms.Set( "depth", depth );

    m_stream.Clear();
    WriteScreenDraw( m_stream, *pass, uniforms, m_quadBuffer, m_quadLayout, 2 * sizeof( float ), 6 );
    renderer->ExecuteStream( m_stream );
  }
}

void OverlayRenderer::DrawComplexQuad( RenderSystemPtr renderer, const Nebulae::Point& ul, const Nebulae::Point& ur,
                                       const Nebulae::Point& ll, const Nebulae::Point& lr, const Colour& colour,
                                       const SubTexture* subtexture, float depth, float /*rotation*/ ) const
{
  // Early out if renderer is not valid.
  NE_ASSERT( renderer, "Null renderer passed to RenderWidget" );

  if ( !renderer )
  {
    return;
  }

  // With a batcher the quad joins the batch, so that it stacks with the other quads in call order.
  if ( m_batcher )
  {
    const Texture* texture = subtexture ? subtexture->GetTexture() : GetWhiteTexture( *renderer );
    if ( texture )
    {
      m_batcher->AddQuad( { ul, ur, ll, lr }, colour, texture, subtexture ? subtexture->GetMinCoord() : WhiteTexel,
                          subtexture ? subtexture->GetMaxCoord() : WhiteTexel );
    }
    return;
  }

  const RenderSystem::WindowPtr window = renderer->GetWindow();
  const int32 windowHeight = window->GetHeight();

  const Nebulae::Point ul_( ul.x, windowHeight - ul.y );
  const Nebulae::Point ur_( ur.x, windowHeight - ur.y );
  const Nebulae::Point ll_( ll.x, windowHeight - ll.y );
  const Nebulae::Point lr_( lr.x, windowHeight - lr.y );


  //
  // Bind the material pass.
  //
  NE_ASSERT( m_complexMaterial->GetPassCount() == 1, "Invalid number of passes found?" );
  NE_ASSERT( m_complexMaterial->GetPass( 0 ) != NULL, "Unable to find a pass for binding?" );

  Pass* pass = m_complexMaterial->GetPass( 0 );
  if ( nullptr == pass )
  {
    return;
  }

  const Real colourModifier = 1 / 255.f;
  const Vector4 modifiedColour( colour.r * colourModifier, colour.g * colourModifier, colour.b * colourModifier,
                                colour.a * colourModifier );
  const Vector4 leftCoords( Real( ll_.x ), Real( ll_.y ), Real( ul_.x ), Real( ul_.y ) );
  const Vector4 rightCoords( Real( lr_.x ), Real( lr_.y ), Real( ur_.x ), Real( ur_.y ) );
  Vector4 texCoords( 0, 0, 1.0f, 1.0f );


  const Texture* pTexture = nullptr;

  if ( !subtexture )
  {
    pTexture = GetWhiteTexture( *renderer );
    texCoords = Vector4( WhiteTexel.x, WhiteTexel.y, WhiteTexel.x, WhiteTexel.y );
  }
  else
  {
    pTexture = subtexture->GetTexture();

    Vector2 minCoord = subtexture->GetMinCoord();
    Vector2 maxCoord = subtexture->GetMaxCoord();

    texCoords[0] = minCoord.x;
    texCoords[1] = minCoord.y;
    texCoords[2] = maxCoord.x;
    texCoords[3] = maxCoord.y;
  }

  UniformBinder uniforms;
  uniforms.Set( "projection", MakeScreenProjection( window->GetWidth(), windowHeight ) );
  uniforms.Set( "left", leftCoords );
  uniforms.Set( "right", rightCoords );
  uniforms.Set( "colour", modifiedColour );
  uniforms.SetTexture( "diffuseTexture", pTexture, 0 );
  uniforms.Set( "texcoord", texCoords );
  uniforms.Set( "depth", depth );

  m_stream.Clear();
  WriteScreenDraw( m_stream, *pass, uniforms, m_quadBuffer, m_quadLayout, 2 * sizeof( float ), 6 );
  renderer->ExecuteStream( m_stream );
}

const Texture* OverlayRenderer::GetWhiteTexture( RenderSystem& renderer ) const
{
  if ( !m_whiteTexture )
  {
    m_whiteTexture = renderer.FindTextureByName( "white.png" );
  }
  if ( !m_whiteTexture )
  {
    m_whiteTexture = renderer.CreateTexture( "white.png" );
  }
  return m_whiteTexture;
}

void OverlayRenderer::Rectangle( RenderSystemPtr renderer, Nebulae::Point ul, Nebulae::Point lr, Colour colour,
                                 Colour borderColour1, Colour borderColour2, uint32 bevelThick, bool bevelLeft,
                                 bool bevelTop, bool bevelRight, bool bevelBottom ) const
{
  int inner_x1 = ul.x + ( bevelLeft ? static_cast<int>( bevelThick ) : 0 );
  int inner_y1 = ul.y + ( bevelTop ? static_cast<int>( bevelThick ) : 0 );
  int inner_x2 = lr.x - ( bevelRight ? static_cast<int>( bevelThick ) : 0 );
  int inner_y2 = lr.y - ( bevelBottom ? static_cast<int>( bevelThick ) : 0 );

  const Nebulae::Point ur( lr.x, ul.y );
  const Nebulae::Point ll( ul.x, lr.y );

  const Nebulae::Point inner_ul( inner_x1, inner_y1 );
  const Nebulae::Point inner_ur( inner_x2, inner_y1 );
  const Nebulae::Point inner_ll( inner_x1, inner_y2 );
  const Nebulae::Point inner_lr( inner_x2, inner_y2 );

  // draw beveled edges
  if ( bevelThick && ( borderColour1 != CLR_ZERO || borderColour2 != CLR_ZERO ) )
  {
    DrawComplexQuad( renderer, ul, ur, inner_ul, inner_ur, borderColour1 );
    DrawComplexQuad( renderer, ul, inner_ul, ll, inner_ll, borderColour1 );
    DrawComplexQuad( renderer, inner_ll, inner_lr, ll, lr, borderColour2 );
    DrawComplexQuad( renderer, inner_ur, ur, inner_lr, lr, borderColour2 );
  }

  // draw interior of rectangle
  DrawQuad( renderer, inner_ul, inner_lr, colour );
}

void OverlayRenderer::BeginScissorClipping( Point ul, Point lr )
{
  // Batched quads are drawn later, so the ones queued so far must be drawn before the clip rectangle takes effect.
  if ( m_batcher )
  {
    m_batcher->Draw();
  }
  m_renderDevice->BeginScissorClipping( ul, lr );
}

void OverlayRenderer::EndScissorClipping()
{
  // Likewise, the clipped quads must be drawn while the clip rectangle is still in place.
  if ( m_batcher )
  {
    m_batcher->Draw();
  }
  m_renderDevice->EndScissorClipping();
}

void OverlayRenderer::FlatRectangle( Point ul, Point lr, Colour color, Colour borderColor, uint32 borderThick ) const
{
  Rectangle( m_renderDevice, ul, lr, color, borderColor, borderColor, borderThick, true, true, true, true );
}

void OverlayRenderer::BeveledRectangle( Point ul, Point lr, Colour color, Colour borderColor, bool up,
                                        uint32 bevelThick, bool bevelLeft, bool bevelTop, bool bevelRight,
                                        bool bevelBottom ) const
{
  Rectangle( m_renderDevice, ul, lr, color, ( up ? GetLightColour( borderColor ) : GetDarkColour( borderColor ) ),
             ( up ? GetDarkColour( borderColor ) : GetLightColour( borderColor ) ), bevelThick, bevelLeft, bevelTop,
             bevelRight, bevelBottom );
}

Colour OverlayRenderer::GetLightColour( Colour clr ) const
{
  const double scale_factor = 2.0; // factor by which the color is lightened
  Colour retval = clr;
  retval.r = static_cast<unsigned char>(
    std::min( static_cast<int>( retval.r * scale_factor ), 255 ) ); // int-to-uchar, clamped to [0,255]
  retval.g = static_cast<unsigned char>(
    std::min( static_cast<int>( retval.g * scale_factor ), 255 ) ); // int-to-uchar, clamped to [0,255]
  retval.b = static_cast<unsigned char>(
    std::min( static_cast<int>( retval.b * scale_factor ), 255 ) ); // int-to-uchar, clamped to [0,255]
  return retval;
}

Colour OverlayRenderer::GetDarkColour( Colour clr ) const
{
  const double scale_factor = 2.0; // factor by which the color is darkened
  Colour retval = clr;
  retval.r =
    static_cast<unsigned char>( static_cast<int>( retval.r / scale_factor ) ); // int-to-uchar, result is in [0,127]
  retval.g =
    static_cast<unsigned char>( static_cast<int>( retval.g / scale_factor ) ); // int-to-uchar, result is in [0,127]
  retval.b =
    static_cast<unsigned char>( static_cast<int>( retval.b / scale_factor ) ); // int-to-uchar, result is in [0,127]
  return retval;
}

Colour OverlayRenderer::GetDisabledColour( Colour clr ) const
{
  Colour retval = clr;
  const double gray_factor = 0.75; // amount to move clr in the direction of gray
  retval.r = static_cast<unsigned char>(
    static_cast<int>( retval.r + ( CLR_GRAY.r - retval.r ) * gray_factor ) ); // int-to-uchar, result is in [0,255]
  retval.g = static_cast<unsigned char>(
    static_cast<int>( retval.g + ( CLR_GRAY.g - retval.g ) * gray_factor ) ); // int-to-uchar, result is in [0,255]
  retval.b = static_cast<unsigned char>(
    static_cast<int>( retval.b + ( CLR_GRAY.b - retval.b ) * gray_factor ) ); // int-to-uchar, result is in [0,255]
  return retval;
}
