#include <Nebulae/Alpha/Buffer/HardwareBuffer.h>
#include <Nebulae/Alpha/Buffer/HardwareBufferImpl.h>
#include <Nebulae/Alpha/InputLayout/InputLayoutImpl.h>
#include <Nebulae/Alpha/RenderStream/RenderStream.h>
#include <Nebulae/Alpha/Shaders/HardwareShader.h>
#include <Nebulae/Beta/Material/Material.h>
#include <Nebulae/Beta/Material/Pass.h>
#include <Nebulae/Beta/Mesh/Mesh.h>
#include <Nebulae/Beta/RenderQueue/DrawItemList.h>
#include <Nebulae/Beta/RenderQueue/StreamCompiler.h>
#include <Nebulae/Common/FileSystem/FileSystem.h>

#include <Mock/MockRenderSystem.h>
#include <Mock/MockWindow.h>
#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <cstring>
#include <limits>

namespace
{
using namespace Nebulae;
using testing::_;

class CountedBufferImpl : public HardwareBufferImpl
{
public:
  CountedBufferImpl( const Flags<HardwareBufferUsage>& usage, std::size_t size, HardwareBufferBinding binding,
                     void* data, int& live )
    : HardwareBufferImpl( usage, size, binding, data ), m_live( live )
  {
    ++m_live;
  }
  ~CountedBufferImpl() override { --m_live; }
  bool Load() override { return true; }
  bool Unload() override { return true; }

private:
  int& m_live;
};

class LayoutImpl : public InputLayoutImpl
{
public:
  using InputLayoutImpl::InputLayoutImpl;
  bool Load() override { return true; }
  bool Unload() override { return true; }
};

/// MockRenderDevice's CreateBufferImpl does not match the RenderSystem signature, so buffers are made here.
class MeshDevice : public testing::NiceMock<MockRenderDevice>
{
public:
  using NiceMock::NiceMock;

  int liveBuffers = 0;

  HardwareBufferImpl* CreateBufferImpl( const Flags<HardwareBufferUsage>& usage, std::size_t size,
                                        HardwareBufferBinding binding, void* data ) override
  {
    return new CountedBufferImpl( usage, size, binding, data, liveBuffers );
  }
};

class MeshTest : public testing::Test
{
protected:
  std::shared_ptr<FileSystem> files = std::make_shared<FileSystem>();
  std::shared_ptr<MeshDevice> device = std::make_shared<MeshDevice>( files, std::make_shared<MockWindow>() );
  std::unique_ptr<HardwareShader> shader;

  const std::vector<MeshVertex> quad = { { { 0, 0, 0 }, { 0, 0, 1 }, { 0, 0 } },
                                         { { 1, 0, 0 }, { 0, 0, 1 }, { 1, 0 } },
                                         { { 1, 1, 0 }, { 0, 0, 1 }, { 1, 1 } },
                                         { { 0, 1, 0 }, { 0, 0, 1 }, { 0, 1 } } };
  const std::vector<uint16> quadIndices = { 0, 1, 2, 2, 3, 0 };
  const std::vector<uint16> triangleIndices = { 0, 1, 2 };

  void SetUp() override
  {
    ASSERT_TRUE( device->Initiate() );
    shader = std::make_unique<HardwareShader>( "mesh_vs", device.get() );
    ON_CALL( *device, CreateInputLayoutImpl( _, _ ) )
      .WillByDefault( []( const VertexDeceleration* decl, const HardwareShader* vs )
                      { return new LayoutImpl( decl, vs ); } );
  }

  std::shared_ptr<Material> MakeMaterial( int passes )
  {
    auto material = std::make_shared<Material>( "mesh" );
    for ( int i = 0; i < passes; ++i )
    {
      Pass* pass = material->CreatePass();
      pass->SetVertexShader( shader.get() );
      UniformDefinitionMap schema;
      schema["world"].type = UT_MATRIX_4X4;
      schema["world"].logicalIndex = 0;
      pass->SetUniformSchema( schema );
    }
    return material;
  }

