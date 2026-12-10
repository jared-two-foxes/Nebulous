#include <Nebulae/Common/Base/Platform.h>
#include <Nebulae/Common/Platform/SharedLibrary.h>

namespace Nebulae
{

int SharedLibrary::Open( const std::filesystem::path& filename )
{
  Close();
  m_handle = LoadLibraryExW( filename.c_str(), nullptr, LOAD_WITH_ALTERED_SEARCH_PATH );
  return m_handle ? 0 : static_cast<int>( GetLastError() );
}

void SharedLibrary::Close()
{
  if ( m_handle )
  {
    FreeLibrary( static_cast<HMODULE>( m_handle ) );
    m_handle = nullptr;
  }
}

int SharedLibrary::Symbol( const char* name, void** ptr )
{
  *ptr = reinterpret_cast<void*>( GetProcAddress( static_cast<HMODULE>( m_handle ), name ) );
  return *ptr ? 0 : static_cast<int>( GetLastError() );
}

} // namespace Nebulae
