#include "ExecutablePath.h"
#include <Nebulae/Common/Base/Platform.h>

namespace Nebulae
{
std::filesystem::path GetExecutablePath()
{
#if NE_PLATFORM == NE_PLATFORM_WIN32
  std::wstring path( 32768, L'\0' );
  const auto length = GetModuleFileNameW( nullptr, path.data(), static_cast<DWORD>( path.size() ) );
  if ( length == 0 || length >= path.size() )
  {
    return {};
  }
  path.resize( length );
  return std::filesystem::path( path );
#elif NE_PLATFORM == NE_PLATFORM_LINUX
  std::error_code error;
  return std::filesystem::read_symlink( "/proc/self/exe", error );
#else
  return {};
#endif
}
}