  struct Compiled
  {
    std::vector<uint32> indexCounts;
    std::vector<Matrix4> worlds;
    std::vector<std::vector<Matrix4>> palettes;
  };

  /// As MakeMaterial, with a shader that also has the joint array.
  std::shared_ptr<Material> MakeSkinnedMaterial()
  {
    auto material = MakeMaterial( 1 );
    UniformDefinitionMap schema = material->GetPass( 0 )->GetUniformSchema();
    schema["joints"].type = UT_MATRIX_4X4;
    schema["joints"].logicalIndex = 1;
    schema["joints"].arraySize = MaxSkinningJoints;
    material->GetPass( 0 )->SetUniformSchema( schema );
    return material;
  }

  /// The quad's lower half follows joint 0 and its upper half joint 1.
  const std::vector<MeshSkinWeights> quadSkin = { { { 0, 0, 0, 0 }, { 1, 0, 0, 0 } },
                                                  { { 0, 0, 0, 0 }, { 1, 0, 0, 0 } },
                                                  { { 1, 0, 0, 0 }, { 1, 0, 0, 0 } },
                                                  { { 1, 0, 0, 0 }, { 1, 0, 0, 0 } } };

  static Compiled Compile( const Mesh& mesh, const Matrix4& world )
  {
    DrawItemList items;
    mesh.EmitDrawItems( items, world );
    return Compile( items );
  }

