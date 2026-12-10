#ifndef NEBULAE_COMMON_PLATFORM_SHAREDLIBRARY_H_
#define NEBULAE_COMMON_PLATFORM_SHAREDLIBRARY_H_

#include <filesystem>

namespace Nebulae
{

class SharedLibrary
{
public:
  SharedLibrary() = default;
  ~SharedLibrary() { Close(); }

  SharedLibrary( const SharedLibrary& ) = delete;
  SharedLibrary& operator=( const SharedLibrary& ) = delete;

  // Return zero on success.
  int Open( const std::filesystem::path& path );
  void Close();
  int Symbol( const char* name, void** ptr );

private:
  void* m_handle = nullptr;
};

} // namespace Nebulae

#endif
