/// @file BetaAnimatedMeshGL_test.cpp
/// Draws the BetaAnimatedMesh sample on the real OpenGL 3 renderer and checks pixels. It needs a display: use xvfb-run.

#include "gtest/gtest.h"

#include "Samples/BetaAnimatedMesh/mesh_scene.h"

#include <Includes/RenderSystem_OGL.h>
#include <Nebulae/Common/FileSystem/ManifestDiskFileDevice.h>
#include <Nebulae/Common/Platform/Platform.h>
#include <Nebulae/Common/Window/Window.h>

#include <GL/gl.h>

using namespace Nebulae;
using namespace Nebulae::BetaAnimatedMesh;

namespace
{

class BetaAnimatedMeshGL : public ::testing::Test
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
    ASSERT_TRUE( InitScene( m_renderer, *m_platform->GetFileSystem(), m_scene ) );
  }

  void Draw()
  {
    RenderStream stream;
    BuildSceneStream( m_scene, 0.0f, stream );
    m_renderer->Clear();
    m_renderer->ExecuteStream( stream );
    glFinish();
    ASSERT_EQ( static_cast<GLenum>( GL_NO_ERROR ), glGetError() );
  }

  static int Red( float x, float y ) { return Channel( x, y, 0 ); }

  /// One channel of a back buffer pixel, given in normalised device coordinates.
  static int Channel( float x, float y, int channel )
  {
    GLint viewport[4] = {};
    glGetIntegerv( GL_VIEWPORT, viewport );
    unsigned char pixel[4] = {};
    glReadBuffer( GL_BACK );
    glReadPixels( static_cast<int>( ( x + 1 ) * 0.5f * viewport[2] ),
                  static_cast<int>( ( y + 1 ) * 0.5f * viewport[3] ), 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, pixel );
    return pixel[channel];
  }

  // Declaration order gives the teardown order: the scene, then the renderer, window and platform.
  std::shared_ptr<Platform> m_platform;
  std::shared_ptr<Window> m_window;
  std::shared_ptr<RenderSystem_OGL> m_renderer;
  MeshScene m_scene;
};

// Pixel positions are for the rocket seen head on, with its nose up and the window towards the camera.
TEST_F( BetaAnimatedMeshGL, DrawsTheRocketLoadedFromGltf )
{
  Draw();

  EXPECT_EQ( 0, Red( 0.9f, 0.9f ) );
  EXPECT_EQ( 0, Red( -0.5f, 0.3f ) );
  // The nose takes its red from the top of the texture: red high, blue low, which also checks the channel order.
  EXPECT_GT( Red( 0.0f, 0.4f ), 80 );
  EXPECT_LT( Channel( 0.0f, 0.4f, 2 ), Red( 0.0f, 0.4f ) / 2 );
  // Further down the texture: the white body, then the blue band below it.
  EXPECT_GT( Channel( 0.0f, 0.0f, 1 ), 150 );
  EXPECT_GT( Channel( 0.0f, -0.1f, 2 ), Red( 0.0f, -0.1f ) * 2 );
  // The blue window, coloured by its base colour factor alone.
  EXPECT_GT( Channel( 0.0f, 0.085f, 2 ), Red( 0.0f, 0.085f ) + 60 );
}

TEST_F( BetaAnimatedMeshGL, ReleasesTheMeshBeforeTheRenderer )
{
  Draw();
  m_scene.mesh.reset();
  EXPECT_EQ( static_cast<GLenum>( GL_NO_ERROR ), glGetError() );
}

} // namespace
