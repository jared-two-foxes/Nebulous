#include <Nebulae/Common/Common.h>
#include <Nebulae/Common/Platform/Linux/SDLPlatform.h>

#include <SDL2/SDL.h>

#include <algorithm>
#include <codecvt>
#include <filesystem>
#include <locale>

namespace Nebulae
{
namespace
{

using Utf8 = std::wstring_convert<std::codecvt_utf8<wchar_t>>;

KeyCode TranslateKey( SDL_Keycode key )
{
  if ( key >= SDLK_a && key <= SDLK_z )
    return static_cast<KeyCode>( VKC_A + key - SDLK_a );
  if ( key >= SDLK_SPACE && key <= SDLK_BACKQUOTE )
    return static_cast<KeyCode>( key );
  if ( key >= SDLK_F1 && key <= SDLK_F12 )
    return static_cast<KeyCode>( VKC_F1 + key - SDLK_F1 );
  if ( key >= SDLK_KP_1 && key <= SDLK_KP_9 )
    return static_cast<KeyCode>( VKC_KP1 + key - SDLK_KP_1 );

  switch ( key )
  {
  case SDLK_BACKSPACE: return VKC_BACKSPACE;
  case SDLK_TAB: return VKC_TAB;
  case SDLK_RETURN: return VKC_RETURN;
  case SDLK_ESCAPE: return VKC_ESCAPE;
  case SDLK_DELETE: return VKC_DELETE;
  case SDLK_UP: return VKC_UP;
  case SDLK_DOWN: return VKC_DOWN;
  case SDLK_LEFT: return VKC_LEFT;
  case SDLK_RIGHT: return VKC_RIGHT;
  case SDLK_INSERT: return VKC_INSERT;
  case SDLK_HOME: return VKC_HOME;
  case SDLK_END: return VKC_END;
  case SDLK_PAGEUP: return VKC_PAGEUP;
  case SDLK_PAGEDOWN: return VKC_PAGEDOWN;
  case SDLK_LSHIFT: return VKC_LSHIFT;
  case SDLK_RSHIFT: return VKC_RSHIFT;
  case SDLK_LCTRL: return VKC_LCTRL;
  case SDLK_RCTRL: return VKC_RCTRL;
  case SDLK_LALT: return VKC_LALT;
  case SDLK_RALT: return VKC_RALT;
  case SDLK_LGUI: return VKC_LMETA;
  case SDLK_RGUI: return VKC_RMETA;
  case SDLK_CAPSLOCK: return VKC_CAPSLOCK;
  case SDLK_NUMLOCKCLEAR: return VKC_NUMLOCK;
  case SDLK_KP_0: return VKC_KP0;
  case SDLK_KP_ENTER: return VKC_KP_ENTER;
  case SDLK_KP_PERIOD: return VKC_KP_PERIOD;
  case SDLK_KP_DIVIDE: return VKC_KP_DIVIDE;
  case SDLK_KP_MULTIPLY: return VKC_KP_MULTIPLY;
  case SDLK_KP_MINUS: return VKC_KP_MINUS;
  case SDLK_KP_PLUS: return VKC_KP_PLUS;
  case SDLK_KP_EQUALS: return VKC_KP_EQUALS;
  default: return VKC_UNKNOWN;
  }
}

Flags<ModKey> TranslateModifiers( Uint16 modifiers )
{
  Flags<ModKey> result;
  if ( modifiers & KMOD_LSHIFT ) result |= MOD_KEY_LSHIFT;
  if ( modifiers & KMOD_RSHIFT ) result |= MOD_KEY_RSHIFT;
  if ( modifiers & KMOD_LCTRL ) result |= MOD_KEY_LCTRL;
  if ( modifiers & KMOD_RCTRL ) result |= MOD_KEY_RCTRL;
  if ( modifiers & KMOD_LALT ) result |= MOD_KEY_LALT;
  if ( modifiers & KMOD_RALT ) result |= MOD_KEY_RALT;
  if ( modifiers & KMOD_LGUI ) result |= MOD_KEY_LMETA;
  if ( modifiers & KMOD_RGUI ) result |= MOD_KEY_RMETA;
  if ( modifiers & KMOD_CAPS ) result |= MOD_KEY_CAPS;
  if ( modifiers & KMOD_NUM ) result |= MOD_KEY_NUM;
  if ( modifiers & KMOD_MODE ) result |= MOD_KEY_MODE;
  return result;
}

MouseButton TranslateButton( Uint8 button )
{
  switch ( button )
  {
  case SDL_BUTTON_LEFT: return Button1;
  case SDL_BUTTON_RIGHT: return Button2;
  case SDL_BUTTON_MIDDLE: return Button3;
  case SDL_BUTTON_X1: return Button4;
  case SDL_BUTTON_X2: return Button5;
  default: return Count;
  }
}

Uint32 EventWindow( const SDL_Event& event )
{
  switch ( event.type )
  {
  case SDL_WINDOWEVENT: return event.window.windowID;
  case SDL_KEYDOWN:
  case SDL_KEYUP: return event.key.windowID;
  case SDL_TEXTINPUT: return event.text.windowID;
  case SDL_MOUSEBUTTONDOWN:
  case SDL_MOUSEBUTTONUP: return event.button.windowID;
  case SDL_MOUSEMOTION: return event.motion.windowID;
  default: return 0;
  }
}

} // namespace

SDLWindow::~SDLWindow() { Destroy(); }

bool SDLWindow::Initiate( void* )
{
  const auto position = GetPosition();
  m_window = SDL_CreateWindow( Utf8{}.to_bytes( GetCaption() ).c_str(), position.x, position.y, GetWidth(), GetHeight(),
                               SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIDDEN );
  if ( !m_window )
  {
    NE_LOG_ERROR( "Platform", "SDL window creation failed: {}", SDL_GetError() );
  }
  return m_window != nullptr;
}

void SDLWindow::Destroy()
{
  if ( m_window )
  {
    SDL_DestroyWindow( m_window );
    m_window = nullptr;
  }
}

void SDLWindow::Show()
{
  if ( m_window )
    SDL_ShowWindow( m_window );
}

void SDLWindow::MoveAndResize( int x, int y, int width, int height )
{
  Window::MoveAndResize( x, y, width, height );
  if ( m_window )
  {
    SDL_SetWindowPosition( m_window, x, y );
    SDL_SetWindowSize( m_window, width, height );
  }
}

void SDLWindow::SetCaption( const wchar_t* caption )
{
  Window::SetCaption( caption );
  if ( m_window )
    SDL_SetWindowTitle( m_window, Utf8{}.to_bytes( GetCaption() ).c_str() );
}

SDLPlatform::~SDLPlatform() { Destroy(); }

bool SDLPlatform::Initiate()
{
  if ( m_initialized )
    return true;

  if ( SDL_InitSubSystem( SDL_INIT_VIDEO ) != 0 )
  {
    NE_LOG_ERROR( "Platform", "SDL video initialization failed: {}", SDL_GetError() );
    return false;
  }

  m_initialized = true;
  m_fileSystem = std::make_shared<FileSystem>();
  m_clock.Init();
  SDL_GL_SetAttribute( SDL_GL_CONTEXT_MAJOR_VERSION, 3 );
  SDL_GL_SetAttribute( SDL_GL_CONTEXT_MINOR_VERSION, 2 );
  SDL_GL_SetAttribute( SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_COMPATIBILITY );
  SDL_GL_SetAttribute( SDL_GL_DOUBLEBUFFER, 1 );
  SDL_GL_SetAttribute( SDL_GL_DEPTH_SIZE, 16 );
  SDL_StartTextInput();
  return true;
}

void SDLPlatform::Destroy()
{
  if ( !m_initialized )
    return;

  for ( const auto& window : m_windows )
    window->Destroy();
  m_windows.clear();
  SDL_StopTextInput();
  SDL_QuitSubSystem( SDL_INIT_VIDEO );
  m_fileSystem.reset();
  m_initialized = false;
}

Platform::WindowPtr SDLPlatform::CreateApplicationWindow( int x, int y, int w, int h, WindowPtr parent )
{
  if ( !m_initialized || parent )
    return nullptr;

  auto window = std::make_shared<SDLWindow>();
  window->MoveAndResize( x, y, w, h );
  window->SetCaption( L"Nebulae" );
  if ( !window->Initiate( nullptr ) )
    return nullptr;

  m_windows.push_back( window );
  return window;
}

void SDLPlatform::DestroyWindow( WindowPtr window )
{
  const auto it = std::find( m_windows.begin(), m_windows.end(), window );
  if ( it != m_windows.end() )
  {
    ( *it )->Destroy();
    m_windows.erase( it );
  }
}

void SDLPlatform::SetWorkingDirectory( const char* directory ) { std::filesystem::current_path( directory ); }

bool SDLPlatform::MessagePump()
{
  SDL_Event event;
  while ( SDL_PollEvent( &event ) )
  {
    if ( event.type == SDL_QUIT )
      return true;

    const auto id = EventWindow( event );
    if ( !id )
      continue;

    const auto it = std::find_if( m_windows.begin(), m_windows.end(), [id]( const auto& window ) {
      return SDL_GetWindowID( window->NativeWindow() ) == id;
    } );
    if ( it == m_windows.end() )
      continue;

    auto window = *it;
    const auto modifiers = TranslateModifiers( SDL_GetModState() );

    switch ( event.type )
    {
    case SDL_WINDOWEVENT:
      if ( event.window.event == SDL_WINDOWEVENT_CLOSE )
        return true;
      if ( event.window.event == SDL_WINDOWEVENT_FOCUS_LOST )
        m_keyboard = Keyboard{};
      if ( event.window.event == SDL_WINDOWEVENT_MOVED || event.window.event == SDL_WINDOWEVENT_SIZE_CHANGED )
      {
        int x, y, w, h;
        SDL_GetWindowPosition( window->NativeWindow(), &x, &y );
        SDL_GetWindowSize( window->NativeWindow(), &w, &h );
        window->Window::MoveAndResize( x, y, w, h );
      }
      break;
    case SDL_KEYDOWN:
    case SDL_KEYUP:
    {
      const auto key = TranslateKey( event.key.keysym.sym );
      const auto keyModifiers = TranslateModifiers( event.key.keysym.mod );
      if ( key == VKC_UNKNOWN )
        break;
      m_keyboard.SetKeyState( key, event.type == SDL_KEYDOWN );
      m_keyboard.Fetch();
      if ( event.type == SDL_KEYDOWN )
      {
        auto printableKey = key;
        Keyboard::KeypadKeyToPrintable( printableKey, keyModifiers );
        if ( ( keyModifiers & ( MOD_KEY_CTRL | MOD_KEY_ALT | MOD_KEY_META ) ) ||
             !Keyboard::IsPrintableKey( printableKey, keyModifiers ) )
          window->KeyPressed( key, 0, keyModifiers );
      }
      else
        window->KeyReleased( key, 0, keyModifiers );
      break;
    }
    case SDL_TEXTINPUT:
      for ( const auto codePoint : Utf8{}.from_bytes( event.text.text ) )
        window->KeyPressed( VKC_UNKNOWN, static_cast<uint32>( codePoint ), modifiers );
      break;
    case SDL_MOUSEBUTTONDOWN:
    case SDL_MOUSEBUTTONUP:
    {
      const auto button = TranslateButton( event.button.button );
      if ( button == Count )
        break;
      if ( event.type == SDL_MOUSEBUTTONDOWN )
        window->ButtonPressed( event.button.x, event.button.y, button, modifiers );
      else
        window->ButtonReleased( event.button.x, event.button.y, button, modifiers );
      break;
    }
    case SDL_MOUSEMOTION:
      for ( const Uint8 button : { SDL_BUTTON_LEFT, SDL_BUTTON_RIGHT, SDL_BUTTON_MIDDLE, SDL_BUTTON_X1, SDL_BUTTON_X2 } )
      {
        if ( event.motion.state & SDL_BUTTON( button ) )
          window->ButtonDragged( event.motion.x, event.motion.y, TranslateButton( button ), modifiers );
      }
      break;
    }
  }
  return false;
}

} // namespace Nebulae
