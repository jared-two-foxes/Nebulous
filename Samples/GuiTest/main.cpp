
#include "GuiSampleState.h"

#include <Nebulae/Common/Common.h>

#include <Nebulae/Beta/StateStack/StateStack.h>


using namespace Nebulae;

#if NE_PLATFORM == NE_PLATFORM_WIN32
int WINAPI WinMain( HINSTANCE, HINSTANCE, LPSTR, int )
#else
int main()
#endif
{
  // Create the application.
  StateStack app;
  app.Initiate();
  if ( !app.IsInitialized() )
    return 1;

  app.PushState( new GuiSampleState( "GuiSample" ) );
  app.Run();

  return 0;
}
