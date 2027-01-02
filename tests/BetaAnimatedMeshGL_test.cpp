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
    ASSERT_TRUE( InitScene( m_renderer, m_scene ) );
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

  /// The red channel of a back buffer pixel, given in normalised device coordinates.
  static int Red( float x, float y )
  {
    GLint viewport[4] = {};
    glGetIntegerv( GL_VIEWPORT, viewport );
    unsigned char pixel[4] = {};
    glReadBuffer( GL_BACK );
    glReadPixels( static_cast<int>( ( x + 1 ) * 0.5f * viewport[2] ),
                  static_cast<int>( ( y + 1 ) * 0.5f * viewport[3] ), 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, pixel );
    return pixel[0];
  }

  // Declaration order gives the teardown order: the scene, then the renderer, window and platform.
  std::shared_ptr<Platform> m_platform;
  std::shared_ptr<Window> m_window;
  std::shared_ptr<RenderSystem_OGL> m_renderer;
  MeshScene m_scene;
};

// Seen head on, the ring crosses the x axis at 0.36 and the y axis at 0.48 in device coordinates.
TEST_F( BetaAnimatedMeshGL, DrawsALitTorusWithItsHoleAndOutsideClear )
{
  Draw();

  EXPECT_EQ( 0, Red( 0.0f, 0.0f ) );
  EXPECT_EQ( 0, Red( 0.9f, 0.9f ) );
  // The surfaces facing the camera are well above the ambient level of about 35 that a back face would show.
  EXPECT_GT( Red( 0.36f, 0.0f ), 150 );
  EXPECT_GT( Red( -0.36f, 0.0f ), 150 );
  EXPECT_GT( Red( 0.0f, 0.48f ), 150 );
  // The light comes from above, so the outer slope at the top of the ring is brighter than the one at the bottom.
  EXPECT_GT( Red( 0.0f, 0.6f ), Red( 0.0f, -0.6f ) + 30 );
}

TEST_F( BetaAnimatedMeshGL, ReleasesTheMeshBeforeTheRenderer )
{
  Draw();
  m_scene.mesh.reset();
  EXPECT_EQ( static_cast<GLenum>( GL_NO_ERROR ), glGetError() );
}

} // namespace
