/// @file BetaAnimatedMeshGL_test.cpp
/// Draws the BetaAnimatedMesh sample on the real OpenGL 3 renderer and checks pixels. It needs a display: use xvfb-run.

#include "gtest/gtest.h"

#include "Samples/BetaAnimatedMesh/mesh_scene.h"

#include <Includes/RenderSystem_OGL.h>
#include <Nebulae/Alpha/Shaders/HardwareShader.h>
#include <Nebulae/Alpha/Shaders/ParameterBlock.h>
#include <Nebulae/Beta/Material/Material.h>
#include <Nebulae/Beta/Material/Pass.h>
#include <Nebulae/Beta/RenderQueue/DrawItemList.h>
#include <Nebulae/Beta/RenderQueue/StreamCompiler.h>
#include <Nebulae/Common/FileSystem/ManifestDiskFileDevice.h>
#include <Nebulae/Common/Platform/Platform.h>
#include <Nebulae/Common/Window/Window.h>

#include <GL/gl.h>

#include <cstdlib>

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
    Execute( stream );
  }

  void Execute( const RenderStream& stream )
  {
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

// The rocket stands to the right of the character, head on, with its nose up and the window towards the camera.  One
// channel of the pixel showing the point at height y and depth z in the middle of the rocket model, as the sample
// places and views it.
int OnRocket( const Camera& camera, float y, float z, int channel )
{
  const Vector4 point( 1.6f, -0.55f + 0.55f * y, 0.55f * z, 1.0f );
  const Vector4 clip = camera.GetProjectionMatrix() * ( camera.GetViewMatrix() * point );
  GLint viewport[4] = {};
  glGetIntegerv( GL_VIEWPORT, viewport );
  unsigned char pixel[4] = {};
  glReadBuffer( GL_BACK );
  glReadPixels( static_cast<int>( ( clip.x / clip.w + 1 ) * 0.5f * viewport[2] ),
                static_cast<int>( ( clip.y / clip.w + 1 ) * 0.5f * viewport[3] ), 1, 1, GL_RGBA, GL_UNSIGNED_BYTE,
                pixel );
  return pixel[channel];
}

TEST_F( BetaAnimatedMeshGL, DrawsTheRocketLoadedFromGltf )
{
  Draw();
  const auto at = [this]( float y, float z, int channel ) { return OnRocket( m_scene.camera, y, z, channel ); };

  EXPECT_EQ( 0, Red( 0.9f, 0.9f ) );
  // The nose takes its red from the top of the texture: red high, blue low, which also checks the channel order.
  EXPECT_GT( at( 0.95f, 0.25f, 0 ), 80 );
  EXPECT_LT( at( 0.95f, 0.25f, 2 ), at( 0.95f, 0.25f, 0 ) / 2 );
  // Further down the texture: the white body, then the blue band below it.
  EXPECT_GT( at( -0.02f, 0.45f, 1 ), 150 );
  EXPECT_GT( at( -0.2f, 0.45f, 2 ), at( -0.2f, 0.45f, 0 ) * 2 );
  // The blue window, coloured by its base colour factor alone.
  EXPECT_GT( at( 0.17f, 0.48f, 2 ), at( 0.17f, 0.48f, 0 ) + 60 );
}

TEST_F( BetaAnimatedMeshGL, DrawsTheCharacterAndMovesItAsTheAnimationPlays )
{
  // The wooden chest in the middle, and where the waving arm is raised at the start.
  Draw();
  EXPECT_GT( Red( 0.0f, 0.05f ), Channel( 0.0f, 0.05f, 2 ) + 40 );
  const auto picture = []
  {
    std::vector<int> reds;
    for ( float y = -0.5f; y < 0.6f; y += 0.02f )
    {
      for ( float x = -0.35f; x < 0.35f; x += 0.02f )
      {
        reds.push_back( Red( x, y ) );
      }
    }
    return reds;
  };
  const std::vector<int> before = picture();

  m_scene.player->Advance( 0.25f );
  Draw();
  const std::vector<int> after = picture();
  int changed = 0;
  for ( std::size_t i = 0; i < before.size(); ++i )
  {
    changed += std::abs( before[i] - after[i] ) > 40 ? 1 : 0;
  }
  EXPECT_GT( changed, 40 );
}

// Two instances of one square, posed apart and emitted together, with the square's top bent by its second joint.
TEST_F( BetaAnimatedMeshGL, SkinsEachInstanceToItsOwnPose )
{
  HardwareShader* vertexShader = m_renderer->CreateShader( "skinned_vs.glsl", VERTEX_SHADER );
  HardwareShader* pixelShader = m_renderer->CreateShader( "lit_ps.glsl", PIXEL_SHADER );
  ASSERT_TRUE( vertexShader && pixelShader );
  auto material = std::make_shared<Material>( "bent" );
  Pass* pass = material->CreatePass();
  pass->SetVertexShader( vertexShader );
  pass->SetPixelShader( pixelShader );
  m_renderer->SetShaders( vertexShader, pixelShader );
  material->RefreshUniformSchemas( m_renderer.get() );

  ParameterLayout layout;
  const auto baseColor = layout.Add<Vector4>( "baseColor" );
  const auto textured = layout.Add<float>( "textured" );
  auto block = ParameterBlock::Create( layout );
  ASSERT_TRUE( block && baseColor && textured );
  ASSERT_TRUE( block->Set( *baseColor, Vector4( 1.0f, 1.0f, 1.0f, 1.0f ) ) );
  ASSERT_TRUE( block->Set( *textured, 0.0f ) );

  const std::vector<MeshVertex> square = { { { -0.4f, -0.4f, 0 }, { 0, 0, 1 }, { 0, 0 } },
                                           { { 0.4f, -0.4f, 0 }, { 0, 0, 1 }, { 1, 0 } },
                                           { { 0.4f, 0.4f, 0 }, { 0, 0, 1 }, { 1, 1 } },
                                           { { -0.4f, 0.4f, 0 }, { 0, 0, 1 }, { 0, 1 } } };
  const std::vector<MeshSkinWeights> skin = { { { 0, 0, 0, 0 }, { 1, 0, 0, 0 } },
                                              { { 0, 0, 0, 0 }, { 1, 0, 0, 0 } },
                                              { { 1, 0, 0, 0 }, { 1, 0, 0, 0 } },
                                              { { 1, 0, 0, 0 }, { 1, 0, 0, 0 } } };
  const std::vector<uint16> indices = { 0, 1, 2, 2, 3, 0 };
  Mesh mesh( m_renderer );
  ASSERT_TRUE( mesh.AddSkinnedSubMesh( square, skin, indices, material, std::move( *block ).Snapshot() ) );

  // The first stands at the left with its top pushed up; the second at the right, as bound.
  const auto palette = []( float x, float lift )
  {
    return std::make_shared<const std::vector<Matrix4>>(
      std::vector<Matrix4>{ MatrixMakeTranslation( x, 0, 0 ), MatrixMakeTranslation( x, lift, 0 ) } );
  };
  DrawItemList items;
  mesh.EmitDrawItems( items, Matrix4::Identity, 0, palette( -1.5f, 1.0f ) );
  mesh.EmitDrawItems( items, Matrix4::Identity, 0, palette( 1.5f, 0.0f ) );
  RenderStream stream;
  StreamCompiler().Compile( items, &m_scene.camera, stream );
  Execute( stream );

  // The squares are centred half way to each side, and reach 0.17 above the middle until lifted.
  EXPECT_EQ( 0, Red( 0.0f, 0.0f ) );
  EXPECT_GT( Red( -0.49f, 0.0f ), 80 );
  EXPECT_GT( Red( 0.49f, 0.0f ), 80 );
  EXPECT_GT( Red( -0.49f, 0.45f ), 80 );
  EXPECT_EQ( 0, Red( 0.49f, 0.45f ) );
}

TEST_F( BetaAnimatedMeshGL, ReleasesTheMeshesBeforeTheRenderer )
{
  Draw();
  m_scene.character.reset();
  m_scene.rocket.reset();
  EXPECT_EQ( static_cast<GLenum>( GL_NO_ERROR ), glGetError() );
}

} // namespace
