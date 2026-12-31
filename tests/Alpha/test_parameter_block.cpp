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

// For blocks and bindings the test expects to exist.
ParameterBlock Block( const ParameterLayout& layout )
{
  auto block = ParameterBlock::Create( layout );
  EXPECT_TRUE( block.has_value() );
  return *block;
}

ParameterBindings Bind( const ParameterLayout& layout, const UniformDefinitionMap& schema, std::int32_t unit = 0 )
{
  auto bindings = ParameterBindings::Create( layout, schema, unit );
  EXPECT_TRUE( bindings.has_value() );
  return *bindings;
}

TEST( ParameterBlock, ReusesLayoutAcrossProgramsAndSnapshotsNumericValues )
{
  ParameterLayout layout;
  const auto scale = layout.Add<float>( "scale" );
  auto block = Block( layout );
  UniformDefinitionMap schema{ { "scale", Definition( UT_FLOAT1, 2 ) } };
  const auto first = Bind( layout, schema );
  schema["scale"].logicalIndex = 8;
  const auto second = Bind( layout, schema );

  block.Set( *scale, 3.0f );
  auto snapshot = block.Snapshot();
  block.Set( *scale, 9.0f );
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
  auto block = Block( layout );
  Matrix4 matrices[2];
  matrices[0].SetIdentity();
  matrices[1].SetIdentity();
  matrices[1][3] = 7;
  block.SetArray( *bones, matrices );
  block.Set( *image, nullptr );
  const auto bindings = Bind( layout, { { "bones[0]", Definition( UT_MATRIX_4X4, 1, 2 ) },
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

std::size_t EntryCount( const ParameterBlock& block )
{
  std::size_t count = 0;
  block.Visit( [&]( const ParameterBlock::View& ) { ++count; } );
  return count;
}

std::vector<std::uint8_t> Bytes( const ParameterBlock& block )
{
  std::vector<std::uint8_t> bytes;
  block.Visit( [&]( const ParameterBlock::View& value )
  { bytes.insert( bytes.end(), value.bytes.begin(), value.bytes.end() ); } );
  return bytes;
}

TEST( ParameterBlock, RejectsInvalidDeclarationsKeysCountsAndBindings )
{
  ParameterLayout layout;
  const auto key = layout.Add<float>( "x", 2 );
  ASSERT_TRUE( key );
  EXPECT_FALSE( layout.Add<int32>( "x" ) );
  EXPECT_FALSE( layout.Add<Matrix4>( "large", 1024 ) );
  EXPECT_FALSE( layout.Add<float>( "" ) );
  EXPECT_FALSE( layout.Add<float>( "none", 0 ) );
  EXPECT_FALSE( layout.Add<Texture*>( "images", 2 ) );
  ParameterLayout other;
  const auto foreign = other.Add<float>( "x" );
  ASSERT_TRUE( foreign );
  auto block = Block( layout );
  EXPECT_FALSE( layout.Add<float>( "late" ) );
  // Rejected declarations left only "x" behind.
  EXPECT_EQ( 1u, EntryCount( block ) );
  EXPECT_EQ( 1u, EntryCount( Block( layout ) ) );

  float data[3]{ 4, 5, 6 };
  EXPECT_TRUE( block.SetArray( *key, data, 2 ) );
  const auto before = Bytes( block );
  EXPECT_FALSE( block.Set( *foreign, 7.0f ) );
  EXPECT_FALSE( block.Set( *key, 7.0f ) );
  float changed[3]{ 7, 8, 9 };
  EXPECT_FALSE( block.SetArray( *key, changed, 1 ) );
  EXPECT_FALSE( block.SetArray( *key, changed, 3 ) );
  EXPECT_FALSE( block.SetArray( *key, changed, 0 ) );
  EXPECT_FALSE( block.SetArray( *key, nullptr, 2 ) );
  EXPECT_EQ( before, Bytes( block ) );

  UniformDefinitionMap schema;
  EXPECT_FALSE( ParameterBindings::Create( layout, schema ) );
  schema["x"] = Definition( UT_FLOAT1, 0, 1 );
  EXPECT_FALSE( ParameterBindings::Create( layout, schema ) );
  schema["x"] = Definition( UT_INT1, 0, 2 );
  EXPECT_FALSE( ParameterBindings::Create( layout, schema ) );
  schema["x"] = Definition( UT_FLOAT1, 0, 2 );
  EXPECT_FALSE( ParameterBindings::Create( layout, schema, -1 ) );
  const auto bindings = Bind( layout, schema );
  RenderStream stream;
  EXPECT_FALSE( bindings.Write( Block( other ), stream ) );
  EXPECT_EQ( 0u, stream.Size() );
  EXPECT_TRUE( bindings.Write( block, stream ) );
  const auto written = stream.Size();
  EXPECT_FALSE( bindings.Write( Block( other ), stream ) );
  EXPECT_EQ( written, stream.Size() );
}

TEST( ParameterBlock, IncompleteSchemasAndTextureUnitOverflowYieldNoBindings )
{
  ParameterLayout layout;
  layout.Add<float>( "scale" );
  layout.Add<Texture*>( "base" );
  layout.Add<Texture*>( "normal" );
  UniformDefinitionMap schema{ { "scale", Definition( UT_FLOAT1, 1 ) },
                               { "base", Definition( UT_SAMPLER2D, 2 ) } };
  EXPECT_FALSE( ParameterBindings::Create( layout, schema ) );
  schema["normal"] = Definition( UT_SAMPLER2D, 4 );
  EXPECT_FALSE( ParameterBindings::Create( layout, schema, INT32_MAX ) );
  EXPECT_TRUE( ParameterBindings::Create( layout, schema, INT32_MAX - 1 ) );
}

TEST( ParameterBlock, ReadTextureRejectsNumericValues )
{
  ParameterLayout layout;
  layout.Add<float>( "scale" );
  int visited = 0;
  Block( layout ).Visit( [&]( const ParameterBlock::View& value )
  {
    ++visited;
    EXPECT_FALSE( ParameterBindings::ReadTexture( value ) );
  } );
  EXPECT_EQ( 1, visited );
}
} // namespace

TEST( ParameterBlock, ArrayAliasesAreUniqueAndResolveBothWays )
{
  for ( const std::string name : { "bones", "bones[0]" } )
  {
    const std::string alias = name == "bones" ? "bones[0]" : "bones";
    ParameterLayout layout;
    const auto key = layout.Add<float>( name, 2 );
    ASSERT_TRUE( key );
    EXPECT_FALSE( layout.Add<float>( alias, 2 ) );
    auto block = Block( layout );
    const float values[] = { 1, 2 };
    EXPECT_TRUE( block.SetArray( *key, values, 2 ) );
    UniformDefinitionMap schema{ { alias, Definition( UT_FLOAT1, 4, 2 ) } };
    for ( int location : { 4, 7 } )
    {
      if ( location == 7 )
        schema[name] = Definition( UT_FLOAT1, 7, 2 );
      RenderStream stream;
      EXPECT_TRUE( Bind( layout, schema ).Write( block, stream ) );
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
  const auto key = source.Add<float>( "x" );
  ASSERT_TRUE( key );
  ParameterLayout destination( std::move( source ) );
  EXPECT_FALSE( source.Add<float>( "y" ) );
  EXPECT_FALSE( ParameterBlock::Create( source ) );
  EXPECT_FALSE( ParameterBindings::Create( source, {} ) );

  auto block = Block( destination );
  EXPECT_TRUE( block.Set( *key, 1.0f ) );
  ParameterBlock moved( std::move( block ) );
  EXPECT_FALSE( block.Set( *key, 2.0f ) );
  EXPECT_EQ( 0u, EntryCount( block ) );
  EXPECT_EQ( 1u, EntryCount( moved ) );
  RenderStream stream;
  EXPECT_FALSE( Bind( destination, { { "x", Definition( UT_FLOAT1, 0 ) } } ).Write( block, stream ) );
  EXPECT_EQ( 0u, stream.Size() );
}

TEST( ParameterBlock, FixedEntriesHaveDefaultsAndRejectedWritesPreserveTheWholeArray )
{
  ParameterLayout layout;
  const auto key = layout.Add<float>( "weights", 2 );
  layout.Add<Texture*>( "image" );
  auto block = Block( layout );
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
        const auto texture = ParameterBindings::ReadTexture( value );
        ASSERT_TRUE( texture );
        EXPECT_EQ( nullptr, *texture );
      }
    } );
    EXPECT_EQ( 2u, visited );
  };
  check( 0, 0 );
  const float weights[] = { 2, 3 };
  block.SetArray( *key, weights );
  const float shortArray[] = { 9 };
  EXPECT_FALSE( block.SetArray( *key, shortArray ) );
  check( 2, 3 );
}

TEST( ParameterBlock, BindingsChooseUnitsForTheSameSnapshot )
{
  ParameterLayout layout;
  layout.Add<float>( "scale" );
  layout.Add<Texture*>( "base" );
  layout.Add<Texture*>( "normal" );
  auto snapshot = Block( layout ).Snapshot();
  UniformDefinitionMap schema{ { "scale", Definition( UT_FLOAT1, 1 ) },
                               { "base", Definition( UT_SAMPLER2D, 2 ) },
                               { "normal", Definition( UT_SAMPLER2D, 4 ) } };
  for ( int first : { 0, 3 } )
  {
    RenderStream stream;
    Bind( layout, schema, first ).Write( *snapshot, stream );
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
