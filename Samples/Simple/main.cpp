
#include "SimpleState.h"

#include <Nebulae/Common/Common.h>
#include <Nebulae/Beta/StateStack/StateStack.h>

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
  NE_LOG_TRACE( "Application", "Debug logging initialized. Logging to nebulous_debug.log" );

  // Create the application.
  StateStack app;
  app.Initiate( 800, 600 );
  if ( !app.IsInitialized() )
    return 1;

  app.PushState( new Sample::SimpleState( "Simple" ) );
  app.Run();

  return 0;
}
