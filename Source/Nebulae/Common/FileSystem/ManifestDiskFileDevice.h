#ifndef NEBULAE_COMMON_FILESYSTEM_MANIFESTDISKFILEDEVICE_H_
#define NEBULAE_COMMON_FILESYSTEM_MANIFESTDISKFILEDEVICE_H_

#include <Nebulae/Common/Common.h>
#include <filesystem>
#include <map>

namespace Nebulae
{

class DiskFileDevice;

class ManifestDiskFileDevice : public FileDevice
{
public:
  ManifestDiskFileDevice( const char* rootDirectory );
  virtual ~ManifestDiskFileDevice();

  File* Open( const std::string& path, FileSystem::Mode mode ) override;
  File* Open( File* file ) override;
  void Close( File* file ) override;

  /// Resolve a runfile filename to its absolute path using the Bazel runfiles manifest.
  static std::string ResolveRunfile( const std::string& filename );

private:
  void LoadManifest();
  static void LoadManifestFromFile( const std::filesystem::path& filepath, std::map<std::string, std::string>& map );

  DiskFileDevice* m_fallback;
  std::string m_rootDirectory;
  std::map<std::string, std::string> m_manifestMap;
  bool m_manifestLoaded;
};

} // namespace Nebulae

#endif // NEBULAE_COMMON_FILESYSTEM_MANIFESTDISKFILEDEVICE_H_
