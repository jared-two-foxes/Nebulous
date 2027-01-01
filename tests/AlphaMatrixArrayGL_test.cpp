/// @file AlphaMatrixArrayGL_test.cpp
/// Matrix array reflection and upload on the real OpenGL 3 renderer, checked by reading pixels.
/// Nothing is mocked, so it needs a display: use xvfb-run on a headless host.

#include "gtest/gtest.h"

#include <Includes/RenderSystem_OGL.h>
#include <Nebulae/Alpha/Buffer/HardwareBuffer.h>
#include <Nebulae/Alpha/InputLayout/InputLayout.h>
#include <Nebulae/Alpha/InputLayout/VertexDeceleration.h>
#include <Nebulae/Alpha/Shaders/HardwareShader.h>
#include <Nebulae/Alpha/Shaders/UniformBinder.h>
#include <Nebulae/Common/FileSystem/FileSystem.h>
#include <Nebulae/Common/FileSystem/ManifestDiskFileDevice.h>
#include <Nebulae/Common/Platform/Platform.h>
#include <Nebulae/Common/Window/Window.h>

#include <GL/gl.h>

#include <array>
#include <cstdlib>
#include <memory>
#include <string>

using namespace Nebulae;

namespace
{

struct Vertex
{
  float x, y, z, w;
  float u, v;
};

using Rgb = std::array<int, 3>;

/// The four quadrants, in the order u_bones[0], u_bones[1], u_normals[0], u_normals[1].
using Quadrants = std::array<Rgb, 4>;

/// Element (row, column) is (base + row * 4 + column) / 255, so a pixel names the elements it shows.
Matrix4 Bone( int base )
{
  const auto e = [base]( int i ) { return static_cast<float>( base + i ) / 255.0f; };
  return Matrix4( e( 0 ), e( 1 ), e( 2 ), e( 3 ), e( 4 ), e( 5 ), e( 6 ), e( 7 ), e( 8 ), e( 9 ), e( 10 ), e( 11 ),
                  e( 12 ), e( 13 ), e( 14 ), e( 15 ) );
}

/// Element (row, column) is (base + row * 3 + column) / 255.
Matrix3 Normal( int base )
{
  const auto e = [base]( int i ) { return static_cast<float>( base + i ) / 255.0f; };
  return Matrix3( e( 0 ), e( 1 ), e( 2 ), e( 3 ), e( 4 ), e( 5 ), e( 6 ), e( 7 ), e( 8 ) );
}

/// (row 0, col 3), (row 1, col 3), (row 3, col 0) of Bone( base ).
Rgb ShownBone( int base ) { return { base + 3, base + 7, base + 12 }; }

/// (row 0, col 2), (row 1, col 2), (row 2, col 0) of Normal( base ).
Rgb ShownNormal( int base ) { return { base + 2, base + 5, base + 6 }; }

class AlphaMatrixArrayGL : public ::testing::Test
{
protected:
  void SetUp() override
  {
    m_platform = CreateAndInitiatePlatform();
    ASSERT_TRUE( m_platform && m_platform->Initiate() ) << "No usable display.";
    m_platform->GetFileSystem()->Mount( "disk", new ManifestDiskFileDevice( "" ) );
    m_window = m_platform->CreateApplicationWindow( 0, 0, 200, 200 );
    ASSERT_TRUE( m_window );
    m_window->Show();
    m_renderer = std::make_shared<RenderSystem_OGL>( m_platform->GetFileSystem(), m_window );
    ASSERT_TRUE( m_renderer->Initiate() );
    m_renderer->SetOperationType( OT_TRIANGLES );

    m_vertexShader = m_renderer->CreateShader( "matrix_array_vs.glsl", VERTEX_SHADER );
    m_pixelShader = m_renderer->CreateShader( "matrix_array_fs.glsl", PIXEL_SHADER );
    ASSERT_TRUE( m_vertexShader && m_vertexShader->IsLoaded() );
    ASSERT_TRUE( m_pixelShader && m_pixelShader->IsLoaded() );

    Vertex vertices[6] = {
      { -1, -1, 0, 1, 0, 0 }, { 1, -1, 0, 1, 1, 0 }, { 1, 1, 0, 1, 1, 1 },
      { 1, 1, 0, 1, 1, 1 },   { -1, 1, 0, 1, 0, 1 }, { -1, -1, 0, 1, 0, 0 },
    };
    m_vertexBuffer =
      m_renderer->CreateBuffer( "MatrixQuad", HBU_STATIC_WRITE_ONLY, sizeof( vertices ), HBB_VERTEX, vertices );
    VertexDeceleration declaration( 2 );
    declaration.AddElement( VET_FLOAT4, VES_POSITION, 0 );
    declaration.AddElement( VET_FLOAT2, VES_TEXTURE_COORDINATES, 0 );
    m_layout = m_renderer->CreateInputLayout( "MatrixLayout", &declaration, m_vertexShader );
    ASSERT_TRUE( m_vertexBuffer && m_vertexBuffer->IsLoaded() );
    ASSERT_TRUE( m_layout && m_layout->IsLoaded() );

    m_renderer->SetShaders( m_vertexShader, m_pixelShader );
    ASSERT_TRUE( m_renderer->ReflectProgramShaders( m_vertexShader, m_pixelShader, m_schema ) );
    m_binder.SetSchema( &m_schema );
  }

