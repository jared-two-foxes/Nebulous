#include "MenuPages.h"

#include <Nebulae/Beta/Gui/Control/ButtonControl.h>
#include <Nebulae/Beta/Gui/Control/EditControl.h>
#include <Nebulae/Beta/Gui/Control/ListBox.h>
#include <Nebulae/Beta/Gui/Control/Slider.h>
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

// The settings page, from the top.
constexpr int NameY = 180;
constexpr int GreetingY = 230;
constexpr int VolumeLabelY = 300;
constexpr int SliderY = 345;
constexpr int SliderHeight = 40;
constexpr int SliderTabWidth = 24;
constexpr int ListY = 420;
constexpr int ListHeight = 130;
constexpr int ListRowHeight = 40;
constexpr int DifficultyLabelY = 565;
constexpr int SoundY = 640;
constexpr int BackY = 740;

const Colour ButtonColour( 60, 120, 190, 255 );
const Colour BannerColour( 70, 90, 150, 255 );
const Colour PanelColour( 35, 50, 80, 255 ); // Inside the edit box and the list.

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
  // The widgets live as long as the pages, so what is chosen here is still set when the page is opened again.
  AddNameBox( *page );
  AddVolumeSlider( *page );
  AddDifficultyList( *page );

  ButtonControl* sound = AddButton( *page, "sound", SoundY, "Sound: on" );
  sound->ClickedSignal.connect(
    [this, sound]
    {
      m_soundOn = !m_soundOn;
      sound->SetText( m_soundOn ? "Sound: on" : "Sound: off" );
    } );

  ButtonControl* back = AddButton( *page, "back", BackY, "Back" );
  back->ClickedSignal.connect( [this] { Open( *m_mainPage ); } );
  return page;
}

void MenuPages::AddNameBox( Control& page ) const
{
  EditControl* edit = m_gui.GetWidgetFactory()->CreateEditControl(
    ColumnX( page ), NameY, ColumnWidth, "Player", m_style.font, ButtonColour, CLR_WHITE, PanelColour );
  edit->SetName( "name" );
  page.AttachChild( edit );

  TextControl* greeting = AddLabel( page, "greeting", GreetingY, "Hello, Player" );
  edit->EditedSignal.connect( [greeting]( const std::string& name ) { greeting->SetText( "Hello, " + name ); } );
}

void MenuPages::AddVolumeSlider( Control& page ) const
{
  TextControl* label = AddLabel( page, "volume-label", VolumeLabelY, "Volume: 50" );

  Slider* slider = m_gui.GetWidgetFactory()->CreateSlider( ColumnX( page ), SliderY, ColumnWidth, SliderHeight, 0, 100,
                                                           SliderTabWidth );
  slider->SetName( "volume" );
  slider->SetColour( ButtonColour );
  slider->SlideTo( 50 );
  slider->SlidSignal.connect( [label]( Real value, Real, Real )
                              { label->SetText( "Volume: " + std::to_string( static_cast<int>( value ) ) ); } );
  page.AttachChild( slider );
}

void MenuPages::AddDifficultyList( Control& page ) const
{
  const auto factory = m_gui.GetWidgetFactory();
  ListBox* list =
    factory->CreateListBox( ColumnX( page ), ListY, ColumnWidth, ListHeight, ButtonColour, PanelColour );
  list->SetName( "difficulty" );
  // The style applies to rows as they are inserted, so set it first.
  list->SetStyle( LIST_SINGLESEL | LIST_NOSORT | LIST_CENTER );
  page.AttachChild( list );

  for ( const char* choice : { "Easy", "Normal", "Hard" } )
  {
    // The list box owns its rows, and a row owns its cells.
    auto* row = new ListBox::Row( *factory, ColumnWidth, ListRowHeight, "" );
    row->push_back( choice, m_style.font, CLR_WHITE );
    const ListBox::iterator inserted = list->Insert( row );
    if ( std::string( choice ) == "Normal" )
    {
      list->SelectRow( inserted );
    }
  }

  TextControl* label = AddLabel( page, "difficulty-label", DifficultyLabelY, "Difficulty: Normal" );
  list->SelChangedSignal.connect(
    [label]( const ListBox::SelectionSet& selected )
    {
      if ( !selected.empty() )
      {
        const ListBox::Row& row = ***selected.begin();
        label->SetText( "Difficulty: " + static_cast<const TextControl*>( row.at( 0 ) )->GetText() );
      }
    } );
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