  static Compiled Compile( DrawItemList& items )
  {
    RenderStream stream;
    StreamCompiler().Compile( items, nullptr, stream );

    Compiled out;
    for ( std::size_t offset = 0; offset < stream.Size(); )
    {
      PacketHeader header;
      std::memcpy( &header, stream.Data() + offset, sizeof( header ) );
      if ( header.size == 0 )
        break;
      if ( header.type == PT_Draw )
      {
        PacketDraw draw;
        std::memcpy( &draw, stream.Data() + offset, sizeof( draw ) );
        EXPECT_TRUE( draw.indexed );
        out.indexCounts.push_back( draw.indexCount );
      }
      else if ( header.type == PT_SetUniform )
      {
        PacketSetUniform set;
        std::memcpy( &set, stream.Data() + offset, sizeof( set ) );
        std::vector<Matrix4> values( set.write.arraySize );
        std::memcpy( values.data(), stream.Data() + offset + sizeof( set ), values.size() * sizeof( Matrix4 ) );
        if ( set.write.gpuLocation == 0 )
          out.worlds.push_back( values[0] );
        else
          out.palettes.push_back( values );
      }
      offset += header.size;
    }
    return out;
  }
};

TEST_F( MeshTest, DrawsEachSubMeshOncePerPassWithThePlacementsWorld )
{
  Mesh mesh( device );
  EXPECT_EQ( 0u, mesh.AddSubMesh( quad, quadIndices, MakeMaterial( 1 ) ) );
  EXPECT_EQ( 1u, mesh.AddSubMesh( quad, triangleIndices, MakeMaterial( 2 ) ) );
  EXPECT_EQ( 2u, mesh.GetSubMeshCount() );

  for ( const Matrix4& world : { MatrixMakeTranslation( 1, 2, 3 ), MatrixMakeTranslation( -4, 0, 5 ) } )
  {
    const Compiled compiled = Compile( mesh, world );
    EXPECT_THAT( compiled.indexCounts, testing::UnorderedElementsAre( 6u, 3u, 3u ) );
    EXPECT_THAT( compiled.worlds, testing::ElementsAre( world, world, world ) );
  }
}

TEST_F( MeshTest, OwnsItsBuffersAndMaterials )
{
  std::weak_ptr<Material> watched;
  {
    Mesh mesh( device );
    auto material = MakeMaterial( 1 );
    watched = material;
    ASSERT_TRUE( mesh.AddSubMesh( quad, quadIndices, std::move( material ) ) );
    EXPECT_EQ( 2, device->liveBuffers );
    EXPECT_FALSE( watched.expired() );
  }
  EXPECT_EQ( 0, device->liveBuffers );
  EXPECT_TRUE( watched.expired() );
}

TEST_F( MeshTest, RejectsUnusableInputWithoutCreatingBuffers )
{
  Mesh mesh( device );
  const auto material = MakeMaterial( 1 );
  const std::vector<MeshVertex> none;
  const std::vector<MeshVertex> tooMany( Mesh::MaxVertexCount + 1 );
  const std::vector<uint16> outOfRange = { 0, 1, 4 };
  const std::vector<uint16> partTriangle = { 0, 1 };

  EXPECT_FALSE( mesh.AddSubMesh( none, triangleIndices, material ) );
  EXPECT_FALSE( mesh.AddSubMesh( tooMany, triangleIndices, material ) );
  EXPECT_FALSE( mesh.AddSubMesh( quad, {}, material ) );
  EXPECT_FALSE( mesh.AddSubMesh( quad, partTriangle, material ) );
  EXPECT_FALSE( mesh.AddSubMesh( quad, outOfRange, material ) );
  EXPECT_FALSE( mesh.AddSubMesh( quad, quadIndices, nullptr ) );
  EXPECT_FALSE( mesh.AddSubMesh( quad, quadIndices, MakeMaterial( 0 ) ) );
  auto withoutShader = std::make_shared<Material>( "bare" );
  withoutShader->CreatePass();
  EXPECT_FALSE( mesh.AddSubMesh( quad, quadIndices, withoutShader ) );

  EXPECT_EQ( 0u, mesh.GetSubMeshCount() );
  EXPECT_EQ( 0, device->liveBuffers );
}

TEST_F( MeshTest, TakesTheMostVerticesSixteenBitIndicesCanAddress )
{
  Mesh mesh( device );
  const std::vector<MeshVertex> most( Mesh::MaxVertexCount );
  const std::vector<uint16> lastTriangle = { 65533, 65534, 65535 };
  EXPECT_TRUE( mesh.AddSubMesh( most, lastTriangle, MakeMaterial( 1 ) ) );
}

/// Two joints, the second a unit above the first.
Skeleton TwoJoints()
{
  Joint root;
  Joint child;
  child.parent = 0;
  child.referencePose.translation = Vector4( 0, 1, 0 );
  child.inverseBind = MatrixMakeTranslation( 0, -1, 0 );
  return Skeleton::Create( { root, child } ).value();
}

TEST_F( MeshTest, PaletteIsTheModelPoseTimesTheInverseBind )
{
  const Skeleton skeleton = TwoJoints();

  const JointPalette bound = MakeJointPalette( skeleton, skeleton.GetReferencePose() );
  ASSERT_TRUE( bound );
  EXPECT_THAT( *bound, testing::ElementsAre( Matrix4::Identity, Matrix4::Identity ) );

  std::vector<JointPose> pose = skeleton.GetReferencePose();
  pose[0].translation = Vector4( 2, 0, 0 );
  pose[1].translation = Vector4( 0, 3, 0 );
  const JointPalette posed = MakeJointPalette( skeleton, pose );
  ASSERT_TRUE( posed );
  EXPECT_THAT( *posed, testing::ElementsAre( MatrixMakeTranslation( 2, 0, 0 ), MatrixMakeTranslation( 2, 2, 0 ) ) );

  EXPECT_FALSE( MakeJointPalette( skeleton, std::vector<JointPose>( 1 ) ) );
  const Skeleton most = Skeleton::Create( std::vector<Joint>( MaxSkinningJoints ) ).value();
  EXPECT_TRUE( MakeJointPalette( most, most.GetReferencePose() ) );
  const Skeleton tooMany = Skeleton::Create( std::vector<Joint>( MaxSkinningJoints + 1 ) ).value();
  EXPECT_FALSE( MakeJointPalette( tooMany, tooMany.GetReferencePose() ) );
}

TEST_F( MeshTest, EachInstanceKeepsItsPaletteUntilCompiled )
{
  Mesh mesh( device );
  ASSERT_TRUE( mesh.AddSkinnedSubMesh( quad, quadSkin, quadIndices, MakeSkinnedMaterial() ) );
  ASSERT_TRUE( mesh.AddSkinnedSubMesh( quad, quadSkin, triangleIndices, MakeSkinnedMaterial() ) );

  const auto palette = []( float x )
  {
    return std::make_shared<const std::vector<Matrix4>>(
      std::vector<Matrix4>{ MatrixMakeTranslation( x, 0, 0 ), MatrixMakeTranslation( x, 1, 0 ) } );
  };
  JointPalette first = palette( 1 );
  JointPalette second = palette( 2 );
  const auto firstMatrices = *first;
  const auto secondMatrices = *second;

  DrawItemList items;
  mesh.EmitDrawItems( items, Matrix4::Identity, 0, first );
  mesh.EmitDrawItems( items, Matrix4::Identity, 0, second );
  EXPECT_EQ( 3, first.use_count() ); // Both submeshes share the instance's palette.
  first.reset();                     // The items keep it alive.
  second.reset();

  const Compiled compiled = Compile( items );
  EXPECT_EQ( 4u, compiled.indexCounts.size() );
  // Uniforms that a draw shares with the one before it are not written again.
  EXPECT_THAT( compiled.palettes, testing::Contains( firstMatrices ) );
  EXPECT_THAT( compiled.palettes, testing::Contains( secondMatrices ) );
}

TEST_F( MeshTest, LeavesOutSkinnedSubMeshesWithoutAPaletteThatFits )
{
  Mesh mesh( device );
  ASSERT_TRUE( mesh.AddSkinnedSubMesh( quad, quadSkin, quadIndices, MakeSkinnedMaterial() ) );
  ASSERT_TRUE( mesh.AddSubMesh( quad, triangleIndices, MakeMaterial( 1 ) ) );

  EXPECT_THAT( Compile( mesh, Matrix4::Identity ).indexCounts, testing::ElementsAre( 3u ) );

  DrawItemList items;
  mesh.EmitDrawItems( items, Matrix4::Identity, 0,
                      std::make_shared<const std::vector<Matrix4>>( 1, Matrix4::Identity ) );
  EXPECT_THAT( Compile( items ).indexCounts, testing::ElementsAre( 3u ) );
}

TEST_F( MeshTest, RejectsUnusableSkinWeights )
{
  Mesh mesh( device );
  const auto material = MakeSkinnedMaterial();
  const auto with = [&]( const MeshSkinWeights& bad )
  {
    auto skin = quadSkin;
    skin[2] = bad;
    return mesh.AddSkinnedSubMesh( quad, skin, quadIndices, material );
  };
  const float nan = std::numeric_limits<float>::quiet_NaN();
  const uint16 past = static_cast<uint16>( MaxSkinningJoints );

  EXPECT_FALSE( mesh.AddSkinnedSubMesh( quad, std::span( quadSkin ).first( 3 ), quadIndices, material ) );
  EXPECT_FALSE( with( { { 0, 0, 0, 0 }, { 0, 0, 0, 0 } } ) );
  EXPECT_FALSE( with( { { 0, 0, 0, 0 }, { 2, -1, 0, 0 } } ) );
  EXPECT_FALSE( with( { { 0, 0, 0, 0 }, { nan, 0, 0, 0 } } ) );
  EXPECT_FALSE( with( { { past, 0, 0, 0 }, { 1, 0, 0, 0 } } ) );
  EXPECT_EQ( 0, device->liveBuffers );
  // A joint without weight is not used, so its index does not matter.
  EXPECT_TRUE( with( { { 0, past, 0, 0 }, { 1, 0, 0, 0 } } ) );
}
} // namespace
