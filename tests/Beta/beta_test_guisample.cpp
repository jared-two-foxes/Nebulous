#include <Nebulae/Common/FileSystem/DiskFileDevice.h>
#include <Nebulae/Common/FileSystem/FileSystem.h>

#include <Nebulae/Alpha/Texture/SubTexture.h>
#include <Nebulae/Alpha/Texture/TextureImpl.h>

#include <Nebulae/Beta/Font/Font.h>
#include <Nebulae/Beta/Gui/Control/EditControl.h>
#include <Nebulae/Beta/Gui/Control/ListBox.h>
#include <Nebulae/Beta/Gui/Control/Slider.h>
#include <Nebulae/Beta/Gui/Control/TextControl.h>
#include <Nebulae/Beta/Gui/GuiManager.h>

#include <Mock/MockRenderSystem.h>
#include <Mock/MockWindow.h>

#include "Samples/GuiTest/MenuPages.h"
#include "gtest/gtest.h"

#include <chrono>
#include <thread>

using namespace Nebulae;

/// Clicks through the pages of the GUI sample.
class GuiSamplePages : public ::testing::Test
{
protected:
  void SetUp() override
  {
    m_fileSystem = std::make_shared<FileSystem>();
    m_fileSystem->Mount( "disk", new DiskFileDevice( "../../tests/Assets" ) );
    m_device = std::make_shared<::testing::NiceMock<MockRenderDevice>>( m_fileSystem, std::make_shared<MockWindow>() );
    m_device->Initiate();
    m_gui = std::make_unique<GuiManager>( m_fileSystem, m_device );
    ON_CALL( *m_device, CreateTextureImpl( ::testing::_ ) )
      .WillByDefault( []( const std::string& name ) { return new TextureImpl( name ); } );
    m_graphic = std::make_unique<SubTexture>( m_device->CreateTexture( "white.png", false ), 0.0f, 0.0f, 1.0f, 1.0f );

    const std::shared_ptr<Font> font = m_gui->GetFont( "fonts/consola.ttf", 24 );
    ASSERT_TRUE( font );
    m_pages = std::make_unique<MenuPages>( *m_gui, 640, 960,
                                           MenuPages::Style{ font, font, m_graphic.get(), m_graphic.get() } );
  }

  /// Returns the named widget if it is on the page being shown.
  Widget* Shown( const char* name ) const
  {
    Widget* widget = m_gui->Find( name );
    return widget && widget->IsVisible() ? widget : nullptr;
  }

  std::string TextOf( const char* name ) const { return static_cast<TextControl*>( Shown( name ) )->GetText(); }

  /// Presses and releases in the middle of where the named widget is, whether or not it is shown.
  void Click( const char* name )
  {
    const Widget* widget = m_gui->Find( name );
    ASSERT_TRUE( widget ) << name;
    ClickAt( MiddleOf( *widget ) );
  }

  static Point MiddleOf( const Widget& widget )
  {
    return Point( ( widget.GetUpperLeft().x + widget.GetLowerRight().x ) / 2,
                  ( widget.GetUpperLeft().y + widget.GetLowerRight().y ) / 2 );
  }

  void ClickAt( const Point& middle )
  {
    m_gui->HandleEvents( GuiManager::TOUCHDOWN, VKC_UNKNOWN, 0, Flags<ModKey>(), middle, Point( 0, 0 ) );
    m_gui->HandleEvents( GuiManager::TOUCHUP, VKC_UNKNOWN, 0, Flags<ModKey>(), middle, Point( 0, 0 ) );
  }

  std::shared_ptr<FileSystem> m_fileSystem;
  std::shared_ptr<::testing::NiceMock<MockRenderDevice>> m_device;
  std::unique_ptr<GuiManager> m_gui;
  std::unique_ptr<SubTexture> m_graphic;
  std::unique_ptr<MenuPages> m_pages;
};

