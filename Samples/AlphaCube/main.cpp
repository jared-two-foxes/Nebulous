#include "cube_resources.h"

#include <Nebulae/Alpha/Alpha.h>
#include <Nebulae/Common/FileSystem/ManifestDiskFileDevice.h>
#include <Nebulae/Common/Platform/Platform.h>
#include <Nebulae/Common/Window/Window.h>

#include <cstdio>
#include <cstdlib>

using namespace Nebulae;
using namespace Nebulae::AlphaCube;

namespace
{

int Run( int frameLimit )
{
  Logger logger( "Application", Level::Trace );
  logger.AddSink( std::make_shared<FileSink>( "nebulous_debug.log" ), Level::Trace );
  logger.AddSink( std::make_shared<ConsoleSink>(), Level::Warning );
  NE_SetModuleLogger( &logger );
  NE_LOG_TRACE( "Application", "Debug logging initialized. Logging to nebulous_debug.log" );

  // Create the platform.
  std::shared_ptr<Platform> platform = CreateAndInitiatePlatform();
  if ( !platform || !platform->Initiate() )
  {
    return AC_SETUP_FAILED;
  }

  // Mount the disk filesystem.
  FileSystem* fileSystem = platform->GetFileSystem().get();
  fileSystem->Mount( "disk", new ManifestDiskFileDevice( "" ) );

  // Create a window.
  std::shared_ptr<Window> window = platform->CreateApplicationWindow( 0, 0, 800, 600 );
  if ( !window )
  {
    return AC_SETUP_FAILED;
  }
  window->Show();

  // Create the OpenGL 3 render system.
  std::shared_ptr<RenderSystem> renderSystem = CreateRenderSystem( OPENGL_3, platform->GetFileSystem(), window );
  if ( !renderSystem || !renderSystem->Initiate() )
  {
    return AC_SETUP_FAILED;
  }

  // Initialize resources.
  CubeResources resources;
  if ( !InitResources( renderSystem.get(), resources ) )
  {
    return AC_SETUP_FAILED;
  }

  // Main loop. Locals are destroyed in reverse order on return: the renderer before the window and platform.
  const std::uint64_t frames = RunFrames( platform.get(), renderSystem.get(), resources, frameLimit );

  return ExitCodeFor( frameLimit, frames );
}

} // namespace

#if NE_PLATFORM == NE_PLATFORM_WIN32
int WINAPI WinMain( HINSTANCE, HINSTANCE, LPSTR, int )
{
  const int argc = __argc;
  const char* const* argv = __argv;
#else
int main( int argc, char* argv[] )
{
#endif
  int frameLimit = 0;
  if ( !ParseFrameLimit( argc, argv, frameLimit ) )
  {
    std::fprintf( stderr, "usage: alpha_cube [--frames N]  (1 <= N <= %d)\n", MaxFrameLimit );
    return AC_BAD_ARGUMENTS;
  }

  return Run( frameLimit );
}
