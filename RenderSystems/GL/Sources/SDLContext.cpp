#include <Includes/GLContext.h>

#include <Nebulae/Common/Common.h>
#include <Nebulae/Common/Platform/Linux/SDLPlatform.h>

#include <SDL2/SDL.h>

namespace Nebulae
{
namespace
{

class SDLContext final : public GLContext
{
public:
  explicit SDLContext( SDL_Window* window ) : m_window( window ), m_context( SDL_GL_CreateContext( window ) ) {}

  ~SDLContext() override
  {
    if ( m_context )
      SDL_GL_DeleteContext( m_context );
  }

  bool MakeCurrent() override
  {
    if ( m_context && SDL_GL_MakeCurrent( m_window, m_context ) == 0 )
      return true;
    NE_LOG_ERROR( "RenderSystem", "SDL OpenGL context initialization failed: {}", SDL_GetError() );
    return false;
  }
  void SwapBuffers() override { SDL_GL_SwapWindow( m_window ); }
  Proc GetProcAddress( const char* name ) const override
  {
    return reinterpret_cast<Proc>( SDL_GL_GetProcAddress( name ) );
  }

private:
  SDL_Window* m_window;
  SDL_GLContext m_context;
};

} // namespace

std::unique_ptr<GLContext> CreateGLContext( Window& window )
{
  auto* sdlWindow = dynamic_cast<SDLWindow*>( &window );
  if ( !sdlWindow || !sdlWindow->NativeWindow() )
  {
    NE_LOG_ERROR( "RenderSystem", "An SDL window is required for the OpenGL context" );
    return nullptr;
  }
  return std::make_unique<SDLContext>( sdlWindow->NativeWindow() );
}

} // namespace Nebulae
