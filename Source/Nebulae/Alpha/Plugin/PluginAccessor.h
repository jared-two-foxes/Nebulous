#ifndef NEBULAE_ALPHA_PLUGIN_PLUGINACCESSOR_H_
#define NEBULAE_ALPHA_PLUGIN_PLUGINACCESSOR_H_

#include <Nebulae/Common/Common.h>
#include <stdexcept>

namespace Nebulae
{


class FileSystem;
class RenderSystem;
class Window;

// Define the API version.
// This value is incremented whenever there are ABI breaking changes.
#define NE_PLUGIN_API_VERSION 2

#if NE_PLATFORM == NE_PLATFORM_WIN32
#define NE_PLUGIN_VISIBILITY __declspec( dllexport )
#else
#define NE_PLUGIN_VISIBILITY __attribute__( ( visibility( "default" ) ) )
#endif
#define NE_PLUGIN_EXPORT extern "C" NE_PLUGIN_VISIBILITY

// Define a type for the static function pointer.
NE_EXTERN typedef RenderSystem* ( *LPFNCREATERENDERDEVICE )( std::shared_ptr<FileSystem>, std::shared_ptr<Window> );
NE_EXTERN typedef void ( *LPFNDESTROYRENDERDEVICE )( RenderSystem* );
NE_EXTERN typedef void ( *LPFNSETLOGGER )( Logger* );

// Plugin details structure that's exposed to the application.
struct PluginDetails
{
  int apiVersion;
  const char* fileName;
  const char* className;
  const char* pluginName;
  const char* pluginVersion;
};

inline void ValidatePluginApiVersion( const PluginDetails& plugin )
{
  if ( plugin.apiVersion != NE_PLUGIN_API_VERSION )
  {
    throw std::runtime_error( "Plugin ABI version mismatch." );
  }
}

#define NE_STANDARD_PLUGIN_STUFF NE_PLUGIN_API_VERSION, __FILE__

#define NE_RENDERER_PLUGIN( classType, pluginName, pluginVersion ) \
  extern "C"                                                       \
  {                                                                \
    NE_PLUGIN_VISIBILITY Nebulae::PluginDetails exports = {            \
      NE_STANDARD_PLUGIN_STUFF,                                    \
      #classType,                                                  \
      pluginName,                                                  \
      pluginVersion,                                               \
    };                                                             \
  }

} // namespace Nebulae


#endif // NEBULAE_ALPHA_PLUGIN_PLUGINACCESSOR_H_
