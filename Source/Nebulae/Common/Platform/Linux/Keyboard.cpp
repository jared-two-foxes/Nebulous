#include <Nebulae/Common/Common.h>
#include <Nebulae/Common/Platform/Keyboard.h>

#include <SDL2/SDL.h>

#include <algorithm>
#include <cctype>

namespace Nebulae
{

bool Keyboard::IsKeyDown( KeyCode key ) const { return ( m_keyboardState[key] & 0x80 ) != 0; }
bool Keyboard::IsKeyUp( KeyCode key ) const { return !IsKeyDown( key ); }
bool Keyboard::IsToggled( KeyCode key ) const { return ( m_keyboardState[key] & 1 ) != 0; }

void Keyboard::SetKeyState( KeyCode key, bool down )
{
  const bool toggled = IsToggled( key ) != ( down && IsKeyUp( key ) );
  m_keyboardState[key] = ( down ? 0x80 : 0 ) | ( toggled ? 1 : 0 );

  m_keyboardState[VKC_SHIFT] = ( IsKeyDown( VKC_LSHIFT ) || IsKeyDown( VKC_RSHIFT ) ) ? 0x80 : 0;
  m_keyboardState[VKC_CTRL] = ( IsKeyDown( VKC_LCTRL ) || IsKeyDown( VKC_RCTRL ) ) ? 0x80 : 0;
  m_keyboardState[VKC_ALT] = ( IsKeyDown( VKC_LALT ) || IsKeyDown( VKC_RALT ) ) ? 0x80 : 0;
}

void Keyboard::GetAllStates( uint8* state ) { std::copy_n( m_keyboardState, 256, state ); }

void Keyboard::Fetch()
{
  // SDL updates the physical key states during the event pump.
  const auto modifiers = SDL_GetModState();
  for ( const auto& [key, modifier] : { std::pair{ VKC_CAPSLOCK, KMOD_CAPS }, std::pair{ VKC_NUMLOCK, KMOD_NUM } } )
    m_keyboardState[key] = ( m_keyboardState[key] & 0x80 ) | ( ( modifiers & modifier ) ? 1 : 0 );
}

int32 Keyboard::ConvertKeycodeToAscii( KeyCode key, Flags<ModKey> modifiers, uint8* asciiChar )
{
  KeypadKeyToPrintable( key, modifiers );
  if ( !IsPrintableKey( key, modifiers ) )
    return 0;

  const bool upper = !!( modifiers & MOD_KEY_SHIFT ) != !!( modifiers & MOD_KEY_CAPS );
  *asciiChar = static_cast<uint8>( upper ? key : std::tolower( key ) );
  return 1;
}

int32 Keyboard::ToUnicode( KeyCode key, uint32* unicodeChar )
{
  // Layout-dependent text and compose sequences are delivered by SDL_TEXTINPUT.
  Flags<ModKey> modifiers;
  const auto state = SDL_GetModState();
  if ( state & KMOD_SHIFT ) modifiers |= MOD_KEY_SHIFT;
  if ( state & KMOD_CAPS ) modifiers |= MOD_KEY_CAPS;
  if ( state & KMOD_NUM ) modifiers |= MOD_KEY_NUM;
  uint8 ascii = 0;
  const auto count = ConvertKeycodeToAscii( key, modifiers, &ascii );
  if ( count )
    *unicodeChar = ascii;
  return count;
}

} // namespace Nebulae
