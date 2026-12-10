#include "Platform.h"

#if NE_PLATFORM == NE_PLATFORM_WIN32
#include <Nebulae/Common/Platform/Win32/Win32Platform.h>
#elif NE_PLATFORM == NE_PLATFORM_LINUX
#include <Nebulae/Common/Platform/Linux/SDLPlatform.h>
#endif

std::shared_ptr<Nebulae::Platform> Nebulae::CreateAndInitiatePlatform()
{
#if NE_PLATFORM == NE_PLATFORM_WIN32
  return std::make_shared<Win32Platform>();
#elif NE_PLATFORM == NE_PLATFORM_LINUX
  return std::make_shared<SDLPlatform>();
#else
  return nullptr;
#endif
}
