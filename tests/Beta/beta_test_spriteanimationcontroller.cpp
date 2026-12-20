#include <Nebulae/Alpha/InputLayout/InputLayoutImpl.h>
#include <Nebulae/Alpha/RenderStream/RenderStream.h>
#include <Nebulae/Alpha/Shaders/HardwareShader.h>
#include <Nebulae/Alpha/Texture/Texture.h>
#include <Nebulae/Alpha/Texture/TextureImpl.h>
#include <Nebulae/Beta/Material/Material.h>
#include <Nebulae/Beta/Scene/Geometry.h>
#include <Nebulae/Beta/Scene/SceneGraph.h>
#include <Nebulae/Beta/Scene/SceneNode.h>
#include <Nebulae/Beta/Scene/SceneObject.h>
#include <Nebulae/Beta/Scene/SpriteDrawable.h>
#include <Nebulae/Beta/SpriteAnimation/SpriteAnimation.h>
#include <Nebulae/Beta/SpriteAnimation/SpriteAnimationController.h>
#include <Nebulae/Beta/SpriteAtlas/SpriteAtlas.h>
#include <Nebulae/Common/FileSystem/DiskFileDevice.h>
#include <Nebulae/Common/FileSystem/FileSystem.h>

#include <Mock/MockRenderSystem.h>
#include <Mock/MockWindow.h>
#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <array>
#include <cstring>

namespace Nebulae
{
struct SpriteAnimationFixtureAccess
{
  static void AddFrame( SpriteAnimation& animation, SpriteAtlas& atlas, const char* name )
  {
    auto frame = std::make_unique<SpriteAnimationFrame>(
      SpriteAnimationFrame{ static_cast<int>( animation.GetFrameCount() ), &atlas, name } );
    animation.m_Frames.push_back( frame.get() );
    frame.release();
  }
};
} // namespace Nebulae

namespace
{
using namespace Nebulae;
using testing::_;

class AtlasTextureImpl : public TextureImpl
{
public:
  explicit AtlasTextureImpl( const char* name = "atlas_texture" ) : TextureImpl( name )
  {
    m_width = m_height = 64;
  }
};

class SpriteLayoutImpl : public InputLayoutImpl
{
public:
  using InputLayoutImpl::InputLayoutImpl;
  bool Load() override { return true; }
  bool Unload() override { return true; }
};

class SpriteAnimationControllerFixture : public testing::Test
{
protected:
  std::shared_ptr<FileSystem> files = std::make_shared<FileSystem>();
  std::shared_ptr<MockRenderDevice> device =
    std::make_shared<testing::NiceMock<MockRenderDevice>>( files, std::make_shared<MockWindow>() );
  SpriteAtlas atlas{ "test_atlas", device };
  Texture* texture = nullptr;
  HardwareShader vertexShader{ "sprite_vs", device.get() };
  Material material{ "sprite" };
  SceneGraph scene{ device };

  void SetUp() override
  {
    files->Mount( "disk", new DiskFileDevice( "../../tests/Assets" ) );
    ASSERT_TRUE( device->Initiate() );
    texture = device->CreateTexture( "atlas_texture", false );
    ASSERT_NE( nullptr, texture );
    texture->SetImpl( new AtlasTextureImpl );
    std::unique_ptr<File> stream( files->Open( "disk", "spriteatlas_test.json" ) );
    ASSERT_NE( nullptr, stream );
    ASSERT_TRUE( atlas.Load( stream.get() ) );
    ASSERT_NE( nullptr, atlas.FindModuleSubTexture( "frame_a" ) );
    ASSERT_NE( nullptr, atlas.FindModuleSubTexture( "frame_b" ) );

    ON_CALL( *device, CreateInputLayoutImpl( _, _ ) )
      .WillByDefault( []( const VertexDeceleration* decl, const HardwareShader* shader )
                      { return new SpriteLayoutImpl( decl, shader ); } );
    material.CreatePass()->SetVertexShader( &vertexShader );
    EXPECT_CALL( *device, ReflectProgramShaders( &vertexShader, nullptr, _ ) )
      .WillOnce( []( HardwareShader*, HardwareShader*, UniformDefinitionMap& schema )
                 {
                   const std::array names{ "size", "offset", "min_uv", "max_uv", "diffuseTexture" };
                   for ( std::size_t i = 0; i < names.size(); ++i )
                   {
                     auto& uniform = schema[names[i]];
                     uniform.logicalIndex = i;
                     uniform.type = i == 4 ? UT_SAMPLER2D : UT_FLOAT2;
                   }
                   return true;
                 } );
    material.RefreshUniformSchemas( device.get() );
    ASSERT_TRUE( scene.Initialize() );
  }

