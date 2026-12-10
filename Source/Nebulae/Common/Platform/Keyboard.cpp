#include <Nebulae/Common/Common.h>

#include <cctype>

using namespace Nebulae;

bool Keyboard::IsPrintableKey( KeyCode& key, Flags<ModKey> modKeys )
{
  if ( ( modKeys & MOD_KEY_NUM ) == nullptr )
  {
    Keyboard::KeypadKeyToPrintable( key, modKeys );
  }

  if ( key >= VKC_DELETE )
  {
    return false;
  }

  return ( std::isprint( static_cast<char>( key ) ) > 0 );
}

void Keyboard::KeypadKeyToPrintable( KeyCode& key, Flags<ModKey> modKeys )
{
  if ( VKC_KP0 <= key && key <= VKC_KP9 && ( ( modKeys & MOD_KEY_NUM ) != nullptr ) )
  {
    key = KeyCode( VKC_0 + ( key - VKC_KP0 ) );
  }
  else
  {
    switch ( key )
    {
    case VKC_KP_PERIOD:
      if ( modKeys & MOD_KEY_NUM )
      {
        key = VKC_PERIOD;
      }
      break;
    case VKC_KP_DIVIDE:
      key = VKC_SLASH;
      break;
    case VKC_KP_MULTIPLY:
      key = VKC_ASTERISK;
      break;
    case VKC_KP_MINUS:
      key = VKC_MINUS;
      break;
    case VKC_KP_PLUS:
      key = VKC_PLUS;
      break;
    case VKC_KP_EQUALS:
      key = VKC_EQUALS;
      break;
    default:
      break;
    }
  }
}
