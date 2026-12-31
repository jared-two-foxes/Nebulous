/// @file AlphaQuadGL_test.cpp
/// Runs the AlphaQuad sample's resources and render stream on the real OpenGL 3 renderer and checks pixels.
/// Nothing here is mocked, so it needs a display: use xvfb-run on a headless host.

#include "gtest/gtest.h"

#include "Samples/AlphaQuad/quad_resources.h"

#include <Includes/RenderSystem_OGL.h>
#include <Nebulae/Alpha/Texture/Texture.h>
#include <Nebulae/Common/FileSystem/FileSystem.h>
#include <Nebulae/Common/FileSystem/ManifestDiskFileDevice.h>
#include <Nebulae/Common/Platform/Platform.h>
#include <Nebulae/Common/Window/Window.h>

#include <GL/gl.h>

#include <array>
#include <cstdio>
#include <memory>

using namespace Nebulae;

namespace
{

using Rgba = std::array<int, 4>;

constexpr Rgba Black{ 0, 0, 0, 255 };
constexpr Rgba White{ 255, 255, 255, 255 };
constexpr Rgba Red{ 255, 0, 0, 255 };
constexpr Rgba Green{ 0, 255, 0, 255 };
constexpr Rgba Blue{ 0, 0, 255, 255 };

class AlphaQuadGL : public ::testing::Test
{
protected:
  void SetUp() override
  {
    m_platform = CreateAndInitiatePlatform();
    ASSERT_TRUE( m_platform && m_platform->Initiate() ) << "No usable display.";
    m_platform->GetFileSystem()->Mount( "disk", new ManifestDiskFileDevice( "" ) );

    m_window = m_platform->CreateApplicationWindow( 0, 0, 800, 600 );
    ASSERT_TRUE( m_window );
    m_window->Show();

    m_renderer = std::make_shared<RenderSystem_OGL>( m_platform->GetFileSystem(), m_window );
    ASSERT_TRUE( m_renderer->Initiate() );
    std::printf( "GL renderer: %s, version: %s\n", reinterpret_cast<const char*>( glGetString( GL_RENDERER ) ),
                 reinterpret_cast<const char*>( glGetString( GL_VERSION ) ) );

    m_renderer->SetOperationType( OT_TRIANGLES );
    ASSERT_TRUE( InitResources( m_renderer.get(), m_resources ) );

    GLint viewport[4] = {};
    glGetIntegerv( GL_VIEWPORT, viewport );
    m_width = viewport[2];
    m_height = viewport[3];
    ASSERT_GT( m_width, 3 );
    ASSERT_GT( m_height, 3 );
  }

  /// Draws one frame and leaves it in the back buffer for reading.
  void Draw( const RenderStream& stream )
  {
    m_renderer->Clear();
    m_renderer->ExecuteStream( stream );
    glFinish();
    ASSERT_EQ( static_cast<GLenum>( GL_NO_ERROR ), glGetError() );
  }

  /// Reads the back buffer. The origin is the bottom left corner.
  Rgba PixelAt( int x, int y ) const
  {
    unsigned char pixel[4] = {};
    glReadBuffer( GL_BACK );
    glPixelStorei( GL_PACK_ALIGNMENT, 1 );
    glReadPixels( x, y, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, pixel );
    return { pixel[0], pixel[1], pixel[2], pixel[3] };
  }

  /// Checks the four quadrants: at their centres, at the window corners and on both sides of the middle lines. Pure
  /// colours next to the boundaries show that the texture is sampled with nearest filtering.
  void ExpectQuadrants( const Rgba& bottomLeft, const Rgba& bottomRight, const Rgba& topLeft,
                        const Rgba& topRight ) const
  {
    const int w = m_width;
    const int h = m_height;
    for ( const int x : { 0, w / 4, w / 2 - 1 } )
    {
      for ( const int y : { 0, h / 4, h / 2 - 1 } )
      {
        EXPECT_EQ( bottomLeft, PixelAt( x, y ) ) << "bottom left at " << x << "," << y;
      }
      for ( const int y : { h / 2, 3 * h / 4, h - 1 } )
      {
        EXPECT_EQ( topLeft, PixelAt( x, y ) ) << "top left at " << x << "," << y;
      }
    }
    for ( const int x : { w / 2, 3 * w / 4, w - 1 } )
    {
      for ( const int y : { 0, h / 4, h / 2 - 1 } )
      {
        EXPECT_EQ( bottomRight, PixelAt( x, y ) ) << "bottom right at " << x << "," << y;
      }
      for ( const int y : { h / 2, 3 * h / 4, h - 1 } )
      {
        EXPECT_EQ( topRight, PixelAt( x, y ) ) << "top right at " << x << "," << y;
      }
    }
  }

  // Declaration order gives the teardown order: renderer, then window, then platform.
  std::shared_ptr<Platform> m_platform;
  std::shared_ptr<Window> m_window;
  std::shared_ptr<RenderSystem_OGL> m_renderer;
  QuadResources m_resources = {};
  int m_width = 0;
  int m_height = 0;
};

TEST_F( AlphaQuadGL, DrawsTheCheckerboardOverTheWholeWindow )
{
  Draw( BuildQuadStream( m_resources ) );

  ExpectQuadrants( White, Black, Black, White );
}

TEST_F( AlphaQuadGL, TexelRowsRunBottomToTopAndColumnsLeftToRight )
{
  // The checkerboard is symmetric, so replace its texels with four colours. Source bytes are BGRA; the first row
  // is the one at v = 0.
  unsigned char probe[16] = {
    0, 0, 255, 255, 0, 255, 0, 255,     // red, green
    255, 0, 0, 255, 255, 255, 255, 255, // blue, white
  };
  ASSERT_TRUE( m_resources.texture->LoadFromMemory( probe, 4, 4, 2, 2 ) );

  Draw( BuildQuadStream( m_resources ) );

  ExpectQuadrants( Red, Green, Blue, White );
}

TEST_F( AlphaQuadGL, PresentsTheRequestedFramesAndTearsDown )
{
  const RenderStream stream = BuildQuadStream( m_resources );

  EXPECT_EQ( 3u, RenderFrame( m_platform.get(), m_renderer.get(), stream, 3 ) );
  EXPECT_EQ( static_cast<GLenum>( GL_NO_ERROR ), glGetError() );

  m_renderer.reset();
  m_platform->DestroyWindow( m_window );
}

} // namespace