TEST_F( GuiSamplePages, StartsOnTheMainPage )
{
  EXPECT_TRUE( Shown( "play" ) );
  EXPECT_TRUE( Shown( "settings" ) );
  EXPECT_FALSE( Shown( "sound" ) );
  EXPECT_FALSE( Shown( "back" ) );
}

TEST_F( GuiSamplePages, PlayCountsEveryClick )
{
  EXPECT_EQ( "Press Play", TextOf( "status" ) );
  Click( "play" );
  Click( "play" );
  EXPECT_EQ( "Times played: 2", TextOf( "status" ) );
}

TEST_F( GuiSamplePages, MovesToSettingsAndBack )
{
  Click( "settings" );
  EXPECT_TRUE( Shown( "sound" ) );
  EXPECT_FALSE( Shown( "play" ) );

  // The settings button that now sits where Play was takes the click, and Play does not.
  Click( "sound" );
  EXPECT_EQ( "Sound: off", TextOf( "sound" ) );

  Click( "back" );
  EXPECT_TRUE( Shown( "play" ) );
  EXPECT_FALSE( Shown( "sound" ) );
  EXPECT_EQ( "Press Play", TextOf( "status" ) );
}

TEST_F( GuiSamplePages, TypingANameGreetsIt )
{
  Click( "settings" );
  EXPECT_EQ( "Hello, Player", TextOf( "greeting" ) );

  Click( "name" );
  m_gui->HandleEvents( GuiManager::KEYPRESS, VKC_END, 0, Flags<ModKey>(), Point( 0, 0 ), Point( 0, 0 ) );
  m_gui->HandleEvents( GuiManager::KEYPRESS, VKC_UNKNOWN, '2', Flags<ModKey>(), Point( 0, 0 ), Point( 0, 0 ) );

  EXPECT_EQ( "Player2", static_cast<TextControl*>( Shown( "name" ) )->GetText() );
  EXPECT_EQ( "Hello, Player2", TextOf( "greeting" ) );
}

TEST_F( GuiSamplePages, DraggingTheSliderChangesTheVolume )
{
  Click( "settings" );
  const Slider* slider = static_cast<const Slider*>( Shown( "volume" ) );
  const Point tab = MiddleOf( *slider->GetTab() );
  const Point end( slider->GetLowerRight().x + 20, tab.y );

  m_gui->HandleEvents( GuiManager::TOUCHDOWN, VKC_UNKNOWN, 0, Flags<ModKey>(), tab, Point( 0, 0 ) );
  // A press only becomes a drag once it has been held for a moment.
  std::this_thread::sleep_for( std::chrono::milliseconds( m_gui->GetMinDragTime() + 20 ) );
  m_gui->HandleEvents( GuiManager::TOUCHDRAG, VKC_UNKNOWN, 0, Flags<ModKey>(), end, Point( 0, 0 ) );
  m_gui->HandleEvents( GuiManager::TOUCHUP, VKC_UNKNOWN, 0, Flags<ModKey>(), end, Point( 0, 0 ) );

  EXPECT_EQ( "Volume: 100", TextOf( "volume-label" ) );
}

TEST_F( GuiSamplePages, ClickingARowChoosesIt )
{
  Click( "settings" );
  EXPECT_EQ( "Difficulty: Normal", TextOf( "difficulty-label" ) );

  const ListBox* list = static_cast<const ListBox*>( Shown( "difficulty" ) );
  ClickAt( MiddleOf( *list->GetRow( 2 ).at( 0 ) ) );

  EXPECT_EQ( "Difficulty: Hard", TextOf( "difficulty-label" ) );
  ASSERT_EQ( 1u, list->Selections().size() );

  Click( "back" );
  Click( "settings" );
  EXPECT_EQ( "Difficulty: Hard", TextOf( "difficulty-label" ) );
  EXPECT_EQ( 1u, list->Selections().size() );
}
