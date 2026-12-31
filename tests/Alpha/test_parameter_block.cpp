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
  auto key = layout.Add<float>( "x", 2 );
  EXPECT_TRUE( key.IsValid() );
  EXPECT_FALSE( layout.Add<int32>( "x" ).IsValid() );
  EXPECT_FALSE( layout.Add<Matrix4>( "large", 1024 ).IsValid() );
  EXPECT_FALSE( layout.Add<float>( "" ).IsValid() );
  EXPECT_FALSE( layout.Add<float>( "none", 0 ).IsValid() );
  EXPECT_FALSE( layout.Add<Texture*>( "images", 2 ).IsValid() );
  ParameterLayout other;
  auto foreign = other.Add<float>( "x" );
  ParameterBlock block( layout );
  EXPECT_TRUE( block.IsValid() );
  const auto late = layout.Add<float>( "late" );
  EXPECT_FALSE( late.IsValid() );
  // Rejected declarations left only "x" behind.
  EXPECT_EQ( 1u, EntryCount( block ) );
  EXPECT_EQ( 1u, EntryCount( ParameterBlock( layout ) ) );

  float data[3]{ 4, 5, 6 };
  EXPECT_TRUE( block.SetArray( key, data, 2 ) );
  const auto before = Bytes( block );
  EXPECT_FALSE( block.Set( foreign, 7.0f ) );
  EXPECT_FALSE( block.Set( late, 7.0f ) );
  EXPECT_FALSE( block.Set( ParameterLayout::Key<float>{}, 7.0f ) );
  EXPECT_FALSE( block.Set( key, 7.0f ) );
  float changed[3]{ 7, 8, 9 };
  EXPECT_FALSE( block.SetArray( key, changed, 1 ) );
  EXPECT_FALSE( block.SetArray( key, changed, 3 ) );
  EXPECT_FALSE( block.SetArray( key, changed, 0 ) );
  EXPECT_FALSE( block.SetArray( key, nullptr, 2 ) );
  EXPECT_EQ( before, Bytes( block ) );

  RenderStream stream;
  UniformDefinitionMap schema;
  const auto expectUnusable = [&]( const ParameterBindings& bindings )
  {
    EXPECT_FALSE( bindings.IsValid() );
    EXPECT_FALSE( bindings.Write( block, stream ) );
    EXPECT_EQ( 0u, stream.Size() );
  };
  expectUnusable( ParameterBindings( layout, schema ) );
  schema["x"] = Definition( UT_FLOAT1, 0, 1 );
  expectUnusable( ParameterBindings( layout, schema ) );
  schema["x"] = Definition( UT_INT1, 0, 2 );
  expectUnusable( ParameterBindings( layout, schema ) );
  schema["x"] = Definition( UT_FLOAT1, 0, 2 );
  expectUnusable( ParameterBindings( layout, schema, -1 ) );
  ParameterBindings bindings( layout, schema );
  EXPECT_TRUE( bindings.IsValid() );
  EXPECT_FALSE( bindings.Write( ParameterBlock( other ), stream ) );
  EXPECT_EQ( 0u, stream.Size() );
  EXPECT_TRUE( bindings.Write( block, stream ) );
  const auto written = stream.Size();
  EXPECT_FALSE( bindings.Write( ParameterBlock( other ), stream ) );
  EXPECT_EQ( written, stream.Size() );
}

TEST( ParameterBlock, IncompleteBindingsAndTextureUnitOverflowWriteNothing )
{
  ParameterLayout layout;
  layout.Add<float>( "scale" );
  layout.Add<Texture*>( "base" );
  layout.Add<Texture*>( "normal" );
  ParameterBlock block( layout );
  UniformDefinitionMap schema{ { "scale", Definition( UT_FLOAT1, 1 ) },
                               { "base", Definition( UT_SAMPLER2D, 2 ) } };
  RenderStream stream;
  ParameterBindings missingLast( layout, schema );
  EXPECT_FALSE( missingLast.IsValid() );
  EXPECT_FALSE( missingLast.Write( block, stream ) );
  schema["normal"] = Definition( UT_SAMPLER2D, 4 );
  ParameterBindings overflow( layout, schema, INT32_MAX );
  EXPECT_FALSE( overflow.IsValid() );
  EXPECT_FALSE( overflow.Write( block, stream ) );
  EXPECT_EQ( 0u, stream.Size() );
  EXPECT_TRUE( ParameterBindings( layout, schema, INT32_MAX - 1 ).IsValid() );
}

TEST( ParameterBlock, ReadTextureRejectsNumericValues )
{
  ParameterLayout layout;
  layout.Add<float>( "scale" );
  int visited = 0;
  ParameterBlock( layout ).Visit( [&]( const ParameterBlock::View& value )
  {
    ++visited;
    const Texture* sentinel = reinterpret_cast<const Texture*>( &visited );
    const Texture* texture = sentinel;
    EXPECT_FALSE( ParameterBindings::ReadTexture( value, texture ) );
    EXPECT_EQ( sentinel, texture );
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
    auto key = layout.Add<float>( name, 2 );
    EXPECT_FALSE( layout.Add<float>( alias, 2 ).IsValid() );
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
  EXPECT_FALSE( source.Add<float>( "y" ).IsValid() );
  ParameterBlock fromSource{ source };
  EXPECT_FALSE( fromSource.IsValid() );
  EXPECT_FALSE( fromSource.Set( key, 1.0f ) );
  EXPECT_EQ( 0u, EntryCount( fromSource ) );
  ParameterBindings sourceBindings( source, {} );
  EXPECT_FALSE( sourceBindings.IsValid() );
  RenderStream stream;
  EXPECT_FALSE( sourceBindings.Write( fromSource, stream ) );
  ParameterBlock block( destination );
  EXPECT_TRUE( block.Set( key, 1.0f ) );

  ParameterBlock moved( std::move( block ) );
  EXPECT_TRUE( moved.IsValid() );
  EXPECT_FALSE( block.IsValid() );
  EXPECT_FALSE( block.Set( key, 2.0f ) );
  EXPECT_EQ( 0u, EntryCount( block ) );
  ParameterBindings bindings( destination, { { "x", Definition( UT_FLOAT1, 0 ) } } );
  EXPECT_FALSE( bindings.Write( block, stream ) );
  EXPECT_EQ( 0u, stream.Size() );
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
        const Texture* texture = reinterpret_cast<const Texture*>( &visited );
        EXPECT_TRUE( ParameterBindings::ReadTexture( value, texture ) );
        EXPECT_EQ( nullptr, texture );
      }
    } );
    EXPECT_EQ( 2u, visited );
  };
  check( 0, 0 );
  const float weights[] = { 2, 3 };
  block.SetArray( key, weights );
  const float shortArray[] = { 9 };
  EXPECT_FALSE( block.SetArray( key, shortArray ) );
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
