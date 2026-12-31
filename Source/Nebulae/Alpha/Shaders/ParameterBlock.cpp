#include "ParameterBlock.h"

namespace Nebulae
{
bool ParameterBindings::ReadTexture( const ParameterBlock::View& value, const Texture*& texture )
{
  if ( value.type != UT_SAMPLER2D || value.bytes.size() != sizeof( texture ) )
    return false;
  std::memcpy( &texture, value.bytes.data(), sizeof( texture ) );
  return true;
}

ParameterBindings::ParameterBindings( const ParameterLayout& layout, const UniformDefinitionMap& schema,
                                      std::int32_t firstTextureUnit )
  : m_firstTextureUnit( firstTextureUnit )
{
  const auto data = layout.Freeze();
  if ( !data || firstTextureUnit < 0 )
    return;
  std::vector<std::int32_t> locations;
  std::int64_t nextUnit = firstTextureUnit;
  for ( const auto& entry : data->entries )
  {
    if ( entry.type == UT_SAMPLER2D && nextUnit++ > INT32_MAX )
      return;
    auto it = FindUniformDefinition( schema, entry.name );
    if ( it == schema.end() || !it->second.IsValid() || it->second.type != entry.type ||
         it->second.arraySize < entry.count || it->second.logicalIndex > INT32_MAX )
      return;
    locations.push_back( static_cast<std::int32_t>( it->second.logicalIndex ) );
  }
  // Publish only a complete preparation, so partial bindings stay invalid.
  m_locations = std::move( locations );
  m_layout = data;
}

bool ParameterBindings::Write( const ParameterBlock& block, RenderStream& stream ) const
{
  if ( !m_layout || m_layout != block.m_layout )
    return false;
  std::int64_t nextUnit = m_firstTextureUnit;
  // Add bounds every packet and preparation bounds every unit, so no write below is expected to fail.
  bool written = true;
  block.Visit( [&]( const ParameterBlock::View& value )
  {
    const auto location = m_locations[value.index];
    if ( value.type == UT_SAMPLER2D )
    {
      PacketSetSampler packet{};
      packet.header.type = PT_SetSampler;
      const Texture* texture = nullptr;
      const bool read = ReadTexture( value, texture );
      packet.write = { location, static_cast<std::int32_t>( nextUnit++ ), texture };
      written = read && stream.Write( packet ) && written;
      return;
    }
    PacketSetUniform packet{};
    packet.header.type = PT_SetUniform;
    packet.write = { location, value.type, value.count, static_cast<std::uint16_t>( value.bytes.size() ) };
    written = stream.WritePayload( packet, value.bytes.data(), value.bytes.size() ) && written;
  } );
  return written;
}
} // namespace Nebulae