  /// Appends the binder's current value for a name, resolved the way a compiler would.
  void Append( RenderStream& stream, const UniformBinding& binding )
  {
    const auto definition = FindUniformDefinition( m_schema, binding.name );
    ASSERT_NE( m_schema.end(), definition ) << binding.name;
    PacketSetUniform packet{};
    packet.header.type = PT_SetUniform;
    packet.write = { static_cast<std::int32_t>( definition->second.logicalIndex ), binding.type, binding.arraySize,
                     static_cast<std::uint16_t>( binding.payload.size() ) };
    ASSERT_TRUE( stream.WritePayload( packet, binding.payload.data(), binding.payload.size() ) );
  }

  /// Draws the quad after applying every binding currently in the binder, plus any extra packets.
  Quadrants Draw( const RenderStream& extra = RenderStream() )
  {
    RenderStream stream;
    PacketSetProgram program{};
    program.header.type = PT_SetProgram;
    program.vertexShader = m_vertexShader;
    program.fragmentShader = m_pixelShader;
    stream.Write( program );
    PacketSetGeometry geometry{};
    geometry.header.type = PT_SetGeometry;
    geometry.vertexBuffer = m_vertexBuffer;
    geometry.inputLayout = m_layout;
    geometry.stride = sizeof( Vertex );
    geometry.topology = OT_TRIANGLES;
    stream.Write( geometry );
    PacketSetRenderState state{};
    state.header.type = PT_SetRenderState;
    state.applyClearColour = true;
    state.clearColourA = 1.0f;
    stream.Write( state );
    for ( const UniformBinding& binding : m_binder.GetBindings() )
    {
      Append( stream, binding );
    }
    PacketDraw draw{};
    draw.header.type = PT_Draw;
    draw.vertexCount = 6;

    m_renderer->Clear();
    m_renderer->ExecuteStream( stream );
    m_renderer->ExecuteStream( extra );
    RenderStream drawStream;
    drawStream.Write( draw );
    m_renderer->ExecuteStream( drawStream );
    glFinish();

    GLint viewport[4] = {};
    glGetIntegerv( GL_VIEWPORT, viewport );
    const int w = viewport[2];
    const int h = viewport[3];
    return { PixelAt( w / 4, h / 4 ), PixelAt( 3 * w / 4, h / 4 ), PixelAt( w / 4, 3 * h / 4 ),
             PixelAt( 3 * w / 4, 3 * h / 4 ) };
  }

  static Rgb PixelAt( int x, int y )
  {
    unsigned char pixel[4] = {};
    glReadBuffer( GL_BACK );
    glPixelStorei( GL_PACK_ALIGNMENT, 1 );
    glReadPixels( x, y, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, pixel );
    return { pixel[0], pixel[1], pixel[2] };
  }

  static void ExpectQuadrants( const Quadrants& expected, const Quadrants& actual )
  {
    for ( std::size_t q = 0; q < expected.size(); ++q )
    {
      for ( std::size_t c = 0; c < 3; ++c )
      {
        EXPECT_LE( std::abs( expected[q][c] - actual[q][c] ), 1 )
          << "quadrant " << q << " channel " << c << ": expected " << expected[q][c] << ", got " << actual[q][c];
      }
    }
  }

  void SetBoth( int boneBase, int normalBase )
  {
    const Matrix4 bones[2] = { Bone( boneBase ), Bone( boneBase + 100 ) };
    const Matrix3 normals[2] = { Normal( normalBase ), Normal( normalBase + 100 ) };
    ASSERT_TRUE( m_binder.SetArray( "u_bones", bones, 2 ) );
    ASSERT_TRUE( m_binder.SetArray( "u_normals", normals, 2 ) );
  }

  static Quadrants Shown( int boneBase, int normalBase )
  {
    return { ShownBone( boneBase ), ShownBone( boneBase + 100 ), ShownNormal( normalBase ),
             ShownNormal( normalBase + 100 ) };
  }

