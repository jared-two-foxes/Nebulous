#include <Nebulae/Common/Platform/SharedLibrary.h>

#include <dlfcn.h>

namespace Nebulae
{

int SharedLibrary::Open( const std::filesystem::path& filename )
{
  Close();
  m_handle = dlopen( filename.c_str(), RTLD_NOW | RTLD_LOCAL );
  return m_handle ? 0 : -1;
}

void SharedLibrary::Close()
{
  if ( m_handle )
  {
    dlclose( m_handle );
    m_handle = nullptr;
  }
}

int SharedLibrary::Symbol( const char* name, void** ptr )
{
  *ptr = dlsym( m_handle, name );
  return *ptr ? 0 : -1;
}

} // namespace Nebulae
