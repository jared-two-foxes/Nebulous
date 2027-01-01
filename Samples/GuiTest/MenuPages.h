#ifndef NEBULAE_GUITEST_MENUPAGES_H_
#define NEBULAE_GUITEST_MENUPAGES_H_

#include <Nebulae/Common/Common.h>

#include <memory>
#include <string>

namespace Nebulae
{
class ButtonControl;
class Control;
class Font;
class GuiManager;
class SubTexture;
class TextControl;

/** The two pages of the GUI sample: a main menu and a settings page.
 *
 *  Each page is a plain Control that holds its widgets as children, so showing another page means hiding one and
 *  showing the other. The pages own the widgets; the GuiManager only refers to them.
 */
class MenuPages
{
public:
  /** What the pages are drawn with. The textures must outlive the pages. */
  struct Style
  {
    std::shared_ptr<Font> titleFont;
    std::shared_ptr<Font> font;
    SubTexture* banner;        ///< Behind each page's title.
    const SubTexture* pressed; ///< A button's appearance while it is held.
  };

  /** Builds both pages, registers them with \a gui and shows the main one. */
  MenuPages( GuiManager& gui, int width, int height, const Style& style );
  ~MenuPages();

private:
  std::unique_ptr<Control> BuildMainPage( int width, int height );
  std::unique_ptr<Control> BuildSettingsPage( int width, int height );

  void AddNameBox( Control& page ) const;
  void AddVolumeSlider( Control& page ) const;
  void AddDifficultyList( Control& page ) const;

  void AddTitle( Control& page, const std::string& text ) const;
  TextControl* AddLabel( Control& page, const std::string& name, int y, const std::string& text ) const;
  ButtonControl* AddButton( Control& page, const std::string& name, int y, const std::string& caption ) const;
  void Open( Control& page );

  GuiManager& m_gui;
  Style m_style;
  std::unique_ptr<Control> m_mainPage;
  std::unique_ptr<Control> m_settingsPage;
  int m_timesPlayed = 0;
  bool m_soundOn = true;
};

} // namespace Nebulae

#endif // NEBULAE_GUITEST_MENUPAGES_H_
