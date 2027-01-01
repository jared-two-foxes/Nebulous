#include "MenuPages.h"

#include <Nebulae/Beta/Gui/Control/ButtonControl.h>
#include <Nebulae/Beta/Gui/Control/StaticGraphic.h>
#include <Nebulae/Beta/Gui/Control/TextControl.h>
#include <Nebulae/Beta/Gui/GuiManager.h>
#include <Nebulae/Beta/Gui/WidgetFactory.h>

using namespace Nebulae;

namespace
{
// Widgets sit in one column down the middle of the window.
constexpr int ColumnWidth = 360;
constexpr int RowHeight = 80;
constexpr int TitleY = 60;
constexpr int StatusY = 190;
constexpr int FirstButtonY = 270;
constexpr int SecondButtonY = 370;

const Colour ButtonColour( 60, 120, 190, 255 );
const Colour BannerColour( 70, 90, 150, 255 );

int ColumnX( const Control& page ) { return ( page.GetWidth() - ColumnWidth ) / 2; }
} // namespace

MenuPages::MenuPages( GuiManager& gui, int width, int height, const Style& style ) : m_gui( gui ), m_style( style )
{
  m_mainPage = BuildMainPage( width, height );
  m_settingsPage = BuildSettingsPage( width, height );
  m_gui.Register( m_mainPage.get() );
  m_gui.Register( m_settingsPage.get() );
  Open( *m_mainPage );
}

MenuPages::~MenuPages()
{
  m_gui.Remove( m_mainPage.get() );
  m_gui.Remove( m_settingsPage.get() );
}

std::unique_ptr<Control> MenuPages::BuildMainPage( int width, int height )
{
  auto page = std::make_unique<Control>( *m_gui.GetWidgetFactory(), 0, 0, width, height );
  AddTitle( *page, "Nebulous" );
  TextControl* status = AddLabel( *page, "status", StatusY, "Press Play" );

  ButtonControl* play = AddButton( *page, "play", FirstButtonY, "Play" );
  play->ClickedSignal.connect(
    [this, status] { status->SetText( "Times played: " + std::to_string( ++m_timesPlayed ) ); } );

  ButtonControl* settings = AddButton( *page, "settings", SecondButtonY, "Settings" );
  settings->ClickedSignal.connect( [this] { Open( *m_settingsPage ); } );
  return page;
}

std::unique_ptr<Control> MenuPages::BuildSettingsPage( int width, int height )
{
  auto page = std::make_unique<Control>( *m_gui.GetWidgetFactory(), 0, 0, width, height );
  AddTitle( *page, "Settings" );

  ButtonControl* sound = AddButton( *page, "sound", FirstButtonY, "Sound: on" );
  sound->ClickedSignal.connect(
    [this, sound]
    {
      m_soundOn = !m_soundOn;
      sound->SetText( m_soundOn ? "Sound: on" : "Sound: off" );
    } );

  ButtonControl* back = AddButton( *page, "back", SecondButtonY, "Back" );
  back->ClickedSignal.connect( [this] { Open( *m_mainPage ); } );
  return page;
}

void MenuPages::AddTitle( Control& page, const std::string& text ) const
{
  const auto factory = m_gui.GetWidgetFactory();
  StaticGraphic* banner =
    factory->CreateStaticGraphic( ColumnX( page ), TitleY, ColumnWidth, RowHeight, m_style.banner );
  banner->SetColour( BannerColour );
  page.AttachChild( banner );
  page.AttachChild( factory->CreateTextControl( ColumnX( page ), TitleY, ColumnWidth, RowHeight, text,
                                                m_style.titleFont, CLR_WHITE, FORMAT_CENTER | FORMAT_VCENTER ) );
}

TextControl* MenuPages::AddLabel( Control& page, const std::string& name, int y, const std::string& text ) const
{
  TextControl* label =
    m_gui.GetWidgetFactory()->CreateTextControl( ColumnX( page ), y, ColumnWidth, RowHeight / 2, text, m_style.font,
                                                 CLR_YELLOW, FORMAT_CENTER | FORMAT_VCENTER );
  label->SetName( name );
  page.AttachChild( label );
  return label;
}

ButtonControl* MenuPages::AddButton( Control& page, const std::string& name, int y, const std::string& caption ) const
{
  ButtonControl* button = m_gui.GetWidgetFactory()->CreateButton( ColumnX( page ), y, ColumnWidth, RowHeight, caption,
                                                                  m_style.font, ButtonColour, CLR_WHITE );
  button->SetName( name );
  button->SetTextFormat( FORMAT_CENTER );
  button->SetPressedGraphic( *m_style.pressed );
  page.AttachChild( button );
  return button;
}

void MenuPages::Open( Control& page )
{
  // Hide the children too: a hidden parent's children could otherwise still be clicked.
  m_mainPage->Hide( true );
  m_settingsPage->Hide( true );
  page.Show( true );
}
