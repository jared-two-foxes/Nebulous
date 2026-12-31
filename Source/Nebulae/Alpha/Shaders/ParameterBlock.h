#pragma once

#include <Nebulae/Alpha/RenderStream/RenderStream.h>
#include <Nebulae/Alpha/Shaders/ParameterSnapshot.h>
#include <Nebulae/Alpha/Shaders/UniformLookup.h>
#include <Nebulae/Alpha/Shaders/UniformTypeHelpers.h>

#include <cstring>
#include <memory>
#include <span>
#include <type_traits>
#include <vector>

namespace Nebulae
{
class ParameterBlock;
class ParameterBindings;

// Declare the interface once. Building the first block or binding freezes the layout.
//
// Nothing here throws. Writes return false, and keys, blocks and bindings report IsValid().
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
    std::size_t index = 0;
    Key( const std::shared_ptr<Data>& data, std::size_t i ) : owner( data ), index( i ) {}

  public:
    // A rejected declaration yields an invalid key. Writes through it fail.
    Key() = default;
    bool IsValid() const { return !owner.expired(); }
  };

  template <typename T> Key<T> Add( const std::string& name, std::size_t count = 1 )
  {
    constexpr auto type = UniformTypeTraits<T>::value;
    constexpr auto stride = sizeof( T );
    static_assert( std::is_pointer_v<T> || stride == GetUniformPayloadBytes( type, 1 ) );
    if ( !m_data || m_data->frozen )
      return {};
    // The packet header stores the complete four-byte-aligned length in 16 bits.
    constexpr std::size_t maxPacket = RenderStream::MaxPacketBytes;
    if ( name.empty() || !count || ( std::is_pointer_v<T> && count != 1 ) ||
         count > ( maxPacket - sizeof( PacketSetUniform ) ) / stride )
      return {};
    for ( const auto& entry : m_data->entries )
      if ( UniformBaseName( entry.name ) == UniformBaseName( name ) )
        return {};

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
  // A block built from a moved-from layout is invalid: it holds nothing and rejects writes.
  explicit ParameterBlock( const ParameterLayout& layout ) : m_layout( layout.Freeze() )
  {
    if ( m_layout )
      m_bytes = m_layout->defaults;
  }

  // False for a block built from a moved-from layout, or itself moved from.
  bool IsValid() const { return m_layout != nullptr; }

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

public:
  // Invalid for a moved-from layout, a bad first texture unit or an incompatible schema.
  ParameterBindings( const ParameterLayout& layout, const UniformDefinitionMap& schema,
                     std::int32_t firstTextureUnit = 0 );
  bool IsValid() const { return m_layout != nullptr; }
  // False, leaving texture alone, when the value is not a texture.
  static bool ReadTexture( const ParameterBlock::View& value, const Texture*& texture );
  // False, appending nothing, when these bindings or the block are unusable together.
  bool Write( const ParameterBlock& block, RenderStream& stream ) const;
};
} // namespace Nebulae
