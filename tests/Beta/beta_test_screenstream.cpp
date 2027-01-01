/// @file beta_test_screenstream.cpp
/// Checks that the screen-space renderers submit RenderStreams instead of issuing draw, shader, uniform and buffer
/// commands to the RenderSystem.

#include <Nebulae/Common/FileSystem/DiskFileDevice.h>

#include <Nebulae/Alpha/Buffer/HardwareBuffer.h>
#include <Nebulae/Alpha/Buffer/HardwareBufferImpl.h>
#include <Nebulae/Alpha/InputLayout/InputLayout.h>
#include <Nebulae/Alpha/InputLayout/InputLayoutImpl.h>
#include <Nebulae/Alpha/RenderStream/RenderStream.h>
#include <Nebulae/Alpha/Shaders/HardwareShader.h>
#include <Nebulae/Alpha/Shaders/HardwareShaderImpl.h>
#include <Nebulae/Alpha/Texture/SubTexture.h>
#include <Nebulae/Alpha/Texture/Texture.h>
#include <Nebulae/Alpha/Texture/TextureImpl.h>

#include <Nebulae/Beta/Gui/GuiManager.h>
#include <Nebulae/Beta/Gui/Control/StaticGraphic.h>
#include <Nebulae/Beta/Gui/WidgetFactory.h>
#include <Nebulae/Beta/Gui/WidgetRenderer.h>
#include <Nebulae/Beta/Overlay/OverlayRenderer.h>
#include <Nebulae/Beta/SpriteBatch/SpriteBatch.h>

#include <Mock/MockRenderSystem.h>
#include <Mock/MockWindow.h>

#include "gmock/gmock.h"
#include "gtest/gtest.h"

#include <cstring>
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>

using namespace Nebulae;

using ::testing::_;
using ::testing::NiceMock;

namespace
{

const std::map<std::string, UniformType> Uniforms = {
  { "projection", UT_MATRIX_4X4 }, { "offset", UT_FLOAT2 },  { "size", UT_FLOAT2 },  { "angle", UT_FLOAT1 },
  { "colour", UT_FLOAT4 },         { "texcoord", UT_FLOAT4 }, { "diffuseTexture", UT_SAMPLER2D },
};

/// The location given to a uniform is its position in the map above.
std::int32_t Location( const std::string& name )
{
  return static_cast<std::int32_t>( std::distance( Uniforms.begin(), Uniforms.find( name ) ) );
}

struct Submission
{
  std::vector<std::uint16_t> types;
  std::map<std::int32_t, std::vector<float>> uniforms;
  std::vector<const Texture*> textures;
  std::size_t vertexCount = 0;
  int uploadsBefore = 0; ///< Buffer writes made before this stream was executed.
};

class CountingBuffer : public HardwareBufferImpl
{
public:
  CountingBuffer( const Flags<HardwareBufferUsage>& usage, std::size_t size, HardwareBufferBinding bind, void* data,
                  int& writes )
    : HardwareBufferImpl( usage, size, bind, data ), m_writes( writes )
  {
  }

  void WriteData( std::size_t, std::size_t, const void*, bool ) override { ++m_writes; }

private:
  int& m_writes;
};

class LoadingShader : public HardwareShaderImpl
{
public:
  using HardwareShaderImpl::HardwareShaderImpl;
  bool Load( File& ) override { return true; }
};

/// A mock device whose resources load, so that renderers can be initialised and vertices uploaded.
class ScreenDevice : public NiceMock<MockRenderDevice>
{
public:
  using NiceMock<MockRenderDevice>::NiceMock;