  // Declaration order gives the teardown order: renderer, then window, then platform.
  std::shared_ptr<Platform> m_platform;
  std::shared_ptr<Window> m_window;
  std::shared_ptr<RenderSystem_OGL> m_renderer;
  HardwareShader* m_vertexShader = nullptr;
  HardwareShader* m_pixelShader = nullptr;
  HardwareBuffer* m_vertexBuffer = nullptr;
  InputLayout* m_layout = nullptr;
  UniformDefinitionMap m_schema;
  UniformBinder m_binder;
};

TEST_F( AlphaMatrixArrayGL, ReflectsArraysByTheirFirstElement )
{
  ASSERT_EQ( 1u, m_schema.count( "u_bones[0]" ) );
  ASSERT_EQ( 1u, m_schema.count( "u_normals[0]" ) );
  EXPECT_EQ( UT_MATRIX_4X4, m_schema.at( "u_bones[0]" ).type );
  EXPECT_EQ( UT_MATRIX_3X3, m_schema.at( "u_normals[0]" ).type );
  EXPECT_EQ( 2u, m_schema.at( "u_bones[0]" ).arraySize );
  EXPECT_EQ( 2u, m_schema.at( "u_normals[0]" ).arraySize );

  const auto byBase = m_renderer->GetUniformByName<Matrix4>( "u_bones" );
  const auto byElement = m_renderer->GetUniformByName<Matrix4>( "u_bones[0]" );
  ASSERT_TRUE( byBase.IsValid() );
  EXPECT_EQ( m_schema.at( "u_bones[0]" ).logicalIndex, byBase.logicalIndex );
  EXPECT_EQ( byElement.logicalIndex, byBase.logicalIndex );
  EXPECT_EQ( 2u, byBase.arraySize );
  EXPECT_FALSE( m_renderer->GetUniformByName<Matrix3>( "u_bones" ).IsValid() );
  EXPECT_FALSE( m_renderer->GetUniformByName<Matrix4>( "u_missing" ).IsValid() );
}

TEST_F( AlphaMatrixArrayGL, UploadsBothElementsRowMajor )
{
  SetBoth( 10, 40 );

  ExpectQuadrants( Shown( 10, 40 ), Draw() );
}

TEST_F( AlphaMatrixArrayGL, PartialOverLongAndRejectedUploadsKeepLaterDrawsCorrect )
{
  SetBoth( 10, 40 );
  ExpectQuadrants( Shown( 10, 40 ), Draw() );

  // Rejected by the binder: the earlier value is drawn again.
  const Matrix3 wrongType[2] = { Normal( 0 ), Normal( 0 ) };
  EXPECT_FALSE( m_binder.SetArray( "u_bones", wrongType, 2 ) );
  EXPECT_FALSE( m_binder.SetArray<Matrix4>( "u_bones", nullptr, 2 ) );
  ExpectQuadrants( Shown( 10, 40 ), Draw() );

  const std::int32_t location = static_cast<std::int32_t>( m_schema.at( "u_bones[0]" ).logicalIndex );
  const Matrix4 other = Bone( 150 );

  // A short payload is skipped by the interpreter, and a mat3 write to a mat4 location is refused by GL.
  RenderStream bad;
  PacketSetUniform shortPacket{};
  shortPacket.header.type = PT_SetUniform;
  shortPacket.write = { location, UT_MATRIX_4X4, 2, sizeof( Matrix4 ) };
  bad.WritePayload( shortPacket, &other, sizeof( Matrix4 ) );
  PacketSetUniform mismatched{};
  mismatched.header.type = PT_SetUniform;
  mismatched.write = { location, UT_MATRIX_3X3, 1, sizeof( Matrix3 ) };
  bad.WritePayload( mismatched, &wrongType[0], sizeof( Matrix3 ) );
  ExpectQuadrants( Shown( 10, 40 ), Draw( bad ) );

  // A count of one replaces the first element only.
  const Matrix4 one[1] = { Bone( 60 ) };
  ASSERT_TRUE( m_binder.SetArray( "u_bones", one, 1 ) );
  Quadrants expected = Shown( 10, 40 );
  expected[0] = ShownBone( 60 );
  ExpectQuadrants( expected, Draw() );

  // The binder does not know the array length. GL ignores the elements past the end.
  const Matrix4 three[3] = { Bone( 20 ), Bone( 120 ), Bone( 220 ) };
  ASSERT_TRUE( m_binder.SetArray( "u_bones", three, 3 ) );
  ExpectQuadrants( Shown( 20, 40 ), Draw() );
}

TEST_F( AlphaMatrixArrayGL, ImmediateSetterReplacesTheFirstElementOnly )
{
  SetBoth( 10, 40 );
  ExpectQuadrants( Shown( 10, 40 ), Draw() );

  auto definition = m_renderer->GetUniformByName<Matrix4>( "u_bones" );
  ASSERT_TRUE( definition.IsValid() );
  m_renderer->SetUniformBinding( definition, Bone( 60 ) );
  m_binder.Clear();

  Quadrants expected = Shown( 10, 40 );
  expected[0] = ShownBone( 60 );
  ExpectQuadrants( expected, Draw() );
}

} // namespace
