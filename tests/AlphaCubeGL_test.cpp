/// @file AlphaCubeGL_test.cpp
/// Draws the AlphaCube sample on the real OpenGL 3 renderer and checks pixels. It needs a display: use xvfb-run.

#include "gtest/gtest.h"

#include "Samples/AlphaCube/cube_resources.h"

#include <Includes/RenderSystem_OGL.h>
#include <Nebulae/Common/FileSystem/FileSystem.h>
#include <Nebulae/Common/FileSystem/ManifestDiskFileDevice.h>
#include <Nebulae/Common/Platform/Platform.h>
#include <Nebulae/Common/Window/Window.h>

#include <GL/gl.h>

#include <array>
#include <cstdio>
#include <cstdlib>
#include <memory>

using namespace Nebulae;
using namespace Nebulae::AlphaCube;

namespace
{

using Rgb = std::array<int, 3>;

constexpr Rgb Black{ 0, 0, 0 };
constexpr Rgb Red{ 255, 0, 0 };
constexpr Rgb Cyan{ 0, 255, 255 };
constexpr Rgb Green{ 0, 255, 0 };
constexpr Rgb Magenta{ 255, 0, 255 };
constexpr Rgb Blue{ 0, 0, 255 };
constexpr Rgb Yellow{ 255, 255, 0 };

/// The far cube's colour: the face colour at 60 percent.
constexpr Rgb Dim( const Rgb& c ) { return { c[0] * 3 / 5, c[1] * 3 / 5, c[2] * 3 / 5 }; }

constexpr float Quarter = 1.5707963f;

class AlphaCubeGL : public ::testing::Test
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

    ASSERT_TRUE( InitResources( m_renderer.get(), m_resources ) );

    GLint viewport[4] = {};
    glGetIntegerv( GL_VIEWPORT, viewport );
    m_width = viewport[2];
    m_height = viewport[3];
  }

  void Draw( const Angles& angles, bool depthTest = true )
  {
    const auto stream = BuildCubeStream( m_resources, angles, depthTest );
    ASSERT_TRUE( stream );
    m_renderer->Clear();
    m_renderer->ExecuteStream( *stream );
    glFinish();
    ASSERT_EQ( static_cast<GLenum>( GL_NO_ERROR ), glGetError() );
  }

  /// Checks a pixel of the back buffer, given in normalised device coordinates.
  void ExpectColour( const Rgb& expected, float x, float y ) const
  {
    unsigned char pixel[4] = {};
    glReadBuffer( GL_BACK );
    glReadPixels( static_cast<int>( ( x + 1 ) * 0.5f * m_width ), static_cast<int>( ( y + 1 ) * 0.5f * m_height ), 1, 1,
                  GL_RGBA, GL_UNSIGNED_BYTE, pixel );
    for ( int i = 0; i < 3; ++i )
    {
      EXPECT_NEAR( expected[i], pixel[i], 1 ) << "channel " << i << " at " << x << "," << y;
    }
  }

  // The near cube covers the middle. Only the far cube reaches height 0.39, and nothing reaches the corners.
  void ExpectFace( const Rgb& colour ) const
  {
    ExpectColour( colour, 0.0f, 0.0f );
    ExpectColour( colour, 0.1f, 0.2f );
    ExpectColour( colour, -0.1f, -0.2f );
    ExpectColour( Dim( colour ), 0.0f, 0.39f );
    ExpectColour( Dim( colour ), 0.0f, -0.39f );
    ExpectColour( Black, 0.9f, 0.9f );
  }

  // Declaration order gives the teardown order: renderer, then window, then platform.
  std::shared_ptr<Platform> m_platform;
  std::shared_ptr<Window> m_window;
  std::shared_ptr<RenderSystem_OGL> m_renderer;
  CubeResources m_resources;
  int m_width = 0;
  int m_height = 0;
};

TEST_F( AlphaCubeGL, EveryFaceIsIndexedAndWoundToFaceOutwards )
{
  const struct
  {
    Angles angles;
    Rgb colour;
  } views[] = {
    { { 0, 0 }, Red },          { { Quarter, 0 }, Magenta },  { { 2 * Quarter, 0 }, Cyan },
    { { 3 * Quarter, 0 }, Green }, { { 0, Quarter }, Blue }, { { 0, -Quarter }, Yellow },
  };
  for ( const auto& view : views )
  {
    SCOPED_TRACE( ::testing::Message() << "yaw " << view.angles.yaw << " pitch " << view.angles.pitch );
    Draw( view.angles );
    ExpectFace( view.colour );
  }
}

TEST_F( AlphaCubeGL, FixedStepFramesShowTheExpectedRotation )
{
  Draw( FixedStepAngles( 0 ) );
  ExpectFace( Red );

  // Half way through the quarter turn the middle edge separates the two visible faces.
  Draw( FixedStepAngles( 30 ) );
  ExpectColour( Magenta, -0.1f, 0.0f );
  ExpectColour( Red, 0.1f, 0.0f );

  Draw( FixedStepAngles( 60 ) );
  ExpectFace( Magenta );
}

TEST_F( AlphaCubeGL, OnlyTheDepthTestKeepsTheNearCubeInFront )
{
  Draw( {}, true );
  ExpectColour( Red, 0.0f, 0.0f );

  // The same draws without the test: the far cube, drawn second, paints over the near one.
  Draw( {}, false );
  ExpectColour( Dim( Red ), 0.0f, 0.0f );

  // Depth testing comes back with the next stream.
  Draw( {}, true );
  ExpectColour( Red, 0.0f, 0.0f );
}

TEST_F( AlphaCubeGL, PresentsTheRequestedFramesAndTearsDown )
{
  EXPECT_EQ( 3u, RunFrames( m_platform.get(), m_renderer.get(), m_resources, 3 ) );
  EXPECT_EQ( static_cast<GLenum>( GL_NO_ERROR ), glGetError() );

  m_renderer.reset();
  m_platform->DestroyWindow( m_window );
}

} // namespace
