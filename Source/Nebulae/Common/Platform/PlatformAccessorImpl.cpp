#include "Platform.h"

#if NE_PLATFORM == NE_PLATFORM_WIN32
#include <Nebulae/Common/Platform/Win32/Win32Platform.h>
#endif

std::shared_ptr<Nebulae::Platform> Nebulae::CreateAndInitiatePlatform()
{
#if NE_PLATFORM == NE_PLATFORM_WIN32
  return std::make_shared<Win32Platform>();
#else
  return nullptr;
#endif
}
