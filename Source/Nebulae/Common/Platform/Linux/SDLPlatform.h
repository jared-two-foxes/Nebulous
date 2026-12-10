#ifndef NEBULAE_COMMON_PLATFORM_LINUX_SDLPLATFORM_H_
#define NEBULAE_COMMON_PLATFORM_LINUX_SDLPLATFORM_H_

#include <Nebulae/Common/Platform/Platform.h>
#include <Nebulae/Common/Window/Window.h>

struct SDL_Window;

namespace Nebulae
{

class SDLWindow final : public Window
{
public:
  ~SDLWindow() override;
  bool Initiate( void* ) override;
  void Destroy() override;
  void Show() override;
  void MoveAndResize( int x, int y, int width, int height ) override;
  void SetCaption( const wchar_t* caption ) override;
  SDL_Window* NativeWindow() const { return m_window; }

private:
  SDL_Window* m_window = nullptr;
};

class SDLPlatform final : public Platform
{
public:
  ~SDLPlatform() override;
  bool Initiate() override;
  void Destroy() override;
  bool MessagePump() override;
  void SetWorkingDirectory( const char* directory ) override;
  WindowPtr CreateApplicationWindow( int x, int y, int w, int h, WindowPtr parent ) override;
  void DestroyWindow( WindowPtr window ) override;

private:
  std::vector<std::shared_ptr<SDLWindow>> m_windows;
  bool m_initialized = false;
};

} // namespace Nebulae

#endif
