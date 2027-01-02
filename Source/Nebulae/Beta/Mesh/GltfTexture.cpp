#include "GltfTexture.h"

#include <Nebulae/Common/FileSystem/File.h>
#include <Nebulae/Alpha/RenderSystem/RenderSystem.h>
#include <Nebulae/Alpha/Texture/Texture.h>

#include <algorithm>
#include <cstring>

using namespace Nebulae;

namespace
{

class MemoryReadFile : public File
{
public:
  explicit MemoryReadFile( std::span<const uint8> bytes ) : m_bytes( bytes ) {}

  size_t Read( void* buffer, size_t size ) override
  {
    const size_t count = ( std::min )( size, m_bytes.size() - m_position );
    std::memcpy( buffer, m_bytes.data() + m_position, count );
    m_position += count;
    return count;
  }
  void Seek( size_t position ) override { m_position = ( std::min )( position, m_bytes.size() ); }
  void SeekToEnd() override { m_position = m_bytes.size(); }
  void Skip( size_t bytes ) override { Seek( m_position + bytes ); }
  size_t Tell() const override { return m_position; }

private:
  std::span<const uint8> m_bytes;
  size_t m_position = 0;
};

} // namespace

Texture* Nebulae::CreatePngTexture( RenderSystem& renderSystem, const std::string& name, std::span<const uint8> png )
{
  if ( png.empty() )
  {
    return nullptr;
  }
  Texture* texture = renderSystem.CreateTexture( name, false );
  if ( !texture || texture->IsLoaded() )
  {
    return texture;
  }
  MemoryReadFile file( png );
  return texture->Load( &file ) ? texture : nullptr;
}
