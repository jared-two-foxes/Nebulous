#include <Nebulae/Alpha/InputLayout/InputLayout.h>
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

void ExpectBindings( const UniformProvider& provider, Vector2 size, Vector2 minUv, Vector2 maxUv,
                     const Texture* texture )
{
  UniformBinder binder;
  provider( binder );
  ASSERT_EQ( 4u, binder.GetBindings().size() );
  const auto expectVector = [&]( const char* name, Vector2 expected )
  {
    for ( const auto& binding : binder.GetBindings() )
    {
      if ( binding.name == name )
      {
        ASSERT_EQ( UT_FLOAT2, binding.type );
        ASSERT_EQ( sizeof( Vector2 ), binding.payload.size() );
        Vector2 actual;
        std::memcpy( &actual, binding.payload.data(), sizeof( actual ) );
        EXPECT_EQ( expected, actual );
        return;
      }
    }
    ADD_FAILURE() << "Missing uniform " << name;
  };
  expectVector( "size", size );
  expectVector( "offset", { 0, 0 } );
  expectVector( "min_uv", minUv );
  expectVector( "max_uv", maxUv );
  ASSERT_EQ( 1u, binder.GetSamplerBindings().size() );
  const auto& sampler = binder.GetSamplerBindings().front();
  EXPECT_EQ( "diffuseTexture", sampler.name );
  EXPECT_EQ( 0, sampler.unit );
  EXPECT_EQ( texture, sampler.tex );
}

