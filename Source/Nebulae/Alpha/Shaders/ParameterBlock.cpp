#include "ParameterBlock.h"

namespace Nebulae
{
ParameterBindings::ParameterBindings( const ParameterLayout& layout, const UniformDefinitionMap& schema )
  : m_layout( layout.Freeze() )
{
  for ( const auto& entry : m_layout->entries )
  {
    auto it = schema.find( entry.name );
    if ( it == schema.end() )
      it = schema.find( entry.name + "[0]" );
    if ( it == schema.end() || !it->second.IsValid() || it->second.type != entry.type ||
         it->second.arraySize < entry.capacity || it->second.logicalIndex > INT32_MAX )
      throw std::invalid_argument( "Missing or incompatible shader parameter " + entry.name );
    m_locations.push_back( static_cast<std::int32_t>( it->second.logicalIndex ) );
  }
}

void ParameterBindings::Write( const ParameterBlock& block, RenderStream& stream ) const
{
  if ( !m_layout || m_layout != block.m_layout )
    throw std::invalid_argument( "Incompatible parameter block" );
  block.Visit( [&]( const ParameterBlock::View& value )
  {
    const auto location = m_locations[value.index];
    if ( value.type == UT_SAMPLER2D )
    {
      PacketSetSampler packet{};
      packet.header.type = PT_SetSampler;
      packet.write = { location, value.unit, value.texture };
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
