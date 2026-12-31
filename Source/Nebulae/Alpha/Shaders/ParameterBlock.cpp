#include "ParameterBlock.h"

namespace Nebulae
{
std::optional<const Texture*> ParameterBindings::ReadTexture( const ParameterBlock::View& value )
{
  const Texture* texture;
  if ( value.type != UT_SAMPLER2D || value.bytes.size() != sizeof( texture ) )
    return std::nullopt;
  std::memcpy( &texture, value.bytes.data(), sizeof( texture ) );
  return texture;
}

std::optional<ParameterBindings> ParameterBindings::Create( const ParameterLayout& layout,
                                                            const UniformDefinitionMap& schema,
                                                            std::int32_t firstTextureUnit )
{
  auto data = layout.Freeze();
  if ( !data || firstTextureUnit < 0 )
    return std::nullopt;
  std::vector<std::int32_t> locations;
  std::int64_t nextUnit = firstTextureUnit;
  for ( const auto& entry : data->entries )
  {
    if ( entry.type == UT_SAMPLER2D && nextUnit++ > INT32_MAX )
      return std::nullopt;
    auto it = FindUniformDefinition( schema, entry.name );
    if ( it == schema.end() || !it->second.IsValid() || it->second.type != entry.type ||
         it->second.arraySize < entry.count || it->second.logicalIndex > INT32_MAX )
      return std::nullopt;
    locations.push_back( static_cast<std::int32_t>( it->second.logicalIndex ) );
  }
  return ParameterBindings( std::move( data ), std::move( locations ), firstTextureUnit );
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
      const auto texture = ReadTexture( value );
      packet.write = { location, static_cast<std::int32_t>( nextUnit++ ), texture.value_or( nullptr ) };
      written = texture && stream.Write( packet ) && written;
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
