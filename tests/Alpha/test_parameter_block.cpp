#include <Nebulae/Alpha/Shaders/ParameterBlock.h>
#include <gtest/gtest.h>

using namespace Nebulae;

namespace
{
UniformDefinitionBase Definition( UniformType type, std::size_t location, std::size_t count = 1 )
{
  UniformDefinitionBase def;
  def.type = type;
  def.logicalIndex = location;
  def.arraySize = count;
  return def;
}

TEST( ParameterBlock, ReusesLayoutAcrossProgramsAndSnapshotsNumericValues )
{
  ParameterLayout layout;
  const auto scale = layout.Add<float>( "scale" );
  ParameterBlock block( layout );
  UniformDefinitionMap schema{ { "scale", Definition( UT_FLOAT1, 2 ) } };
  ParameterBindings first( layout, schema );
  schema["scale"].logicalIndex = 8;
  ParameterBindings second( layout, schema );

  block.Set( scale, 3.0f );
  auto snapshot = block.Snapshot();
  block.Set( scale, 9.0f );
  RenderStream stream;
  first.Write( *snapshot, stream );
  second.Write( block, stream );
  const auto stride = sizeof( PacketSetUniform ) + sizeof( float );
  ASSERT_EQ( 2 * stride, stream.Size() );
  for ( int i = 0; i < 2; ++i )
  {
    PacketSetUniform packet;
    const auto* data = stream.Data() + i * stride;
    std::memcpy( &packet, data, sizeof( packet ) );
    EXPECT_EQ( PT_SetUniform, packet.header.type );
    EXPECT_EQ( i ? 8 : 2, packet.write.gpuLocation );
    float value;
    std::memcpy( &value, data + sizeof( packet ), sizeof( value ) );
    EXPECT_FLOAT_EQ( i ? 9.0f : 3.0f, value );
  }
}

TEST( ParameterBlock, WritesMatrixArraysAndSamplers )
{
  ParameterLayout layout;
  auto bones = layout.Add<Matrix4>( "bones", 2 );
  auto image = layout.Add<Texture*>( "image" );
  ParameterBlock block( layout );
  Matrix4 matrices[2];
  matrices[0].SetIdentity();
  matrices[1].SetIdentity();
  matrices[1][3] = 7;
  block.SetArray( bones, matrices );
  block.Set( image, nullptr );
  ParameterBindings bindings( layout, { { "bones[0]", Definition( UT_MATRIX_4X4, 1, 2 ) },
                                        { "image", Definition( UT_SAMPLER2D, 5 ) } }, 3 );
  RenderStream stream;
  bindings.Write( block, stream );
  ASSERT_EQ( sizeof( PacketSetUniform ) + sizeof( matrices ) + sizeof( PacketSetSampler ), stream.Size() );
  PacketSetUniform packet;
  std::memcpy( &packet, stream.Data(), sizeof( packet ) );
  EXPECT_EQ( 2, packet.write.arraySize );
  EXPECT_EQ( sizeof( matrices ), packet.write.payloadBytes );
  EXPECT_EQ( 0, std::memcmp( matrices, stream.Data() + sizeof( packet ), sizeof( matrices ) ) );
  PacketSetSampler sampler;
  std::memcpy( &sampler, stream.Data() + sizeof( packet ) + sizeof( matrices ), sizeof( sampler ) );
  EXPECT_EQ( PT_SetSampler, sampler.header.type );
  EXPECT_EQ( 5, sampler.write.gpuLocation );
  EXPECT_EQ( 3, sampler.write.unit );
}

TEST( ParameterBlock, RejectsInvalidDeclarationsKeysCountsAndBindings )
{
  ParameterLayout layout;
  auto key = layout.Add<float>( "x", 2 );
  EXPECT_THROW( layout.Add<int32>( "x" ), std::invalid_argument );
  EXPECT_THROW( layout.Add<Matrix4>( "large", 1024 ), std::invalid_argument );
  ParameterLayout other;
  auto foreign = other.Add<float>( "x" );
  ParameterBlock block( layout );
  EXPECT_THROW( layout.Add<float>( "late" ), std::logic_error );
  EXPECT_THROW( block.Set( foreign, 5.0f ), std::invalid_argument );
  float data[3]{};
  EXPECT_THROW( block.Set( key, 1.0f ), std::invalid_argument );
  EXPECT_THROW( block.SetArray( key, data, 1 ), std::invalid_argument );
  EXPECT_THROW( block.SetArray( key, data, 3 ), std::invalid_argument );
  EXPECT_THROW( block.SetArray( key, data, 0 ), std::invalid_argument );
  UniformDefinitionMap schema;
  EXPECT_THROW( ParameterBindings( layout, schema ), std::invalid_argument );
  schema["x"] = Definition( UT_FLOAT1, 0, 1 );
  EXPECT_THROW( ParameterBindings( layout, schema ), std::invalid_argument );
  schema["x"] = Definition( UT_INT1, 0, 2 );
  EXPECT_THROW( ParameterBindings( layout, schema ), std::invalid_argument );
  schema["x"] = Definition( UT_FLOAT1, 0, 2 );
  ParameterBindings bindings( layout, schema );
  RenderStream stream;
  EXPECT_THROW( bindings.Write( ParameterBlock( other ), stream ), std::invalid_argument );
  EXPECT_EQ( 0u, stream.Size() );
}
} // namespace

