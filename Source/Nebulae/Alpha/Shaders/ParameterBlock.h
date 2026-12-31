#pragma once

#include <Nebulae/Alpha/RenderStream/RenderStream.h>
#include <Nebulae/Alpha/Shaders/ParameterSnapshot.h>
#include <Nebulae/Alpha/Shaders/UniformLookup.h>
#include <Nebulae/Alpha/Shaders/UniformTypeHelpers.h>

#include <cstring>
#include <memory>
#include <optional>
#include <span>
#include <type_traits>
#include <vector>

namespace Nebulae
{
class ParameterBlock;
class ParameterBindings;

// Declare the interface once. Building the first block or binding freezes the layout.
//
// Nothing here throws. Anything that yields a value returns an optional. Writes return false.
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
    if ( m_data )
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

  // Empty when the declaration is rejected.
  template <typename T> std::optional<Key<T>> Add( const std::string& name, std::size_t count = 1 )
  {
    constexpr auto type = UniformTypeTraits<T>::value;
    constexpr auto stride = sizeof( T );
    static_assert( std::is_pointer_v<T> || stride == GetUniformPayloadBytes( type, 1 ) );
    if ( !m_data || m_data->frozen )
      return std::nullopt;
    // The packet header stores the complete four-byte-aligned length in 16 bits.
    constexpr std::size_t maxPacket = RenderStream::MaxPacketBytes;
    if ( name.empty() || !count || ( std::is_pointer_v<T> && count != 1 ) ||
         count > ( maxPacket - sizeof( PacketSetUniform ) ) / stride )
      return std::nullopt;
    for ( const auto& entry : m_data->entries )
      if ( UniformBaseName( entry.name ) == UniformBaseName( name ) )
        return std::nullopt;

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

  explicit ParameterBlock( std::shared_ptr<const ParameterLayout::Data> layout )
    : m_layout( std::move( layout ) ), m_bytes( m_layout->defaults ) {}

  // Resources are borrowed as pointers to const objects.
  template <typename T>
  using Stored = std::conditional_t<std::is_pointer_v<T>, const std::remove_pointer_t<T>*, T>;

public:
  // Empty for a moved-from layout. A moved-from block holds nothing and rejects writes.
  static std::optional<ParameterBlock> Create( const ParameterLayout& layout )
  {
    auto data = layout.Freeze();
    if ( !data )
      return std::nullopt;
    return ParameterBlock( std::move( data ) );
  }

  template <typename T> bool Set( const ParameterLayout::Key<T>& key, const Stored<T>& value )
  {
    return SetArray( key, &value, 1 );
  }

  // The count must match the declaration. A rejected write leaves the block unchanged.
  template <typename T> bool SetArray( const ParameterLayout::Key<T>& key, const Stored<T>* values, std::size_t count )
  {
    if ( !m_layout || key.owner.lock() != m_layout )
      return false;
    const auto& entry = m_layout->entries[key.index];
    if ( !values || count != entry.count )
      return false;
    std::memcpy( m_bytes.data() + entry.offset, values, entry.size );
    return true;
  }

  template <typename T> bool SetArray( const ParameterLayout::Key<T>& key, std::span<const Stored<T>> values )
  {
    return SetArray( key, values.data(), values.size() );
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
    if ( !m_layout )
      return;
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

  ParameterBindings( std::shared_ptr<const ParameterLayout::Data> layout, std::vector<std::int32_t> locations,
                     std::int32_t firstTextureUnit )
    : m_layout( std::move( layout ) ), m_locations( std::move( locations ) ), m_firstTextureUnit( firstTextureUnit ) {}

public:
  // Empty for a moved-from layout, a bad first texture unit or an incompatible schema.
  static std::optional<ParameterBindings> Create( const ParameterLayout& layout, const UniformDefinitionMap& schema,
                                                  std::int32_t firstTextureUnit = 0 );
  // Empty when the value is not a texture. A held null pointer is an unset texture.
  static std::optional<const Texture*> ReadTexture( const ParameterBlock::View& value );
  // False, appending nothing, when these bindings or the block are unusable together.
  bool Write( const ParameterBlock& block, RenderStream& stream ) const;
};
} // namespace Nebulae
