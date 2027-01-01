/// @file ScreenStreamGL_test.cpp
/// Draws overlay quads, a sprite batch and a compiled scene stream on the real OpenGL 3 renderer and checks pixels.
/// It needs a display: use xvfb-run.

#include "gtest/gtest.h"

#include <Includes/RenderSystem_OGL.h>
#include <Nebulae/Alpha/Buffer/HardwareBuffer.h>
#include <Nebulae/Alpha/InputLayout/InputLayout.h>
#include <Nebulae/Alpha/InputLayout/VertexDeceleration.h>
#include <Nebulae/Alpha/Shaders/HardwareShader.h>
#include <Nebulae/Alpha/Texture/SubTexture.h>
#include <Nebulae/Alpha/Texture/Texture.h>
#include <Nebulae/Beta/Material/Pass.h>
#include <Nebulae/Beta/Overlay/OverlayRenderer.h>
#include <Nebulae/Beta/RenderQueue/StreamCompiler.h>
#include <Nebulae/Beta/SpriteBatch/SpriteBatch.h>
#include <Nebulae/Common/FileSystem/DiskFileDevice.h>
#include <Nebulae/Common/FileSystem/FileSystem.h>
#include <Nebulae/Common/Platform/Platform.h>
#include <Nebulae/Common/Window/Window.h>

#include <GL/gl.h>

#include <array>
#include <cstdio>
#include <memory>
#include <utility>

using namespace Nebulae;

namespace
{

using Rgb = std::array<int, 3>;

constexpr Rgb Blue{ 0, 0, 255 };
constexpr Rgb Red{ 255, 0, 0 };
constexpr Rgb Green{ 0, 255, 0 };

class ScreenStreamGL : public ::testing::Test
{
protected:
  void SetUp() override
  {
    m_platform = CreateAndInitiatePlatform();
    ASSERT_TRUE( m_platform && m_platform->Initiate() ) << "No usable display.";
    m_platform->GetFileSystem()->Mount( "disk", new DiskFileDevice( "../../tests/Assets" ) );

    m_window = m_platform->CreateApplicationWindow( 0, 0, 800, 600 );
    ASSERT_TRUE( m_window );
    m_window->Show();

    m_renderer = std::make_shared<RenderSystem_OGL>( m_platform->GetFileSystem(), m_window );
    ASSERT_TRUE( m_renderer->Initiate() );
    std::printf( "GL renderer: %s, version: %s\n", reinterpret_cast<const char*>( glGetString( GL_RENDERER ) ),
                 reinterpret_cast<const char*>( glGetString( GL_VERSION ) ) );

    m_renderer->SetClearColour( 0.0f, 0.0f, 1.0f, 1.0f );
    m_renderer->SetDepthTest( false );
  }

  /// Checks a pixel of the back buffer, given in window pixels from the top left, as the GUI measures them.
  void ExpectColour( const Rgb& expected, int x, int y ) const
  {
    unsigned char pixel[4] = {};
    glReadBuffer( GL_BACK );
    glReadPixels( x, m_window->GetHeight() - 1 - y, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, pixel );
    for ( int i = 0; i < 3; ++i )
    {
      EXPECT_NEAR( expected[i], pixel[i], 1 ) << "channel " << i << " at " << x << "," << y;
    }
  }

  /// Checks that a red quad covers a pixel. The test texture is not white at its edges, so only the channel that the
  /// blue background would leave behind is checked.
  void ExpectCovered( int x, int y ) const
  {
    unsigned char pixel[4] = {};
    glReadBuffer( GL_BACK );
    glReadPixels( x, m_window->GetHeight() - 1 - y, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, pixel );
    EXPECT_EQ( 0, pixel[2] ) << "at " << x << "," << y;
  }

  /// Reads a pixel of the back buffer, given in window pixels from the top left.
  Rgb ReadColour( int x, int y ) const
  {
    unsigned char pixel[4] = {};
    glReadBuffer( GL_BACK );
    glReadPixels( x, m_window->GetHeight() - 1 - y, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, pixel );
    return Rgb{ pixel[0], pixel[1], pixel[2] };
  }