  int writes = 0;

protected:
  HardwareBufferImpl* CreateBufferImpl( const Flags<HardwareBufferUsage>& usage, size_t size,
                                        HardwareBufferBinding bind, void* data ) override
  {
    return new CountingBuffer( usage, size, bind, data, writes );
  }
};

class ScreenStreamFixture : public ::testing::Test
{
protected:
  void SetUp() override
  {
    m_fileSystem = std::make_shared<FileSystem>();
    m_fileSystem->Mount( "disk", new DiskFileDevice( "../../tests/Assets" ) );
    m_window = std::make_shared<MockWindow>();
    m_device = std::make_shared<ScreenDevice>( m_fileSystem, m_window );
    m_device->Initiate();

    ON_CALL( *m_device, CreateShaderImpl( _, _ ) )
      .WillByDefault( []( const std::string& name, HardwareShaderType type )
                      { return new LoadingShader( name, type ); } );
    ON_CALL( *m_device, CreateInputLayoutImpl( _, _ ) )
      .WillByDefault( []( const VertexDeceleration* declaration, const HardwareShader* shader )
                      { return new InputLayoutImpl( declaration, shader ); } );
    ON_CALL( *m_device, CreateTextureImpl( _ ) )
      .WillByDefault( []( const std::string& name ) { return new TextureImpl( name ); } );
    ON_CALL( *m_device, ReflectProgramShaders( _, _, _ ) )
      .WillByDefault(
        []( HardwareShader*, HardwareShader*, UniformDefinitionMap& schema )
        {
          for ( const auto& [name, type] : Uniforms )
          {
            UniformDefinitionBase definition;
            definition.type = type;
            definition.logicalIndex = static_cast<std::size_t>( Location( name ) );
            schema[name] = definition;
          }
          return true;
        } );
    ON_CALL( *m_device, ExecuteStream( _ ) )
      .WillByDefault( [this]( const RenderStream& stream ) { Record( stream ); } );
  }

  /// Called after Init, which is allowed to bind shaders in order to link and reflect them.
  void ForbidImperativeCalls()
  {
    EXPECT_CALL( *m_device, Draw( _, _ ) ).Times( 0 );
    EXPECT_CALL( *m_device, DrawIndexed( _, _, _ ) ).Times( 0 );
    EXPECT_CALL( *m_device, SetShaders( _, _ ) ).Times( 0 );
    EXPECT_CALL( *m_device, SetOperationType( _ ) ).Times( 0 );
    EXPECT_CALL( *m_device, SetVertexBuffers( _, _, _, _ ) ).Times( 0 );
    EXPECT_CALL( *m_device, SetInputLayout( _ ) ).Times( 0 );
    EXPECT_CALL( *m_device, SetUniformBinding( _, _ ) ).Times( 0 );
    EXPECT_CALL( *m_device, GetUniformImpl( _ ) ).Times( 0 );
    EXPECT_CALL( *m_device, ReflectProgramShaders( _, _, _ ) ).Times( 0 );
  }

  void Record( const RenderStream& stream )
  {
    Submission submission;
    submission.uploadsBefore = m_device->writes;
    for ( std::size_t offset = 0; offset < stream.Size(); )
    {
      const std::uint8_t* data = stream.Data() + offset;
      PacketHeader header{};
      std::memcpy( &header, data, sizeof( header ) );
      submission.types.push_back( header.type );
      if ( header.type == PT_SetUniform )
      {
        PacketSetUniform packet{};
        std::memcpy( &packet, data, sizeof( packet ) );
        auto& values = submission.uniforms[packet.write.gpuLocation];
        values.resize( packet.write.payloadBytes / sizeof( float ) );
        std::memcpy( values.data(), data + sizeof( packet ), packet.write.payloadBytes );
      }
      else if ( header.type == PT_SetSampler )
      {
        PacketSetSampler packet{};
        std::memcpy( &packet, data, sizeof( packet ) );
        submission.textures.push_back( packet.write.tex );
      }
      else if ( header.type == PT_Draw )
      {
        PacketDraw packet{};
        std::memcpy( &packet, data, sizeof( packet ) );
        submission.vertexCount = packet.vertexCount;
      }
      offset += header.size;
    }
    m_submissions.push_back( std::move( submission ) );
  }

  std::vector<float> Uniform( std::size_t submission, const std::string& name )
  {
    return m_submissions.at( submission ).uniforms[Location( name )];
  }

