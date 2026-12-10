// main.cpp

#include "States/SampleState.h"

#include <Nebulae/Common/Common.h>

#include <Nebulae/Beta/StateStack/StateStack.h>

using namespace Nebulae;
using namespace Sample;


#if NE_PLATFORM == NE_PLATFORM_WIN32
int WINAPI WinMain( HINSTANCE, HINSTANCE, LPSTR, int )
#else
int main()
#endif
{
  StateStack app;
  app.Initiate();
  if ( !app.IsInitialized() )
    return 1;

  app.PushState( new SampleState() );
  app.Run();

  return 0;
}