TEST_F( SpriteAnimationControllerFixture, SpriteDrawableIsolatesExistingAndNewMaterialSlots )
{
  Material unrelated( "mesh" ), second( "second" );
  second.CreatePass()->SetVertexShader( &vertexShader );
  InputLayout meshLayout( "mesh_layout", device.get() );
  for ( bool existing : { false, true } )
  {
    SCOPED_TRACE( existing );
    SceneObject object( scene.GetRootSceneNode() );
    object.AddSlot( &unrelated );
    object.SetSlotGeometry( 0, std::make_unique<Geometry>() );
    const auto* mesh = object.GetSlot( 0 ).geometry.get();
    object.SetSlotInputLayout( 0, &meshLayout );
    int calls = 0;
    object.AddProvider( "mesh", [&]( UniformBinder& ) { ++calls; } );
    if ( existing )
    {
      object.AddSlot( &material );
    }

    auto state = SpriteDrawable::Prepare( *device, material, object );
    SpriteDrawable::UpdateFrame( *state, *atlas.FindModuleSubTexture( "frame_a" ), SAF_NONE );
    ASSERT_EQ( 2u, object.GetSlotCount() );
    ASSERT_EQ( &material, object.GetSlot( 1 ).material );
    const auto* geometry = object.GetSlot( 1 ).geometry.get();
    const auto* layout = object.GetSlot( 1 ).inputLayout;
    ASSERT_NE( nullptr, geometry );
    ASSERT_NE( nullptr, layout );
    ASSERT_EQ( 1u, object.GetSlot( 1 ).providers.size() );
    const auto original = object.GetSlot( 1 ).providers.front().second;
    ExpectBindings( original, { 32, 32 }, { 0, 0 }, { 0.5f, 0.5f }, texture );

    const auto show = [&]( Material& shown, const char* frame, int flags )
    {
      const auto handle = SpriteDrawable::Prepare( *device, shown, object );
      SpriteDrawable::UpdateFrame( *handle, *atlas.FindModuleSubTexture( frame ), flags );
    };
    show( second, "frame_a", SAF_NONE );
    for ( int i = 0; i < 8; ++i )
    {
      show( material, i % 2 ? "frame_b" : "frame_a", SAF_FLIPX | SAF_FLIPY );
    }
    ASSERT_EQ( 3u, object.GetSlotCount() );
    const auto& sprite = object.GetSlot( 1 );
    EXPECT_EQ( geometry, sprite.geometry.get() );
    EXPECT_EQ( layout, sprite.inputLayout );
    ASSERT_EQ( 1u, sprite.providers.size() );
    EXPECT_EQ( "sprite_frame", sprite.providers.front().first );
    ExpectBindings( original, { 48, 48 }, { 1, 0.75f }, { 0.25f, 0 }, texture );
    ASSERT_EQ( 1u, object.GetSlot( 2 ).providers.size() );
    ExpectBindings( object.GetSlot( 2 ).providers.front().second, { 32, 32 }, { 0, 0 }, { 0.5f, 0.5f }, texture );

    const auto& first = object.GetSlot( 0 );
    EXPECT_EQ( mesh, first.geometry.get() );
    EXPECT_EQ( &meshLayout, first.inputLayout );
    ASSERT_EQ( 1u, first.providers.size() );
    EXPECT_EQ( "mesh", first.providers.front().first );
    UniformBinder binder;
    first.providers.front().second( binder );
    EXPECT_EQ( 1, calls );
  }
}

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
  ASSERT_NE( nullptr, slot.geometry.get() );
  ASSERT_NE( nullptr, slot.inputLayout );
  const auto* geometry = slot.geometry.get();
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
    EXPECT_EQ( geometry, slot.geometry.get() );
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
  ASSERT_EQ( 1u, object->GetSlot( 0 ).providers.size() );
  const auto provider = object->GetSlot( 0 ).providers.front().second;
  ExpectBindings( provider, { 48, 48 }, { 0.25f, 0 }, { 1, 0.75f }, texture );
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
  ASSERT_EQ( 1u, object->GetSlot( 0 ).providers.size() );
  const auto provider = object->GetSlot( 0 ).providers.front().second;
  ExpectBindings( provider, { 48, 48 }, { 0.25f, 0 }, { 1, 0.75f }, texture );
  controller.Update( 0.25f );
  EXPECT_EQ( animation.GetFrame( 0 ), controller.GetCurrentFrame() );
  EXPECT_TRUE( object->IsVisible() );
  ExpectBindings( provider, { 48, 48 }, { 0.25f, 0 }, { 1, 0.75f }, texture );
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
  const auto* geometry = slot.geometry.get();
  const auto* layout = slot.inputLayout;
  ASSERT_NE( nullptr, geometry );
  ASSERT_EQ( 1u, slot.providers.size() );
  const auto original = slot.providers.front().second;
  ExpectBindings( original, { 32, 32 }, { 0, 0 }, { 0.5f, 0.5f }, texture );

  controller.Update( 0.375f );
  ASSERT_EQ( animation.GetFrame( 1 ), controller.GetCurrentFrame() );
  ASSERT_EQ( object, node->FindSubObject( &material ) );
  EXPECT_EQ( geometry, slot.geometry.get() );
  EXPECT_EQ( layout, slot.inputLayout );
  ASSERT_EQ( 1u, slot.providers.size() );
  ExpectBindings( original, { 16, 16 }, { 0, 0.75f }, { 0.25f, 1 }, altTexture );
  ExpectFrameInStream( *geometry, layout, { 16, 16 }, { 0, 0.75f }, { 0.25f, 1 }, altTexture );

  controller.Update( 0.25f ); // Wrap back to the first atlas.
  ASSERT_EQ( animation.GetFrame( 0 ), controller.GetCurrentFrame() );
  ASSERT_EQ( 1u, slot.providers.size() );
  ExpectBindings( original, { 32, 32 }, { 0, 0 }, { 0.5f, 0.5f }, texture );
  ExpectFrameInStream( *geometry, layout, { 32, 32 }, { 0, 0 }, { 0.5f, 0.5f }, texture );
}
TEST_F( SpriteAnimationControllerFixture, KeepsTheNodesWorldTransformAsTheFrameAdvances )
{
  Texture* altTexture = device->CreateTexture( "atlas_texture_alt", false );
  ASSERT_NE( nullptr, altTexture );
  altTexture->SetImpl( new AtlasTextureImpl( "atlas_texture_alt" ) );
  SpriteAtlas altAtlas{ "test_atlas_alt", device };
  std::unique_ptr<File> file( files->Open( "disk", "spriteatlas_test_alt.json" ) );
  ASSERT_NE( nullptr, file );
  ASSERT_TRUE( altAtlas.Load( file.get() ) );

  // The fixture's schema covers the frame alone, so add the transform to it.
  Pass* pass = material.GetPass( 0 );
  UniformDefinitionMap schema = pass->GetUniformSchema();
  schema["world"].logicalIndex = 5;
  schema["world"].type = UT_MATRIX_4X4;
  pass->SetUniformSchema( schema );

  SpriteAnimation animation( "cross_atlas", {} );
  AddFrame( animation, "frame_a" );
  SpriteAnimationFixtureAccess::AddFrame( animation, altAtlas, "frame_c" );

  SceneNode* parent = scene.GetRootSceneNode()->CreateChild( "parent" );
  parent->SetPosition( Vector4( 10, 20, 0, 1 ) );
  SceneNode* node = parent->CreateChild( "sprite" );
  node->SetPosition( Vector4( 1, 2, 3, 1 ) );
  node->SetScale( Vector4( 2, 4, 1, 0 ) );
  const Matrix4 expectedWorld =
    MatrixMakeTranslation( 10, 20, 0 ) * MatrixMakeTranslation( 1, 2, 3 ) * MatrixMakeScale( 2, 4, 1 );

  SpriteAnimationController controller( device, &material, node );
  controller.SetPlaybackSpeed( 0.25f );
  controller.Play( &animation );

  struct Drawn
  {
    Vector2 size, minUv, maxUv;
    Matrix4 world;
    const Texture* texture = nullptr;
    int draws = 0;
    int worlds = 0;
  };
  const auto render = [&]()
  {
    Drawn drawn;
    EXPECT_CALL( *device, ExecuteStream( _ ) )
      .WillOnce(
        [&]( const RenderStream& stream )
        {
          for ( std::size_t offset = 0; offset < stream.Size(); )
          {
            const auto* data = stream.Data() + offset;
            PacketHeader header;
            std::memcpy( &header, data, sizeof( header ) );
            ASSERT_GE( header.size, sizeof( header ) );
            if ( header.type == PT_SetUniform )
            {
              PacketSetUniform packet;
              std::memcpy( &packet, data, sizeof( packet ) );
              const auto* payload = data + sizeof( packet );
              switch ( packet.write.gpuLocation )
              {
              case 0: std::memcpy( &drawn.size, payload, sizeof( drawn.size ) ); break;
              case 2: std::memcpy( &drawn.minUv, payload, sizeof( drawn.minUv ) ); break;
              case 3: std::memcpy( &drawn.maxUv, payload, sizeof( drawn.maxUv ) ); break;
              case 5:
                std::memcpy( &drawn.world, payload, sizeof( drawn.world ) );
                ++drawn.worlds;
                break;
              default: break;
              }
            }
            else if ( header.type == PT_SetSampler )
            {
              PacketSetSampler packet;
              std::memcpy( &packet, data, sizeof( packet ) );
              drawn.texture = packet.write.tex;
            }
            else if ( header.type == PT_Draw )
            {
              ++drawn.draws;
            }
            offset += header.size;
          }
        } );
    scene.Render( nullptr );
    return drawn;
  };

  auto* object = node->FindSubObject( &material );
  ASSERT_NE( nullptr, object );
  const auto& slot = object->GetSlot( 0 );
  ASSERT_EQ( 1u, slot.providers.size() );
  const auto* provider = &slot.providers.front();

  const Drawn first = render();
  EXPECT_EQ( 1, first.draws );
  EXPECT_EQ( 1, first.worlds );
  EXPECT_EQ( expectedWorld, first.world );
  EXPECT_EQ( Vector2( 32, 32 ), first.size );
  EXPECT_EQ( Vector2( 0, 0 ), first.minUv );
  EXPECT_EQ( Vector2( 0.5f, 0.5f ), first.maxUv );
  EXPECT_EQ( texture, first.texture );

  controller.Update( 0.375f );
  ASSERT_EQ( animation.GetFrame( 1 ), controller.GetCurrentFrame() );

  const Drawn second = render();
  EXPECT_EQ( 1, second.draws );
  EXPECT_EQ( 1, second.worlds );
  EXPECT_EQ( expectedWorld, second.world );
  EXPECT_EQ( Vector2( 16, 16 ), second.size );
  EXPECT_EQ( Vector2( 0, 0.75f ), second.minUv );
  EXPECT_EQ( Vector2( 0.25f, 1 ), second.maxUv );
  EXPECT_EQ( altTexture, second.texture );

  ASSERT_EQ( object, node->FindSubObject( &material ) );
  ASSERT_EQ( 1u, slot.providers.size() );
  EXPECT_EQ( provider, &slot.providers.front() );
  EXPECT_EQ( "sprite_frame", provider->first );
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
  ASSERT_NE( nullptr, firstSlot.geometry.get() );
  const auto* declaration = firstSlot.geometry->m_vertexDeceleration;
  const auto* layout = firstSlot.inputLayout;
  ASSERT_NE( nullptr, declaration );
  ASSERT_NE( nullptr, layout );

  // Switching animation destroys the old object (and its geometry) and prepares a new one.
  controller.Play( &second );
  object = node->FindSubObject( &material );
  ASSERT_NE( nullptr, object );
  const auto& secondSlot = object->GetSlot( 0 );
  ASSERT_NE( nullptr, secondSlot.geometry.get() );
  EXPECT_EQ( declaration, secondSlot.geometry->m_vertexDeceleration ) << "Sprites must share one declaration.";
  EXPECT_EQ( layout, secondSlot.inputLayout ) << "Replays must reuse the cached input layout.";
}
} // namespace