  std::shared_ptr<FileSystem> m_fileSystem;
  std::shared_ptr<MockWindow> m_window;
  std::shared_ptr<ScreenDevice> m_device;
  std::vector<Submission> m_submissions;
};

TEST_F( ScreenStreamFixture, OverlayQuadIsOneCompleteStream )
{
  OverlayRenderer renderer( m_device, nullptr );
  ASSERT_TRUE( renderer.Init() );
  ForbidImperativeCalls();

  renderer.FlatRectangle( Point( 10, 20 ), Point( 50, 80 ), Colour( 255, 0, 0, 255 ), CLR_ZERO, 0 );

  ASSERT_EQ( 1u, m_submissions.size() );
  const Submission& quad = m_submissions[0];
  ASSERT_FALSE( quad.types.empty() );
  EXPECT_EQ( PT_SetProgram, quad.types.front() );
  EXPECT_EQ( PT_Draw, quad.types.back() );
  EXPECT_EQ( PT_SetGeometry, quad.types[quad.types.size() - 2] );
  // Render state stays with the caller: the packet would also overwrite the application's clear colour.
  EXPECT_THAT( quad.types, ::testing::Not( ::testing::Contains( PT_SetRenderState ) ) );
  EXPECT_EQ( 6u, quad.vertexCount );

  const float height = static_cast<float>( m_window->GetHeight() );
  EXPECT_EQ( ( std::vector<float>{ 10.0f, height - 80.0f } ), Uniform( 0, "offset" ) );
  EXPECT_EQ( ( std::vector<float>{ 40.0f, 60.0f } ), Uniform( 0, "size" ) );
  EXPECT_EQ( ( std::vector<float>{ 1.0f, 0.0f, 0.0f, 1.0f } ), Uniform( 0, "colour" ) );
  EXPECT_EQ( 16u, Uniform( 0, "projection" ).size() );
  ASSERT_EQ( 1u, quad.textures.size() );
  EXPECT_EQ( m_device->FindTextureByName( "white.png" ), quad.textures[0] );
}

TEST_F( ScreenStreamFixture, BorderedRectangleSubmitsBevelsBeforeTheInterior )
{
  OverlayRenderer renderer( m_device, nullptr );
  ASSERT_TRUE( renderer.Init() );
  ForbidImperativeCalls();

  renderer.FlatRectangle( Point( 0, 0 ), Point( 100, 100 ), Colour( 0, 255, 0, 255 ), Colour( 255, 0, 0, 255 ), 2 );

  ASSERT_EQ( 5u, m_submissions.size() );
  for ( std::size_t i = 0; i < 4; ++i )
  {
    EXPECT_EQ( ( std::vector<float>{ 1.0f, 0.0f, 0.0f, 1.0f } ), Uniform( i, "colour" ) ) << i;
  }
  EXPECT_EQ( ( std::vector<float>{ 0.0f, 1.0f, 0.0f, 1.0f } ), Uniform( 4, "colour" ) );
}

TEST_F( ScreenStreamFixture, SpriteBatchUploadsThenSubmitsEachTexture )
{
  SpriteBatch batcher( m_device );
  ASSERT_TRUE( batcher.Init() );
  Texture* first = m_device->CreateTexture( "white.png" );
  Texture* second = m_device->CreateTexture( "gradient.png" );
  const SubTexture firstSprite( first );
  const SubTexture secondSprite( second );
  ForbidImperativeCalls();

  batcher.AddQuad( Point( 0, 0 ), Point( 8, 8 ), CLR_WHITE, &firstSprite );
  batcher.AddQuad( Point( 8, 0 ), Point( 16, 8 ), CLR_WHITE, &firstSprite );
  batcher.AddQuad( Point( 0, 8 ), Point( 8, 16 ), CLR_WHITE, &secondSprite );
  batcher.Draw();

  ASSERT_EQ( 2u, m_submissions.size() );
  std::map<const Texture*, std::size_t> vertices;
  for ( std::size_t i = 0; i < m_submissions.size(); ++i )
  {
    const Submission& submission = m_submissions[i];
    EXPECT_EQ( static_cast<int>( i ) + 1, submission.uploadsBefore );
    EXPECT_EQ( 16u, Uniform( i, "projection" ).size() );
    ASSERT_EQ( 1u, submission.textures.size() );
    vertices[submission.textures[0]] = submission.vertexCount;
  }
  EXPECT_EQ( 12u, vertices[first] );
  EXPECT_EQ( 6u, vertices[second] );

  // Nothing is left to draw once the batch has been submitted.
  batcher.Draw();
  EXPECT_EQ( 2u, m_submissions.size() );
}

class SpriteBatchOrderFixture : public ScreenStreamFixture
{
protected:
  void SetUp() override
  {
    ScreenStreamFixture::SetUp();
    ASSERT_TRUE( m_batcher.emplace( m_device ).Init() );
    m_first = m_device->CreateTexture( "white.png" );
    m_second = m_device->CreateTexture( "gradient.png" );
    m_firstSprite.emplace( m_first );
    m_secondSprite.emplace( m_second );
    ForbidImperativeCalls();
  }

