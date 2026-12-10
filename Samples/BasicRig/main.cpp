// Create a window and clear it using the engine platform and renderer interfaces.
#include <Nebulae/Alpha/Alpha.h>
#include <Nebulae/Alpha/RenderSystem/RenderSystem.h>
#include <Nebulae/Common/FileSystem/ManifestDiskFileDevice.h>
#include <Nebulae/Common/Platform/Platform.h>
#include <Nebulae/Common/Window/Window.h>

using namespace Nebulae;

#if NE_PLATFORM == NE_PLATFORM_WIN32
int WINAPI WinMain( HINSTANCE, HINSTANCE, LPSTR, int )
#else
int main()
#endif
{
  Logger logger( "Application", Level::Trace );
  logger.AddSink( std::make_shared<FileSink>( "nebulous_debug.log" ), Level::Trace );
  logger.AddSink( std::make_shared<ConsoleSink>(), Level::Warning );
  NE_SetModuleLogger( &logger );

  auto platform = CreateAndInitiatePlatform();
  if ( !platform || !platform->Initiate() )
    return 1;

  auto window = platform->CreateApplicationWindow( 0, 0, 960, 640 );
  if ( !window )
    return 1;

  window->SetCaption( L"Render" );
  window->Show();

  auto fileSystem = platform->GetFileSystem();
  fileSystem->Mount( "disk", new ManifestDiskFileDevice( "" ) );
  auto renderer = CreateRenderSystem( OPENGL_3, fileSystem, window );
  if ( !renderer || !renderer->Initiate() )
    return 1;

  renderer->SetClearColour( 1.0f, 0.0f, 0.0f, 0.0f );
  while ( !platform->ShouldExit() && !platform->MessagePump() )
  {
    renderer->Clear();
    renderer->SwapBuffers();
  }

  renderer.reset();
  platform->DestroyWindow( window );
  platform->Destroy();
  return 0;
}
