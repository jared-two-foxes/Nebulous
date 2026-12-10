#include <Nebulae/Alpha/Alpha.h>

#include <Nebulae/Alpha/Plugin/PluginAccessor.h>
#include <Nebulae/Alpha/RenderSystem/RenderSystem.h>
#include <Nebulae/Common/FileSystem/ManifestDiskFileDevice.h>
#include <Nebulae/Common/Platform/ExecutablePath.h>
#include <Nebulae/Common/Platform/SharedLibrary.h>

#include <algorithm>
#include <array>
#include <filesystem>

namespace
{
template <typename T> T LoadSymbol( Nebulae::SharedLibrary& library, const char* name )
{
  void* address = nullptr;
  return library.Symbol( name, &address ) == 0 ? reinterpret_cast<T>( address ) : nullptr;
}
}

std::shared_ptr<Nebulae::RenderSystem> CreateRenderSystem( RenderSystemType type,
                                                        std::shared_ptr<Nebulae::FileSystem> fileSystem,
                                                        std::shared_ptr<Nebulae::Window> window )
{
  constexpr std::array pluginNames{ "nebulous_gl3", "nebulous_gl3", "nebulous_vulcan", "nebulous_gles_2_0" };
  const auto index = static_cast<std::size_t>( type );
  if ( index >= pluginNames.size() )
    return {};

#if NE_PLATFORM == NE_PLATFORM_WIN32
  const std::string name = std::string( pluginNames[index] ) + ".dll";
#else
  const std::string name = "lib" + std::string( pluginNames[index] ) + ".so";
#endif

  auto library = std::make_shared<Nebulae::SharedLibrary>();
  const auto runfile = Nebulae::ManifestDiskFileDevice::ResolveRunfile( name );
  const auto executable = Nebulae::GetExecutablePath();
  const std::array paths{
    std::filesystem::path( runfile ),
    std::filesystem::path( name ),
    std::filesystem::path( "RenderSystems/GL" ) / name,
    executable.empty() ? std::filesystem::path{} : executable.parent_path() / name,
  };
  const auto opened = std::find_if( paths.begin(), paths.end(), [&]( const auto& path ) {
    return !path.empty() && library->Open( path ) == 0;
  } );
  if ( opened == paths.end() )
  {
    NE_LOG_ERROR( "RenderSystem", "Could not load renderer plugin {}", name );
    return {};
  }

  const auto info = LoadSymbol<const Nebulae::PluginDetails*>( *library, "exports" );
  const auto create = LoadSymbol<Nebulae::LPFNCREATERENDERDEVICE>( *library, "CreateRenderer" );
  const auto destroy = LoadSymbol<Nebulae::LPFNDESTROYRENDERDEVICE>( *library, "DestroyRenderer" );
  const auto setLogger = LoadSymbol<Nebulae::LPFNSETLOGGER>( *library, "SetLogger" );
  if ( !info || !create || !destroy || !setLogger )
  {
    NE_LOG_ERROR( "RenderSystem", "Renderer plugin {} is missing required exports", name );
    return {};
  }

  try
  {
    Nebulae::ValidatePluginApiVersion( *info );
    setLogger( NE_GetModuleLogger() );
    auto* renderer = create( fileSystem, window );
    if ( !renderer )
      return {};

    return std::shared_ptr<Nebulae::RenderSystem>( renderer, [library, destroy]( auto* instance ) {
      destroy( instance );
    } );
  }
  catch ( const std::exception& error )
  {
    NE_LOG_ERROR( "RenderSystem", "Renderer plugin {} failed: {}", name, error.what() );
    return {};
  }
}