  void AddFrame( SpriteAnimation& animation, const char* name )
  {
    SpriteAnimationFixtureAccess::AddFrame( animation, atlas, name );
  }

  void ExpectFrameInStream( const Geometry& geometry, const InputLayout* layout,
                            Vector2 size, Vector2 minUv, Vector2 maxUv, const Texture* expectedTexture = nullptr )
  {
    const Texture* sampledTexture = expectedTexture ? expectedTexture : texture;
    EXPECT_CALL( *device, ExecuteStream( _ ) )
      .WillOnce( [&]( const RenderStream& stream )
                 {
                   const std::array expected{ size, Vector2( 0.0f, 0.0f ), minUv, maxUv };
                   std::array<int, 4> uniforms{};
                   int samplers = 0, geometries = 0, draws = 0;
                   for ( std::size_t offset = 0; offset < stream.Size(); )
                   {
                     const auto* data = stream.Data() + offset;
                     PacketHeader header;
                     ASSERT_GE( stream.Size() - offset, sizeof( header ) );
                     std::memcpy( &header, data, sizeof( header ) );
                     ASSERT_GE( header.size, sizeof( header ) );
                     ASSERT_LE( header.size, stream.Size() - offset );
                     switch ( header.type )
                     {
                     case PT_SetUniform:
                     {
                       PacketSetUniform packet;
                       Vector2 value;
                       ASSERT_GE( header.size, sizeof( packet ) + sizeof( value ) );
                       std::memcpy( &packet, data, sizeof( packet ) );
                       const auto location = static_cast<std::size_t>( packet.write.gpuLocation );
                       ASSERT_LT( location, expected.size() );
                       EXPECT_EQ( UT_FLOAT2, packet.write.type );
                       ASSERT_EQ( sizeof( value ), packet.write.payloadBytes );
                       std::memcpy( &value, data + sizeof( packet ), sizeof( value ) );
                       EXPECT_FLOAT_EQ( expected[location].x, value.x );
                       EXPECT_FLOAT_EQ( expected[location].y, value.y );
                       ++uniforms[location];
                       break;
                     }
                     case PT_SetSampler:
                     {
                       PacketSetSampler packet;
                       ASSERT_GE( header.size, sizeof( packet ) );
                       std::memcpy( &packet, data, sizeof( packet ) );
                       EXPECT_EQ( 4, packet.write.gpuLocation );
                       EXPECT_EQ( 0, packet.write.unit );
                       EXPECT_EQ( sampledTexture, packet.write.tex );
                       ++samplers;
                       break;
                     }
                     case PT_SetGeometry:
                     {
                       PacketSetGeometry packet;
                       ASSERT_GE( header.size, sizeof( packet ) );
                       std::memcpy( &packet, data, sizeof( packet ) );
                       EXPECT_EQ( layout, packet.inputLayout );
                       EXPECT_EQ( geometry.m_vertexBuffer, packet.vertexBuffer );
                       EXPECT_EQ( OT_TRIANGLES, packet.topology );
                       ++geometries;
                       break;
                     }
                     case PT_Draw:
                     {
                       PacketDraw packet;
                       ASSERT_GE( header.size, sizeof( packet ) );
                       std::memcpy( &packet, data, sizeof( packet ) );
                       EXPECT_EQ( 6u, packet.vertexCount );
                       EXPECT_FALSE( packet.indexed );
                       ++draws;
                       break;
                     }
                     default:
                       break;
                     }
                     offset += header.size;
                   }
                   for ( int count : uniforms )
                   {
                     EXPECT_EQ( 1, count );
                   }
                   EXPECT_EQ( 1, samplers );
                   EXPECT_EQ( 1, geometries );
                   EXPECT_EQ( 1, draws );
                 } );
    scene.Render( nullptr );
  }
};

TEST_F( SpriteAnimationControllerFixture, AdvancesInPlaceAndRendersThroughSceneGraph )
{
  SpriteAnimation animation( "loop", {} );
  AddFrame( animation, "frame_a" );
  AddFrame( animation, "frame_b" );
  auto* node = scene.GetRootSceneNode();
  SpriteAnimationController controller( device, &material, node );
  controller.SetPlaybackSpeed( 0.25f );
  int completions = 0;
  std::function<void()> complete = [&] { ++completions; };
  controller.SetCompleteCallback( complete, nullptr );
  controller.Play( &animation, SAF_FLIPX | SAF_FLIPY );

  EXPECT_EQ( animation.GetFrame( 0 ), controller.GetCurrentFrame() );
  auto* object = node->FindSubObject( &material );
  ASSERT_NE( nullptr, object );
  ASSERT_EQ( 1u, object->GetSlotCount() );
  const auto& slot = object->GetSlot( 0 );
  ASSERT_NE( nullptr, slot.geometry );
  ASSERT_NE( nullptr, slot.inputLayout );
  const auto* geometry = slot.geometry;
  const auto* layout = slot.inputLayout;
  ASSERT_EQ( 1u, slot.providers.size() );
  ASSERT_EQ( "sprite_frame", slot.providers.front().first );

  auto provider = slot.providers.front().second;
  int invocations = 0;
  object->AddProvider( "sprite_frame", [&, provider]( UniformBinder& binder )
                       {
                         ++invocations;
                         provider( binder );
                       } );
  controller.Update( 0.25f ); // Threshold is strict; no advance yet.
  EXPECT_EQ( animation.GetFrame( 0 ), controller.GetCurrentFrame() );
  ExpectFrameInStream( *geometry, layout, { 32, 32 }, { 0.5f, 0.5f }, { 0, 0 } );

  for ( int i = 0; i < 4; ++i )
  {
    controller.Update( i == 0 ? 0.125f : 0.25f );
    const bool wrapped = i % 2 == 1;
    EXPECT_EQ( animation.GetFrame( wrapped ? 0 : 1 ), controller.GetCurrentFrame() );
    EXPECT_EQ( ( i + 1 ) / 2, completions );
    ASSERT_EQ( object, node->FindSubObject( &material ) );
    EXPECT_EQ( geometry, slot.geometry );
    EXPECT_EQ( layout, slot.inputLayout );
    ASSERT_EQ( 1u, slot.providers.size() );
    EXPECT_EQ( "sprite_frame", slot.providers.front().first );

    if ( wrapped )
    {
      ExpectFrameInStream( *geometry, layout, { 32, 32 }, { 0.5f, 0.5f }, { 0, 0 } );
    }
    else
    {
      // Same-animation Play must not restart playback or change the display flags.
      controller.Play( &animation, SAF_NONE );
      EXPECT_EQ( animation.GetFrame( 1 ), controller.GetCurrentFrame() );
      ExpectFrameInStream( *geometry, layout, { 48, 48 }, { 1, 0.75f }, { 0.25f, 0 } );
    }
    EXPECT_EQ( i + 2, invocations );
  }
}

TEST_F( SpriteAnimationControllerFixture, StopsReplaysAndSwitchesAnimation )
{
  SpriteAnimation first( "first", {} ), second( "second", {} );
  AddFrame( first, "frame_a" );
  AddFrame( first, "frame_b" );
  AddFrame( second, "frame_b" );
  auto* node = scene.GetRootSceneNode();
  SpriteAnimationController controller( device, &material, node );
  controller.SetPlaybackSpeed( 0.25f );
  controller.Play( &first );
  controller.Update( 0.375f );
  EXPECT_EQ( first.GetFrame( 1 ), controller.GetCurrentFrame() );

  controller.Stop();
  EXPECT_EQ( nullptr, controller.GetCurrentFrame() );
  EXPECT_EQ( nullptr, node->FindSubObject( &material ) );
  controller.Play( &first );
  controller.Update( 0.25f );
  EXPECT_EQ( first.GetFrame( 0 ), controller.GetCurrentFrame() );

  controller.Play( &second );
  ASSERT_EQ( second.GetFrame( 0 ), controller.GetCurrentFrame() );
  auto* object = node->FindSubObject( &material );
  ASSERT_NE( nullptr, object );
  EXPECT_FLOAT_EQ( 48.0f, object->GetSpriteFrameState().size.x );
  EXPECT_FLOAT_EQ( 0.25f, object->GetSpriteFrameState().minUv.x );
}

TEST_F( SpriteAnimationControllerFixture, RejectingEmptyAnimationDoesNotClearTheNode )
{
  SpriteAnimation empty( "empty", {} ), animation( "valid", {} );
  AddFrame( animation, "frame_a" );
  auto* node = scene.GetRootSceneNode();
  Material unrelatedMaterial( "unrelated" );
  auto* unrelatedObject = node->CreateObject( &unrelatedMaterial );
  SpriteAnimationController controller( device, &material, node );

  controller.Play( &empty );
  controller.Update( 1.0f );
  EXPECT_EQ( nullptr, controller.GetCurrentFrame() );
  EXPECT_EQ( nullptr, node->FindSubObject( &material ) );
  controller.Stop();
  ASSERT_EQ( unrelatedObject, node->FindSubObject( &unrelatedMaterial ) );

  controller.Play( &empty );
  controller.Play( &animation );
  ASSERT_EQ( unrelatedObject, node->FindSubObject( &unrelatedMaterial ) );
  auto* sprite = node->FindSubObject( &material );
  ASSERT_NE( nullptr, sprite );
  controller.Play( &empty );
  EXPECT_EQ( animation.GetFrame( 0 ), controller.GetCurrentFrame() );
  EXPECT_EQ( sprite, node->FindSubObject( &material ) );
  EXPECT_EQ( unrelatedObject, node->FindSubObject( &unrelatedMaterial ) );
}

TEST_F( SpriteAnimationControllerFixture, UnresolvedFramesLeaveTheLastValidStateIntact )
{
  SpriteAnimation animation( "missing", {} );
  AddFrame( animation, "not_in_the_atlas" );
  AddFrame( animation, "frame_b" );
  auto* node = scene.GetRootSceneNode();
  SpriteAnimationController controller( device, &material, node );
  controller.SetPlaybackSpeed( 0.25f );
  controller.Play( &animation );
  auto* object = node->FindSubObject( &material );
  ASSERT_NE( nullptr, object );
  EXPECT_FALSE( object->IsVisible() );
  controller.Update( 0.375f );
  EXPECT_TRUE( object->IsVisible() );
  const auto valid = object->GetSpriteFrameState();
  ASSERT_EQ( texture, valid.diffuseTexture );
  controller.Update( 0.25f );
  EXPECT_EQ( animation.GetFrame( 0 ), controller.GetCurrentFrame() );
  EXPECT_TRUE( object->IsVisible() );
  const auto& retained = object->GetSpriteFrameState();
  EXPECT_EQ( valid.size, retained.size );
  EXPECT_EQ( valid.offset, retained.offset );
  EXPECT_EQ( valid.minUv, retained.minUv );
  EXPECT_EQ( valid.maxUv, retained.maxUv );
  EXPECT_EQ( valid.diffuseTexture, retained.diffuseTexture );
}
TEST_F( SpriteAnimationControllerFixture, CrossAtlasFramesRebindTextureThroughTheExistingProvider )
{
  Texture* altTexture = device->CreateTexture( "atlas_texture_alt", false );
  ASSERT_NE( nullptr, altTexture );
  altTexture->SetImpl( new AtlasTextureImpl( "atlas_texture_alt" ) );
  SpriteAtlas altAtlas{ "test_atlas_alt", device };
  std::unique_ptr<File> stream( files->Open( "disk", "spriteatlas_test_alt.json" ) );
  ASSERT_NE( nullptr, stream );
  ASSERT_TRUE( altAtlas.Load( stream.get() ) );
  ASSERT_NE( nullptr, altAtlas.FindModuleSubTexture( "frame_c" ) );

  SpriteAnimation animation( "cross_atlas", {} );
  AddFrame( animation, "frame_a" );
  SpriteAnimationFixtureAccess::AddFrame( animation, altAtlas, "frame_c" );
  auto* node = scene.GetRootSceneNode();
  SpriteAnimationController controller( device, &material, node );
  controller.SetPlaybackSpeed( 0.25f );
  controller.Play( &animation );

  auto* object = node->FindSubObject( &material );
  ASSERT_NE( nullptr, object );
  const auto& slot = object->GetSlot( 0 );
  const auto* geometry = slot.geometry;
  const auto* layout = slot.inputLayout;
  ASSERT_NE( nullptr, geometry );
  ASSERT_EQ( 1u, slot.providers.size() );
  EXPECT_EQ( texture, object->GetSpriteFrameState().diffuseTexture );

  controller.Update( 0.375f );
  ASSERT_EQ( animation.GetFrame( 1 ), controller.GetCurrentFrame() );
  ASSERT_EQ( object, node->FindSubObject( &material ) );
  EXPECT_EQ( geometry, slot.geometry );
  EXPECT_EQ( layout, slot.inputLayout );
  ASSERT_EQ( 1u, slot.providers.size() );
  EXPECT_EQ( altTexture, object->GetSpriteFrameState().diffuseTexture );
  ExpectFrameInStream( *geometry, layout, { 16, 16 }, { 0, 0.75f }, { 0.25f, 1 }, altTexture );

  controller.Update( 0.25f ); // Wrap back to the first atlas.
  ASSERT_EQ( animation.GetFrame( 0 ), controller.GetCurrentFrame() );
  ASSERT_EQ( 1u, slot.providers.size() );
  EXPECT_EQ( texture, object->GetSpriteFrameState().diffuseTexture );
  ExpectFrameInStream( *geometry, layout, { 32, 32 }, { 0, 0 }, { 0.5f, 0.5f }, texture );
}
TEST_F( SpriteAnimationControllerFixture, ReplaysOwnTheirGeometryAndShareTheDeclarationAndLayout )
{
  SpriteAnimation first( "first", {} ), second( "second", {} );
  AddFrame( first, "frame_a" );
  AddFrame( second, "frame_b" );
  auto* node = scene.GetRootSceneNode();
  SpriteAnimationController controller( device, &material, node );

  controller.Play( &first );
  auto* object = node->FindSubObject( &material );
  ASSERT_NE( nullptr, object );
  const auto& firstSlot = object->GetSlot( 0 );
  ASSERT_NE( nullptr, firstSlot.geometry );
  EXPECT_EQ( firstSlot.geometry, firstSlot.ownedGeometry.get() ) << "The object must own its billboard geometry.";
  const auto* declaration = firstSlot.geometry->m_vertexDeceleration;
  const auto* layout = firstSlot.inputLayout;
  ASSERT_NE( nullptr, declaration );
  ASSERT_NE( nullptr, layout );

  // Switching animation destroys the old object (and its geometry) and prepares a new one.
  controller.Play( &second );
  object = node->FindSubObject( &material );
  ASSERT_NE( nullptr, object );
  const auto& secondSlot = object->GetSlot( 0 );
  ASSERT_NE( nullptr, secondSlot.geometry );
  EXPECT_EQ( secondSlot.geometry, secondSlot.ownedGeometry.get() );
  EXPECT_EQ( declaration, secondSlot.geometry->m_vertexDeceleration ) << "Sprites must share one declaration.";
  EXPECT_EQ( layout, secondSlot.inputLayout ) << "Replays must reuse the cached input layout.";
}
} // namespace