  // Declaration order gives the teardown order: renderer, then window, then platform.
  std::shared_ptr<Platform> m_platform;
  std::shared_ptr<Window> m_window;
  std::shared_ptr<RenderSystem_OGL> m_renderer;
};

TEST_F( ScreenStreamGL, OverlayRectangleCoversItsPixels )
{
  OverlayRenderer overlay( m_renderer, nullptr );
  ASSERT_TRUE( overlay.Init() );
  m_renderer->Clear();

  overlay.FlatRectangle( Point( 100, 50 ), Point( 300, 200 ), Colour( 255, 0, 0, 255 ), CLR_ZERO, 0 );
  glFinish();
  ASSERT_EQ( static_cast<GLenum>( GL_NO_ERROR ), glGetError() );

  ExpectColour( Red, 200, 125 );
  ExpectCovered( 101, 51 );
  ExpectCovered( 298, 198 );
  ExpectColour( Blue, 98, 51 );
  ExpectColour( Blue, 101, 202 );

  // Drawing leaves the application's clear colour alone.
  m_renderer->Clear();
  glFinish();
  ExpectColour( Blue, 200, 125 );
}

TEST_F( ScreenStreamGL, FlatBorderSurroundsTheInterior )
{
  OverlayRenderer overlay( m_renderer, nullptr );
  ASSERT_TRUE( overlay.Init() );
  m_renderer->Clear();

  overlay.FlatRectangle( Point( 100, 100 ), Point( 300, 200 ), Colour( 0, 255, 0, 255 ), Colour( 255, 0, 0, 255 ), 10 );
  glFinish();
  ASSERT_EQ( static_cast<GLenum>( GL_NO_ERROR ), glGetError() );

  // Top, bottom, left and right edges. The test texture shades them, so red is only required to dominate.
  for ( const auto& [x, y] : { std::pair{ 200, 105 }, { 200, 195 }, { 105, 150 }, { 295, 150 } } )
  {
    const Rgb pixel = ReadColour( x, y );
    EXPECT_GT( pixel[0], 100 ) << "at " << x << "," << y;
    EXPECT_EQ( 0, pixel[1] ) << "at " << x << "," << y;
    EXPECT_EQ( 0, pixel[2] ) << "at " << x << "," << y;
  }
  EXPECT_EQ( 0, ReadColour( 200, 150 )[0] );
  EXPECT_GT( ReadColour( 200, 150 )[1], 100 );
  ExpectColour( Blue, 200, 97 );
  ExpectColour( Blue, 303, 150 );
}

TEST_F( ScreenStreamGL, RaisedBevelIsLightAboveAndDarkBelow )
{
  OverlayRenderer overlay( m_renderer, nullptr );
  ASSERT_TRUE( overlay.Init() );
  m_renderer->Clear();

  overlay.BeveledRectangle( Point( 100, 100 ), Point( 300, 200 ), Colour( 255, 0, 0, 255 ), Colour( 0, 100, 0, 255 ),
                            true, 10 );
  glFinish();
  ASSERT_EQ( static_cast<GLenum>( GL_NO_ERROR ), glGetError() );

  // The light colour has green 200 and the dark one 50, before the test texture shades them.
  for ( const auto& [x, y] : { std::pair{ 200, 105 }, { 105, 150 } } )
  {
    const Rgb pixel = ReadColour( x, y );
    EXPECT_GT( pixel[1], 100 ) << "at " << x << "," << y;
    EXPECT_EQ( 0, pixel[2] ) << "at " << x << "," << y;
  }
  for ( const auto& [x, y] : { std::pair{ 200, 195 }, { 295, 150 } } )
  {
    const Rgb pixel = ReadColour( x, y );
    EXPECT_GT( pixel[1], 20 ) << "at " << x << "," << y;
    EXPECT_LT( pixel[1], 60 ) << "at " << x << "," << y;
    EXPECT_EQ( 0, pixel[2] ) << "at " << x << "," << y;
  }
}

TEST_F( ScreenStreamGL, CompiledSceneStreamKeepsTheClearColour )
{
  HardwareShader* vertexShader = m_renderer->CreateShader( "batch_vs.glsl", VERTEX_SHADER );
  HardwareShader* pixelShader = m_renderer->CreateShader( "batch_fs.glsl", PIXEL_SHADER );
  ASSERT_TRUE( vertexShader && vertexShader->IsLoaded() && pixelShader && pixelShader->IsLoaded() );

  Pass pass;
  pass.SetVertexShader( vertexShader );
  pass.SetPixelShader( pixelShader );

  VertexDeceleration declaration( 1 );
  declaration.AddElement( VET_FLOAT4, VES_POSITION, 0 );
  float vertices[12] = {};

  DrawItem item;
  item.pass = &pass;
  item.inputLayout = m_renderer->CreateInputLayout( "SceneLayout", &declaration, vertexShader );
  item.geometry.m_vertexBuffer = m_renderer->CreateBuffer( "SceneBuffer", HBU_STATIC_WRITE_ONLY, sizeof( vertices ),
                                                           HBB_VERTEX, vertices );
  item.geometry.m_vertexDeceleration = &declaration;
  item.geometry.m_vertexCount = 3;
  ASSERT_TRUE( item.IsDrawable() );

  RenderQueue queue;
  queue.Add( item );
  RenderStream stream;
  StreamCompiler compiler;
  compiler.Compile( queue, nullptr, stream );
  m_renderer->ExecuteStream( stream );

  m_renderer->Clear();
  glFinish();
  ASSERT_EQ( static_cast<GLenum>( GL_NO_ERROR ), glGetError() );

  ExpectColour( Blue, 400, 300 );
}

TEST_F( ScreenStreamGL, SpriteBatchDrawsEveryTexture )
{
  SpriteBatch batcher( m_renderer );
  ASSERT_TRUE( batcher.Init() );
  Texture* white = m_renderer->CreateTexture( "white.png" );
  Texture* gradient = m_renderer->CreateTexture( "gradient.png" );
  ASSERT_TRUE( white && gradient );
  const SubTexture whiteSprite( white );
  const SubTexture gradientSprite( gradient );
  m_renderer->Clear();

  batcher.AddQuad( Point( 100, 50 ), Point( 200, 150 ), Colour( 255, 0, 0, 255 ), &whiteSprite );
  batcher.AddQuad( Point( 400, 300 ), Point( 500, 400 ), Colour( 0, 255, 0, 255 ), &whiteSprite );
  batcher.AddQuad( Point( 600, 450 ), Point( 700, 550 ), Colour( 0, 0, 0, 255 ), &gradientSprite );
  batcher.Draw();
  glFinish();
  ASSERT_EQ( static_cast<GLenum>( GL_NO_ERROR ), glGetError() );

  ExpectColour( Red, 150, 100 );
  ExpectColour( Green, 450, 350 );
  ExpectColour( Rgb{ 0, 0, 0 }, 650, 500 );
  ExpectColour( Blue, 300, 225 );
}

TEST_F( ScreenStreamGL, SpriteBatchStacksOverlappingTexturesInCallOrder )
{
  SpriteBatch batcher( m_renderer );
  ASSERT_TRUE( batcher.Init() );
  Texture* white = m_renderer->CreateTexture( "white.png" );
  Texture* gradient = m_renderer->CreateTexture( "gradient.png" );
  ASSERT_TRUE( white && gradient );
  const SubTexture whiteSprite( white );
  const SubTexture gradientSprite( gradient );
  m_renderer->Clear();

  // A black tint makes the gradient draw black. The two stacks use the textures in opposite orders.
  batcher.AddQuad( Point( 100, 100 ), Point( 200, 200 ), Colour( 255, 0, 0, 255 ), &whiteSprite );
  batcher.AddQuad( Point( 100, 100 ), Point( 200, 200 ), Colour( 0, 0, 0, 255 ), &gradientSprite );
  batcher.AddQuad( Point( 300, 100 ), Point( 400, 200 ), Colour( 0, 0, 0, 255 ), &gradientSprite );
  batcher.AddQuad( Point( 300, 100 ), Point( 400, 200 ), Colour( 0, 255, 0, 255 ), &whiteSprite );
  batcher.Draw();
  glFinish();
  ASSERT_EQ( static_cast<GLenum>( GL_NO_ERROR ), glGetError() );

  ExpectColour( Rgb{ 0, 0, 0 }, 150, 150 );
  ExpectColour( Green, 350, 150 );
}

} // namespace
