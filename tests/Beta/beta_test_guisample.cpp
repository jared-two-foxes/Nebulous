#include <Nebulae/Common/FileSystem/DiskFileDevice.h>
#include <Nebulae/Common/FileSystem/FileSystem.h>

#include <Nebulae/Alpha/Texture/SubTexture.h>
#include <Nebulae/Alpha/Texture/TextureImpl.h>

#include <Nebulae/Beta/Font/Font.h>
#include <Nebulae/Beta/Gui/Control/TextControl.h>
#include <Nebulae/Beta/Gui/GuiManager.h>

#include <Mock/MockRenderSystem.h>
#include <Mock/MockWindow.h>

#include "Samples/GuiTest/MenuPages.h"
#include "gtest/gtest.h"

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
    const Point middle( ( widget->GetUpperLeft().x + widget->GetLowerRight().x ) / 2,
                        ( widget->GetUpperLeft().y + widget->GetLowerRight().y ) / 2 );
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