TEST( ParameterBlock, ArrayAliasesAreUniqueAndResolveBothWays )
{
  for ( const std::string name : { "bones", "bones[0]" } )
  {
    const std::string alias = name == "bones" ? "bones[0]" : "bones";
    ParameterLayout layout;
    auto key = layout.Add<float>( name, 2 );
    EXPECT_THROW( layout.Add<float>( alias, 2 ), std::invalid_argument );
    ParameterBlock block( layout );
    const float values[] = { 1, 2 };
    block.SetArray( key, values, 2 );
    UniformDefinitionMap schema{ { alias, Definition( UT_FLOAT1, 4, 2 ) } };
    for ( int location : { 4, 7 } )
    {
      if ( location == 7 )
        schema[name] = Definition( UT_FLOAT1, 7, 2 );
      RenderStream stream;
      ParameterBindings( layout, schema ).Write( block, stream );
      PacketSetUniform packet;
      ASSERT_EQ( sizeof( packet ) + sizeof( values ), stream.Size() );
      std::memcpy( &packet, stream.Data(), sizeof( packet ) );
      EXPECT_EQ( location, packet.write.gpuLocation );
    }
  }
}

TEST( ParameterBlock, MovedLayoutRejectsUseOfSource )
{
  ParameterLayout source;
  auto key = source.Add<float>( "x" );
  ParameterLayout destination( std::move( source ) );
  EXPECT_THROW( source.Add<float>( "y" ), std::logic_error );
  EXPECT_THROW( ParameterBlock{ source }, std::logic_error );
  EXPECT_THROW( ParameterBindings( source, {} ), std::logic_error );
  ParameterBlock block( destination );
  block.Set( key, 1.0f );
}

TEST( ParameterBlock, FixedEntriesHaveDefaultsAndRejectedWritesPreserveTheWholeArray )
{
  ParameterLayout layout;
  const auto key = layout.Add<float>( "weights", 2 );
  layout.Add<Texture*>( "image" );
  ParameterBlock block( layout );
  const auto check = [&]( float a, float b )
  {
    unsigned visited = 0;
    block.Visit( [&]( const ParameterBlock::View& value )
    {
      ++visited;
      if ( value.index == 0 )
      {
        EXPECT_EQ( 2u, value.count );
        float actual[2];
        ASSERT_EQ( sizeof( actual ), value.bytes.size() );
        std::memcpy( actual, value.bytes.data(), sizeof( actual ) );
        EXPECT_EQ( a, actual[0] );
        EXPECT_EQ( b, actual[1] );
      }
      else
      {
        EXPECT_EQ( 1u, value.count );
        EXPECT_EQ( nullptr, ParameterBindings::ReadTexture( value ) );
      }
    } );
    EXPECT_EQ( 2u, visited );
  };
  check( 0, 0 );
  const float weights[] = { 2, 3 };
  block.SetArray( key, weights );
  const float shortArray[] = { 9 };
  EXPECT_THROW( block.SetArray( key, shortArray ), std::invalid_argument );
  check( 2, 3 );
}

TEST( ParameterBlock, BindingsChooseUnitsForTheSameSnapshot )
{
  ParameterLayout layout;
  layout.Add<float>( "scale" );
  layout.Add<Texture*>( "base" );
  layout.Add<Texture*>( "normal" );
  auto snapshot = ParameterBlock( layout ).Snapshot();
  UniformDefinitionMap schema{ { "scale", Definition( UT_FLOAT1, 1 ) },
                               { "base", Definition( UT_SAMPLER2D, 2 ) },
                               { "normal", Definition( UT_SAMPLER2D, 4 ) } };
  for ( int first : { 0, 3 } )
  {
    RenderStream stream;
    ParameterBindings( layout, schema, first ).Write( *snapshot, stream );
    const auto offset = sizeof( PacketSetUniform ) + sizeof( float );
    ASSERT_EQ( offset + 2 * sizeof( PacketSetSampler ), stream.Size() );
    for ( int i = 0; i < 2; ++i )
    {
      PacketSetSampler packet;
      std::memcpy( &packet, stream.Data() + offset + i * sizeof( packet ), sizeof( packet ) );
      EXPECT_EQ( first + i, packet.write.unit );
      EXPECT_EQ( i == 0 ? 2 : 4, packet.write.gpuLocation );
    }
  }
}