  void Add( const std::optional<SubTexture>& sprite, int left, int top, int right, int bottom )
  {
    m_batcher->AddQuad( Point( left, top ), Point( right, bottom ), CLR_WHITE, &*sprite );
  }

  /// The texture and vertex count of each submission, in order.
  std::vector<std::pair<const Texture*, std::size_t>> DrawBatch()
  {
    m_batcher->Draw();
    std::vector<std::pair<const Texture*, std::size_t>> draws;
    for ( const Submission& submission : m_submissions )
    {
      draws.emplace_back( submission.textures.at( 0 ), submission.vertexCount );
    }
    return draws;
  }

  using Draws = std::vector<std::pair<const Texture*, std::size_t>>;

  std::optional<SpriteBatch> m_batcher;
  Texture* m_first = nullptr;
  Texture* m_second = nullptr;
  std::optional<SubTexture> m_firstSprite;
  std::optional<SubTexture> m_secondSprite;
};

TEST_F( SpriteBatchOrderFixture, OverlappingQuadsAreDrawnInTheOrderTheyWereAdded )
{
  Add( m_firstSprite, 0, 0, 10, 10 );
  Add( m_secondSprite, 5, 5, 15, 15 );
  Add( m_firstSprite, 8, 8, 18, 18 );
  Add( m_secondSprite, 9, 9, 19, 19 );

  EXPECT_EQ( ( Draws{ { m_first, 6 }, { m_second, 6 }, { m_first, 6 }, { m_second, 6 } } ), DrawBatch() );
}

TEST_F( SpriteBatchOrderFixture, QuadsThatDoNotOverlapShareADraw )
{
  // The second row touches the first along an edge, which is not an overlap.
  Add( m_firstSprite, 0, 0, 10, 10 );
  Add( m_secondSprite, 10, 0, 20, 10 );
  Add( m_firstSprite, 0, 10, 10, 20 );
  Add( m_secondSprite, 10, 10, 20, 20 );

  EXPECT_EQ( ( Draws{ { m_first, 12 }, { m_second, 12 } } ), DrawBatch() );
}

TEST_F( SpriteBatchOrderFixture, OverlappingQuadsOfOneTextureShareADraw )
{
  Add( m_firstSprite, 0, 0, 10, 10 );
  Add( m_firstSprite, 5, 5, 15, 15 );

  EXPECT_EQ( ( Draws{ { m_first, 12 } } ), DrawBatch() );
}

TEST_F( SpriteBatchOrderFixture, AFullBufferStartsANewDrawWithoutSubmittingEarly )
{
  // 341 quads are as many as the vertex buffer holds.
  for ( int i = 0; i < 341; ++i )
  {
    Add( m_firstSprite, 0, 0, 10, 10 );
  }
  Add( m_secondSprite, 5, 5, 15, 15 );
  Add( m_firstSprite, 8, 8, 18, 18 );
  Add( m_firstSprite, 100, 100, 110, 110 );
  EXPECT_TRUE( m_submissions.empty() );

  EXPECT_EQ( ( Draws{ { m_first, 2046 }, { m_second, 6 }, { m_first, 12 } } ), DrawBatch() );
}

} // namespace

TEST_F( ScreenStreamFixture, WidgetRendererDrawsTheFrontWidgetLast )
{
  SpriteBatch batcher( m_device );
  ASSERT_TRUE( batcher.Init() );
  Texture* behind = m_device->CreateTexture( "white.png" );
  Texture* front = m_device->CreateTexture( "gradient.png" );
  SubTexture behindSprite( behind );
  SubTexture frontSprite( front );

  GuiManager gui( m_fileSystem, m_device );
  WidgetRenderer renderer( m_fileSystem, &batcher, m_device );
  const WidgetFactory factory;
  const std::unique_ptr<StaticGraphic> first( factory.CreateStaticGraphic( 0, 0, 10, 10, &behindSprite ) );
  const std::unique_ptr<StaticGraphic> second( factory.CreateStaticGraphic( 5, 5, 10, 10, &frontSprite ) );
  // A widget registered later is in front of the earlier ones.
  gui.Register( first.get() );
  gui.Register( second.get() );

  renderer.Render( gui.GetRegisteredWidgets(), gui.GetFocusWidget() );

  ASSERT_EQ( 2u, m_submissions.size() );
  EXPECT_EQ( behind, m_submissions[0].textures.at( 0 ) );
  EXPECT_EQ( front, m_submissions[1].textures.at( 0 ) );
}
