#include "ParameterBlock.h"

namespace Nebulae
{
const Texture* ParameterBindings::ReadTexture( const ParameterBlock::View& value )
{
  const Texture* texture;
  if ( value.type != UT_SAMPLER2D || value.bytes.size() != sizeof( texture ) )
    throw std::invalid_argument( "Expected a texture parameter" );
  std::memcpy( &texture, value.bytes.data(), sizeof( texture ) );
  return texture;
}

ParameterBindings::ParameterBindings( const ParameterLayout& layout, const UniformDefinitionMap& schema,
                                      std::int32_t firstTextureUnit )
  : m_layout( layout.Freeze() ), m_firstTextureUnit( firstTextureUnit )
{
  if ( firstTextureUnit < 0 )
    throw std::invalid_argument( "Invalid first texture unit" );
  std::int64_t nextUnit = firstTextureUnit;
  for ( const auto& entry : m_layout->entries )
  {
    if ( entry.type == UT_SAMPLER2D && nextUnit++ > INT32_MAX )
      throw std::invalid_argument( "Texture unit overflow" );
    auto it = FindUniformDefinition( schema, entry.name );
    if ( it == schema.end() || !it->second.IsValid() || it->second.type != entry.type ||
         it->second.arraySize < entry.count || it->second.logicalIndex > INT32_MAX )
      throw std::invalid_argument( "Missing or incompatible shader parameter " + entry.name );
    m_locations.push_back( static_cast<std::int32_t>( it->second.logicalIndex ) );
  }
}

void ParameterBindings::Write( const ParameterBlock& block, RenderStream& stream ) const
{
  if ( !m_layout || m_layout != block.m_layout )
    throw std::invalid_argument( "Incompatible parameter block" );
  std::int64_t nextUnit = m_firstTextureUnit;
  block.Visit( [&]( const ParameterBlock::View& value )
  {
    const auto location = m_locations[value.index];
    if ( value.type == UT_SAMPLER2D )
    {
      PacketSetSampler packet{};
      packet.header.type = PT_SetSampler;
      packet.write = { location, static_cast<std::int32_t>( nextUnit++ ), ReadTexture( value ) };
      stream.Write( packet );
      return;
    }
    PacketSetUniform packet{};
    packet.header.type = PT_SetUniform;
    packet.write = { location, value.type, value.count, static_cast<std::uint16_t>( value.bytes.size() ) };
    stream.WritePayload( packet, value.bytes.data(), value.bytes.size() );
  } );
}
} // namespace Nebulae
