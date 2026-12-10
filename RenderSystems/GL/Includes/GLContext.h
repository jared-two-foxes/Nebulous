#ifndef NEBULAE_RENDERSYSTEMS_GL_CONTEXT_H_
#define NEBULAE_RENDERSYSTEMS_GL_CONTEXT_H_

#include <memory>

namespace Nebulae
{

class Window;

class GLContext
{
public:
  using Proc = void ( * )();

  virtual ~GLContext() = default;

  virtual bool MakeCurrent() = 0;
  virtual void SwapBuffers() = 0;
  virtual Proc GetProcAddress( const char* name ) const = 0;

  template <typename Function> Function LoadProc( const char* name ) const
  {
    return reinterpret_cast<Function>( GetProcAddress( name ) );
  }
};

std::unique_ptr<GLContext> CreateGLContext( Window& window );

} // namespace Nebulae

#endif
