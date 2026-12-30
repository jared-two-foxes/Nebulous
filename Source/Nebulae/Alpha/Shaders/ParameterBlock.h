#pragma once

#include <Nebulae/Alpha/RenderStream/RenderStream.h>
#include <Nebulae/Alpha/Shaders/ParameterSnapshot.h>
#include <Nebulae/Alpha/Shaders/UniformLookup.h>
#include <Nebulae/Alpha/Shaders/UniformTypeHelpers.h>

#include <cstring>
#include <memory>
#include <span>
#include <stdexcept>
#include <type_traits>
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
    std::size_t size;
    std::uint16_t count;
  };
  struct Data
  {
    std::vector<Entry> entries;
    std::vector<std::uint8_t> defaults;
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

  template <typename T> Key<T> Add( const std::string& name, std::size_t count = 1 )
  {
    constexpr auto type = UniformTypeTraits<T>::value;
    constexpr auto stride = sizeof( T );
    static_assert( std::is_pointer_v<T> || stride == GetUniformPayloadBytes( type, 1 ) );
    if ( !m_data || m_data->frozen )
      throw std::logic_error( "Parameter layout is frozen or moved from" );
    // The packet header stores the complete four-byte-aligned length in 16 bits.
    constexpr std::size_t maxPacket = UINT16_MAX & ~std::size_t{ 3 };
    if ( name.empty() || !count || ( std::is_pointer_v<T> && count != 1 ) ||
         count > ( maxPacket - sizeof( PacketSetUniform ) ) / stride )
      throw std::invalid_argument( "Invalid parameter name or count" );
    for ( const auto& entry : m_data->entries )
      if ( UniformBaseName( entry.name ) == UniformBaseName( name ) )
        throw std::invalid_argument( "Duplicate parameter " + name );

    const auto size = stride * count;
    const auto offset = m_data->defaults.size();
    m_data->defaults.resize( offset + size );
    if constexpr ( std::is_pointer_v<T> )
    {
      // A null pointer need not have an all-zero representation.
      const std::remove_pointer_t<T>* empty = nullptr;
      std::memcpy( m_data->defaults.data() + offset, &empty, sizeof( empty ) );
    }
    m_data->entries.push_back( { name, type, offset, size, static_cast<std::uint16_t>( count ) } );
    return Key<T>( m_data, m_data->entries.size() - 1 );
  }
};

// Copies share the layout and own independent bytes. Texture resources remain borrowed.
class ParameterBlock
{
  friend class ParameterBindings;
  std::shared_ptr<const ParameterLayout::Data> m_layout;
  std::vector<std::uint8_t> m_bytes;

  // Resources are borrowed as pointers to const objects.
  template <typename T>
  using Stored = std::conditional_t<std::is_pointer_v<T>, const std::remove_pointer_t<T>*, T>;

public:
  explicit ParameterBlock( const ParameterLayout& layout )
    : m_layout( layout.Freeze() ), m_bytes( m_layout->defaults ) {}

  template <typename T> void Set( const ParameterLayout::Key<T>& key, const Stored<T>& value )
  {
    SetArray( key, &value, 1 );
  }

  template <typename T> void SetArray( const ParameterLayout::Key<T>& key, const Stored<T>* values, std::size_t count )
  {
    if ( !m_layout || key.owner.lock() != m_layout )
      throw std::invalid_argument( "Parameter belongs to another layout" );
    const auto& entry = m_layout->entries[key.index];
    if ( !values || count != entry.count )
      throw std::invalid_argument( "Parameter write must match the declared element count" );
    std::memcpy( m_bytes.data() + entry.offset, values, entry.size );
  }

  template <typename T> void SetArray( const ParameterLayout::Key<T>& key, std::span<const Stored<T>> values )
  {
    SetArray( key, values.data(), values.size() );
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
  };

  template <typename Visitor> void Visit( Visitor&& visit ) const
  {
    for ( std::size_t i = 0; i < m_layout->entries.size(); ++i )
    {
      const auto& entry = m_layout->entries[i];
      visit( View{ i, entry.name, entry.type, entry.count, { m_bytes.data() + entry.offset, entry.size } } );
    }
  }
};

// Prepare once per linked program. Rebuild after relinking or changing reflection.
class ParameterBindings
{
  std::shared_ptr<const ParameterLayout::Data> m_layout;
  std::vector<std::int32_t> m_locations;
  std::int32_t m_firstTextureUnit;

public:
  ParameterBindings( const ParameterLayout& layout, const UniformDefinitionMap& schema,
                     std::int32_t firstTextureUnit = 0 );
  static const Texture* ReadTexture( const ParameterBlock::View& value );
  void Write( const ParameterBlock& block, RenderStream& stream ) const;
};
} // namespace Nebulae
