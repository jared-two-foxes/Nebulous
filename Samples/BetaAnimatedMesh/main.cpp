#include "mesh_scene.h"

#include <Nebulae/Alpha/RenderSystem/RenderSystem.h>

#include <Nebulae/Common/FileSystem/ManifestDiskFileDevice.h>
#include <Nebulae/Common/Platform/Platform.h>
#include <Nebulae/Common/Window/InputListener.h>
#include <Nebulae/Common/Window/Window.h>

#include <charconv>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>

using namespace Nebulae;
using namespace Nebulae::BetaAnimatedMesh;

namespace
{

constexpr int ExitOk = 0;
constexpr int ExitSetupFailed = 1;
constexpr int ExitBadArguments = 2;
constexpr int ExitQuitEarly = 3;
constexpr int MaxFrameLimit = 100000;

/// Radians turned per frame in the bounded mode, and per second otherwise.
constexpr float RadiansPerFrame = 0.02f;
constexpr float RadiansPerSecond = 1.0f;

/// Passes key presses to the controls.
class KeyboardControls : public InputListener
{
public:
  explicit KeyboardControls( Controls& controls ) : m_controls( controls ) {}

  void KeyPressed( KeyCode key, uint32 codePoint, Flags<ModKey> ) override
  {
    if ( const auto command = CommandForKey( key, codePoint ) )
    {
      m_controls.Apply( *command );
    }
  }

private:
  Controls& m_controls;
};

/// Accepts no arguments (run until closed) or "--frames N".
bool ParseFrameLimit( int argc, const char* const* argv, int& frameLimit )
{
  if ( argc <= 1 )
  {
    return true;
  }
  if ( argc != 3 || std::strcmp( argv[1], "--frames" ) != 0 )
  {
    return false;
  }
  const char* last = argv[2] + std::strlen( argv[2] );
  const auto [end, error] = std::from_chars( argv[2], last, frameLimit );
  return error == std::errc() && end == last && frameLimit >= 1 && frameLimit <= MaxFrameLimit;
}

int Run( int frameLimit )
{
  Logger logger( "Application", Level::Trace );
  logger.AddSink( std::make_shared<FileSink>( "nebulous_debug.log" ), Level::Trace );
  logger.AddSink( std::make_shared<ConsoleSink>(), Level::Warning );
  NE_SetModuleLogger( &logger );

  std::shared_ptr<Platform> platform = CreateAndInitiatePlatform();
  if ( !platform || !platform->Initiate() )
  {
    return ExitSetupFailed;
  }
  platform->GetFileSystem()->Mount( "disk", new ManifestDiskFileDevice( "" ) );

  std::shared_ptr<Window> window = platform->CreateApplicationWindow( 0, 0, 800, 600 );
  if ( !window )
  {
    return ExitSetupFailed;
  }
  window->Show();

  std::shared_ptr<RenderSystem> renderSystem = CreateRenderSystem( OPENGL_3, platform->GetFileSystem(), window );
  if ( !renderSystem || !renderSystem->Initiate() )
  {
    return ExitSetupFailed;
  }

  // Locals are destroyed in reverse order: the scene, then the renderer, the window and the platform.
  MeshScene scene;
  if ( !InitScene( renderSystem, *platform->GetFileSystem(), scene ) )
  {
    return ExitSetupFailed;
  }

  KeyboardControls keyboard( *scene.controls );
  window->AddInputListener( &keyboard );

  using Clock = std::chrono::steady_clock;
  const auto start = Clock::now();
  RenderStream stream;
  auto previous = start;
  int frames = 0;
  while ( ( frameLimit == 0 || frames < frameLimit ) && !platform->ShouldExit() && !platform->MessagePump() )
  {
    const float angle = frameLimit > 0
                          ? frames * RadiansPerFrame
                          : RadiansPerSecond * std::chrono::duration<float>( Clock::now() - start ).count();
    // The bounded mode steps a sixtieth of a second a frame, so that it always draws the same frames.
    const auto now = Clock::now();
    scene.controls->Advance( frameLimit > 0 ? 1.0f / 60.0f : std::chrono::duration<float>( now - previous ).count() );
    previous = now;
    BuildSceneStream( scene, angle, stream );
    renderSystem->Clear();
    renderSystem->ExecuteStream( stream );
    DrawStatus( *renderSystem, scene );
    renderSystem->SwapBuffers();
    ++frames;
  }
  window->RemoveInputListener( &keyboard );
  return frames < frameLimit ? ExitQuitEarly : ExitOk;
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
    std::fprintf( stderr, "usage: beta_animated_mesh [--frames N]  (1 <= N <= %d)\n", MaxFrameLimit );
    return ExitBadArguments;
  }
  return Run( frameLimit );
}
