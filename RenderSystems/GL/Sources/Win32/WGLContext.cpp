#include <Includes/GLContext.h>

#include <Nebulae/Common/Window/Win32/Win32Window.h>

namespace Nebulae
{
namespace
{

class WGLContext final : public GLContext
{
  HDC m_deviceContext;
  HGLRC m_context;

public:
  WGLContext( HDC deviceContext, HGLRC context ) : m_deviceContext( deviceContext ), m_context( context ) {}

  ~WGLContext() override
  {
    if ( wglGetCurrentContext() == m_context )
    {
      wglMakeCurrent( nullptr, nullptr );
    }
    wglDeleteContext( m_context );
  }

  bool MakeCurrent() override { return wglMakeCurrent( m_deviceContext, m_context ) != FALSE; }

  void SwapBuffers() override { ::SwapBuffers( m_deviceContext ); }

  Proc GetProcAddress( const char* name ) const override
  {
    const auto proc = wglGetProcAddress( name );
    // Some WGL implementations use sentinel values for unavailable functions.
    switch ( reinterpret_cast<INT_PTR>( proc ) )
    {
    case 0:
    case 1:
    case 2:
    case 3:
    case -1:
      return reinterpret_cast<Proc>( ::GetProcAddress( GetModuleHandleW( L"opengl32.dll" ), name ) );
    default:
      return reinterpret_cast<Proc>( proc );
    }
  }
};

} // namespace

std::unique_ptr<GLContext> CreateGLContext( Window& window )
{
  auto* win32Window = dynamic_cast<Win32Window*>( &window );
  const HDC deviceContext = win32Window ? win32Window->GetDC() : nullptr;
  if ( !deviceContext )
  {
    NE_LOG_ERROR( "RenderSystem", "Cannot get a Win32 device context for the OpenGL window" );
    return nullptr;
  }

  // Win32Window owns the device context. A window's pixel format can be set only once.
  if ( GetPixelFormat( deviceContext ) == 0 )
  {
    PIXELFORMATDESCRIPTOR format{};
    format.nSize = sizeof( format );
    format.nVersion = 1;
    format.dwFlags = PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER;
    format.iPixelType = PFD_TYPE_RGBA;
    format.cColorBits = 32;
    format.cDepthBits = 16;
    format.iLayerType = PFD_MAIN_PLANE;
    const int selected = ChoosePixelFormat( deviceContext, &format );
    if ( selected == 0 || !SetPixelFormat( deviceContext, selected, &format ) )
    {
      NE_LOG_ERROR( "RenderSystem", "Cannot set the OpenGL pixel format" );
      return nullptr;
    }
  }

  const HGLRC context = wglCreateContext( deviceContext );
  if ( !context )
  {
    NE_LOG_ERROR( "RenderSystem", "Cannot create the OpenGL context" );
    return nullptr;
  }

  return std::make_unique<WGLContext>( deviceContext, context );
}

} // namespace Nebulae
