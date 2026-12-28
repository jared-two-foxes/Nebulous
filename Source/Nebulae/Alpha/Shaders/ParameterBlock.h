#pragma once

#include <Nebulae/Alpha/RenderStream/RenderStream.h>
#include <Nebulae/Alpha/Shaders/ParameterSnapshot.h>
#include <Nebulae/Alpha/Shaders/UniformLookup.h>
#include <Nebulae/Alpha/Shaders/UniformTypeHelpers.h>

#include <cstring>
#include <memory>
#include <span>
#include <stdexcept>
#include <vector>

namespace Nebulae
{
class ParameterBlock;
class ParameterBindings;

// Declare the interface once. Building the first block or binding freezes the layout.
class ParameterLayout
{
  friend class ParameterBlock;
  friend class ParameterBindings;
  struct Entry
  {
    std::string name;
    UniformType type;
    std::size_t offset;
    std::size_t capacity;
  };
  struct Data
  {
    std::vector<Entry> entries;
    std::size_t bytes = 0;
    bool frozen = false;
  };
  std::shared_ptr<Data> m_data = std::make_shared<Data>();

  std::shared_ptr<const Data> Freeze() const
  {
    if ( !m_data )
      throw std::logic_error( "Moved-from parameter layout" );
    m_data->frozen = true;
    return m_data;
  }

public:
  template <typename T> class Key
  {
    friend class ParameterLayout;
    friend class ParameterBlock;
    std::weak_ptr<const Data> owner;
    std::size_t index;
    Key( const std::shared_ptr<Data>& data, std::size_t i ) : owner( data ), index( i ) {}
  };

  template <typename T> Key<T> Add( const std::string& name, std::size_t capacity = 1 )
  {
    constexpr auto type = UniformTypeTraits<T>::value;
    constexpr bool texture = type == UT_SAMPLER2D;
    constexpr auto stride = GetUniformPayloadBytes( type, 1 );
    static_assert( texture || sizeof( T ) == stride );
    if ( !m_data || m_data->frozen )
      throw std::logic_error( "Parameter layout is frozen or moved from" );
    // The packet header stores the complete four-byte-aligned length in 16 bits.
    constexpr std::size_t maxPacket = UINT16_MAX & ~std::size_t{ 3 };
    if ( name.empty() || !capacity || ( texture && capacity != 1 ) ||
         capacity > ( maxPacket - sizeof( PacketSetUniform ) ) / stride )
      throw std::invalid_argument( "Invalid parameter name or capacity" );
    for ( const auto& entry : m_data->entries )
      if ( UniformBaseName( entry.name ) == UniformBaseName( name ) )
        throw std::invalid_argument( "Duplicate parameter " + name );

    m_data->entries.push_back( { name, type, m_data->bytes, capacity } );
    if ( !texture )
      m_data->bytes += stride * capacity;
    return Key<T>( m_data, m_data->entries.size() - 1 );
  }
};

// Copies share the layout and own independent bytes. Texture resources remain borrowed.
class ParameterBlock
{
  friend class ParameterBindings;
  struct Value
  {
    std::uint16_t count = 0;
    const Texture* texture = nullptr;
    std::int32_t unit = 0;
  };
  std::shared_ptr<const ParameterLayout::Data> m_layout;
  std::vector<std::uint8_t> m_bytes;
  std::vector<Value> m_values;

  template <typename T> void Check( const ParameterLayout::Key<T>& key ) const
  {
    if ( !m_layout || key.owner.lock() != m_layout )
      throw std::invalid_argument( "Parameter belongs to another layout" );
  }

public:
  explicit ParameterBlock( const ParameterLayout& layout )
    : m_layout( layout.Freeze() ), m_bytes( m_layout->bytes ), m_values( m_layout->entries.size() ) {}

  template <typename T> void Set( const ParameterLayout::Key<T>& key, const T& value )
  {
    SetArray( key, &value, 1 );
  }

  template <typename T> void SetArray( const ParameterLayout::Key<T>& key, const T* values, std::size_t count )
  {
    static_assert( UniformTypeTraits<T>::value != UT_SAMPLER2D, "Use SetTexture for samplers" );
    Check( key );
    const auto& entry = m_layout->entries[key.index];
    if ( !values || !count || count > entry.capacity )
      throw std::invalid_argument( "Invalid parameter array" );
    std::memcpy( m_bytes.data() + entry.offset, values, count * sizeof( T ) );
    m_values[key.index].count = static_cast<std::uint16_t>( count );
  }

  void SetTexture( const ParameterLayout::Key<Texture*>& key, const Texture* texture, std::int32_t unit = 0 )
  {
    Check( key );
    if ( unit < 0 )
      throw std::invalid_argument( "Invalid texture unit" );
    m_values[key.index] = { 1, texture, unit };
  }

  ParameterSnapshot Snapshot() const & { return ParameterSnapshot( std::make_shared<const ParameterBlock>( *this ) ); }
  ParameterSnapshot Snapshot() && { return ParameterSnapshot( std::make_shared<const ParameterBlock>( std::move( *this ) ) ); }

  // Views borrow the block storage for the duration of the visit.
  struct View
  {
    std::size_t index;
    const std::string& name;
    UniformType type;
    std::uint16_t count;
    std::span<const std::uint8_t> bytes;
    const Texture* texture;
    std::int32_t unit;
  };

  // Only populated entries participate in scope resolution.
  template <typename Visitor> void Visit( Visitor&& visit ) const
  {
    for ( std::size_t i = 0; i < m_values.size(); ++i )
    {
      const auto& value = m_values[i];
      if ( !value.count )
        continue;
      const auto& entry = m_layout->entries[i];
      std::span<const std::uint8_t> bytes;
      if ( entry.type != UT_SAMPLER2D )
        bytes = { m_bytes.data() + entry.offset, GetUniformPayloadBytes( entry.type, value.count ) };
      visit( View{ i, entry.name, entry.type, value.count, bytes, value.texture, value.unit } );
    }
  }
};

// Prepare once per linked program. Rebuild after relinking or changing reflection.
class ParameterBindings
{
  std::shared_ptr<const ParameterLayout::Data> m_layout;
  std::vector<std::int32_t> m_locations;

public:
  ParameterBindings( const ParameterLayout& layout, const UniformDefinitionMap& schema );
  void Write( const ParameterBlock& block, RenderStream& stream ) const;
};
} // namespace Nebulae
