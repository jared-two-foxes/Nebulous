/// @file ScreenStreamGL_test.cpp
/// Draws overlay quads, a sprite batch and a compiled scene stream on the real OpenGL 3 renderer and checks pixels.
/// It needs a display: use xvfb-run.

#include "gtest/gtest.h"

#include <Includes/RenderSystem_OGL.h>
#include <Nebulae/Alpha/Buffer/HardwareBuffer.h>
#include <Nebulae/Alpha/InputLayout/InputLayout.h>
#include <Nebulae/Alpha/InputLayout/VertexDeceleration.h>
#include <Nebulae/Alpha/Shaders/HardwareShader.h>
#include <Nebulae/Alpha/Texture/SubTexture.h>
#include <Nebulae/Alpha/Texture/Texture.h>
#include <Nebulae/Beta/Camera/Camera.h>
#include <Nebulae/Beta/Debug/DebugUtil.h>
#include <Nebulae/Beta/PrimitiveBatch/PrimitiveBatch.h>
#include <Nebulae/Beta/Font/Font.h>
#include <Nebulae/Beta/Gui/Control/ButtonControl.h>
#include <Nebulae/Beta/Gui/Control/EditControl.h>
#include <Nebulae/Beta/Gui/Control/ListBox.h>
#include <Nebulae/Beta/Gui/Control/TextControl.h>
#include <Nebulae/Beta/Gui/GuiManager.h>
#include <Nebulae/Beta/Gui/WidgetFactory.h>
#include <Nebulae/Beta/Gui/WidgetRenderer.h>
#include <Nebulae/Beta/Material/Pass.h>
#include <Nebulae/Beta/Overlay/OverlayRenderer.h>
#include <Nebulae/Beta/RenderQueue/StreamCompiler.h>
#include <Nebulae/Beta/SpriteBatch/SpriteBatch.h>
#include <Nebulae/Common/FileSystem/DiskFileDevice.h>
#include <Nebulae/Common/FileSystem/FileSystem.h>
#include <Nebulae/Common/Platform/Platform.h>
#include <Nebulae/Common/Window/Window.h>

#include <GL/gl.h>

#include <algorithm>
#include <array>
#include <cstdio>
#include <memory>
#include <utility>
#include <vector>

using namespace Nebulae;

namespace
{

using Rgb = std::array<int, 3>;

constexpr Rgb Blue{ 0, 0, 255 };
constexpr Rgb Red{ 255, 0, 0 };
constexpr Rgb Green{ 0, 255, 0 };

class ScreenStreamGL : public ::testing::Test
{
protected:
  void SetUp() override
  {
    m_platform = CreateAndInitiatePlatform();
    ASSERT_TRUE( m_platform && m_platform->Initiate() ) << "No usable display.";
    m_platform->GetFileSystem()->Mount( "disk", new DiskFileDevice( "../../tests/Assets" ) );

    m_window = m_platform->CreateApplicationWindow( 0, 0, 800, 600 );
    ASSERT_TRUE( m_window );
    m_window->Show();

    m_renderer = std::make_shared<RenderSystem_OGL>( m_platform->GetFileSystem(), m_window );
    ASSERT_TRUE( m_renderer->Initiate() );
    std::printf( "GL renderer: %s, version: %s\n", reinterpret_cast<const char*>( glGetString( GL_RENDERER ) ),
                 reinterpret_cast<const char*>( glGetString( GL_VERSION ) ) );

    m_renderer->SetClearColour( 0.0f, 0.0f, 1.0f, 1.0f );
    m_renderer->SetDepthTest( false );
  }

  /// Checks a pixel of the back buffer, given in window pixels from the top left, as the GUI measures them.
  void ExpectColour( const Rgb& expected, int x, int y ) const
  {
    unsigned char pixel[4] = {};
    glReadBuffer( GL_BACK );
    glReadPixels( x, m_window->GetHeight() - 1 - y, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, pixel );
    for ( int i = 0; i < 3; ++i )
    {
      EXPECT_NEAR( expected[i], pixel[i], 1 ) << "channel " << i << " at " << x << "," << y;
    }
  }

  /// Checks that a red quad covers a pixel. The test texture is not white at its edges, so only the channel that the
  /// blue background would leave behind is checked.
  void ExpectCovered( int x, int y ) const
  {
    unsigned char pixel[4] = {};
    glReadBuffer( GL_BACK );
    glReadPixels( x, m_window->GetHeight() - 1 - y, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, pixel );
    EXPECT_EQ( 0, pixel[2] ) << "at " << x << "," << y;
  }

  /// Reads a pixel of the back buffer, given in window pixels from the top left.
  Rgb ReadColour( int x, int y ) const
  {
    unsigned char pixel[4] = {};
    glReadBuffer( GL_BACK );
    glReadPixels( x, m_window->GetHeight() - 1 - y, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, pixel );
    return Rgb{ pixel[0], pixel[1], pixel[2] };
  }

  // Declaration order gives the teardown order: renderer, then window, then platform.
  std::shared_ptr<Platform> m_platform;
  std::shared_ptr<Window> m_window;
  std::shared_ptr<RenderSystem_OGL> m_renderer;
};

TEST_F( ScreenStreamGL, OverlayRectangleCoversItsPixels )
{
  OverlayRenderer overlay( m_renderer, nullptr );
  ASSERT_TRUE( overlay.Init() );
  m_renderer->Clear();

  overlay.FlatRectangle( Point( 100, 50 ), Point( 300, 200 ), Colour( 255, 0, 0, 255 ), CLR_ZERO, 0 );
  glFinish();
  ASSERT_EQ( static_cast<GLenum>( GL_NO_ERROR ), glGetError() );

  ExpectColour( Red, 200, 125 );
  ExpectCovered( 101, 51 );
  ExpectCovered( 298, 198 );
  ExpectColour( Blue, 98, 51 );
  ExpectColour( Blue, 101, 202 );

  // Drawing leaves the application's clear colour alone.
  m_renderer->Clear();
  glFinish();
  ExpectColour( Blue, 200, 125 );
}

TEST_F( ScreenStreamGL, FlatBorderSurroundsTheInterior )
{
  OverlayRenderer overlay( m_renderer, nullptr );
  ASSERT_TRUE( overlay.Init() );
  m_renderer->Clear();

  overlay.FlatRectangle( Point( 100, 100 ), Point( 300, 200 ), Colour( 0, 255, 0, 255 ), Colour( 255, 0, 0, 255 ), 10 );
  glFinish();
  ASSERT_EQ( static_cast<GLenum>( GL_NO_ERROR ), glGetError() );

  // Top, bottom, left and right edges. The test texture shades them, so red is only required to dominate.
  for ( const auto& [x, y] : { std::pair{ 200, 105 }, { 200, 195 }, { 105, 150 }, { 295, 150 } } )
  {
    const Rgb pixel = ReadColour( x, y );
    EXPECT_GT( pixel[0], 100 ) << "at " << x << "," << y;
    EXPECT_EQ( 0, pixel[1] ) << "at " << x << "," << y;
    EXPECT_EQ( 0, pixel[2] ) << "at " << x << "," << y;
  }
  EXPECT_EQ( 0, ReadColour( 200, 150 )[0] );
  EXPECT_GT( ReadColour( 200, 150 )[1], 100 );
  ExpectColour( Blue, 200, 97 );
  ExpectColour( Blue, 303, 150 );
}

TEST_F( ScreenStreamGL, RaisedBevelIsLightAboveAndDarkBelow )
{
  OverlayRenderer overlay( m_renderer, nullptr );
  ASSERT_TRUE( overlay.Init() );
  m_renderer->Clear();

  overlay.BeveledRectangle( Point( 100, 100 ), Point( 300, 200 ), Colour( 255, 0, 0, 255 ), Colour( 0, 100, 0, 255 ),
                            true, 10 );
  glFinish();
  ASSERT_EQ( static_cast<GLenum>( GL_NO_ERROR ), glGetError() );

  // The light colour has green 200 and the dark one 50, before the test texture shades them.
  for ( const auto& [x, y] : { std::pair{ 200, 105 }, { 105, 150 } } )
  {
    const Rgb pixel = ReadColour( x, y );
    EXPECT_GT( pixel[1], 100 ) << "at " << x << "," << y;
    EXPECT_EQ( 0, pixel[2] ) << "at " << x << "," << y;
  }
  for ( const auto& [x, y] : { std::pair{ 200, 195 }, { 295, 150 } } )
  {
    const Rgb pixel = ReadColour( x, y );
    EXPECT_GT( pixel[1], 20 ) << "at " << x << "," << y;
    EXPECT_LT( pixel[1], 60 ) << "at " << x << "," << y;
    EXPECT_EQ( 0, pixel[2] ) << "at " << x << "," << y;
  }
}

TEST_F( ScreenStreamGL, WidgetRendererFillsPlainButtonsAndStacksThemInOrder )
{
  SpriteBatch batcher( m_renderer );
  ASSERT_TRUE( batcher.Init() );
  Texture* white = m_renderer->CreateTexture( "white.png" );
  ASSERT_TRUE( white );
  SubTexture whiteSprite( white, 0.5f, 0.5f, 0.5f, 0.5f );

  GuiManager gui( m_platform->GetFileSystem(), m_renderer );
  WidgetRenderer widgets( m_platform->GetFileSystem(), &batcher, m_renderer );
  const WidgetFactory factory;
  const auto button = [&]( int x, int y, int w, int h, Colour colour )
  {
    return std::unique_ptr<ButtonControl>(
      factory.CreateButton( x, y, w, h, "", std::shared_ptr<Font>(), colour ) );
  };
  const auto behind = button( 100, 100, 200, 100, Colour( 100, 0, 0, 255 ) );
  const auto textured = button( 200, 150, 200, 100, Colour( 200, 200, 0, 255 ) );
  textured->SetUnpressedGraphic( whiteSprite );
  const auto front = button( 250, 120, 100, 100, Colour( 0, 100, 0, 255 ) );
  // Each widget registered is in front of the ones before it.
  gui.Register( behind.get() );
  gui.Register( textured.get() );
  gui.Register( front.get() );

  m_renderer->Clear();
  widgets.Render( gui.GetRegisteredWidgets(), gui.GetFocusWidget() );
  glFinish();
  ASSERT_EQ( static_cast<GLenum>( GL_NO_ERROR ), glGetError() );

  // A plain button is a fill with a one pixel bevel: light above and to the left, dark below.
  ExpectColour( Rgb{ 100, 0, 0 }, 130, 130 );
  ExpectColour( Rgb{ 200, 0, 0 }, 150, 100 );
  ExpectColour( Rgb{ 200, 0, 0 }, 100, 150 );
  ExpectColour( Rgb{ 50, 0, 0 }, 150, 199 );

  // The textured button covers the fill and the bevel of the button behind it.
  ExpectColour( Rgb{ 200, 200, 0 }, 220, 170 );
  ExpectColour( Rgb{ 200, 200, 0 }, 220, 199 );

  // The front button covers the textured one, bevel included.
  ExpectColour( Rgb{ 0, 100, 0 }, 300, 170 );
  ExpectColour( Rgb{ 0, 200, 0 }, 300, 120 );
  ExpectColour( Rgb{ 0, 200, 0 }, 250, 200 );
  ExpectColour( Rgb{ 0, 50, 0 }, 300, 219 );
}

TEST_F( ScreenStreamGL, ScissorClippingNestsAndEnds )
{
  OverlayRenderer overlay( m_renderer, nullptr );
  ASSERT_TRUE( overlay.Init() );
  const auto fill = [&]( Colour colour )
  { overlay.FlatRectangle( Point( 0, 0 ), Point( 800, 600 ), colour, CLR_ZERO, 0 ); };

  m_renderer->Clear();
  m_renderer->BeginScissorClipping( Point( 100, 100 ), Point( 300, 200 ) );
  fill( Colour( 255, 0, 0, 255 ) );
  // A nested rectangle is limited to the one around it.
  m_renderer->BeginScissorClipping( Point( 250, 150 ), Point( 500, 500 ) );
  fill( Colour( 0, 255, 0, 255 ) );
  // One that does not meet it leaves nothing to draw in.
  m_renderer->BeginScissorClipping( Point( 400, 400 ), Point( 500, 500 ) );
  fill( Colour( 255, 255, 255, 255 ) );
  m_renderer->EndScissorClipping();
  m_renderer->EndScissorClipping();
  glFinish();

  ExpectColour( Red, 100, 100 );
  ExpectColour( Red, 249, 199 );
  ExpectColour( Green, 250, 150 );
  ExpectColour( Green, 299, 199 );
  ExpectColour( Blue, 99, 100 );
  ExpectColour( Blue, 300, 150 );
  ExpectColour( Blue, 250, 200 );
  ExpectColour( Blue, 450, 450 );

  m_renderer->EndScissorClipping();
  fill( Colour( 0, 255, 0, 255 ) );
  glFinish();
  ExpectColour( Green, 700, 500 );
  ASSERT_EQ( static_cast<GLenum>( GL_NO_ERROR ), glGetError() );
}

TEST_F( ScreenStreamGL, WidgetRendererClipsALabelWithoutChangingTheStacking )
{
  SpriteBatch batcher( m_renderer );
  ASSERT_TRUE( batcher.Init() );
  GuiManager gui( m_platform->GetFileSystem(), m_renderer );
  WidgetRenderer widgets( m_platform->GetFileSystem(), &batcher, m_renderer );
  ASSERT_TRUE( widgets.Init() );
  const std::shared_ptr<Font> font = gui.GetFont( "fonts/consola.ttf", 24 );
  ASSERT_TRUE( font );

  const WidgetFactory factory;
  const std::unique_ptr<ButtonControl> behind(
    factory.CreateButton( 60, 90, 340, 80, "", std::shared_ptr<Font>(), Colour( 100, 0, 0, 255 ) ) );
  // Far more text than fits in the label.
  const std::unique_ptr<TextControl> label( factory.CreateTextControl(
    100, 100, 100, 40, "MMMMMMMMMMMMMMMMMMMM", font, CLR_WHITE, FORMAT_LEFT | FORMAT_TOP ) );
  label->ClipText( true );
  const std::unique_ptr<ButtonControl> front(
    factory.CreateButton( 140, 95, 30, 60, "", std::shared_ptr<Font>(), Colour( 0, 100, 0, 255 ) ) );
  gui.Register( behind.get() );
  gui.Register( label.get() );
  gui.Register( front.get() );

  m_renderer->Clear();
  widgets.Render( gui.GetRegisteredWidgets(), gui.GetFocusWidget() );
  glFinish();
  ASSERT_EQ( static_cast<GLenum>( GL_NO_ERROR ), glGetError() );

  // Counts the pixels the white text reaches; nothing else drawn here has green and blue together.
  const auto textPixels = [&]( int left, int top, int right, int bottom )
  {
    int count = 0;
    for ( int y = top; y < bottom; ++y )
    {
      for ( int x = left; x < right; ++x )
      {
        const Rgb pixel = ReadColour( x, y );
        count += pixel[1] > 60 && pixel[2] > 60 ? 1 : 0;
      }
    }
    return count;
  };

  EXPECT_GT( textPixels( 100, 100, 140, 140 ), 0 );
  EXPECT_EQ( 0, textPixels( 200, 91, 399, 169 ) ) << "text right of the label";
  EXPECT_EQ( 0, textPixels( 141, 96, 169, 154 ) ) << "text over the widget in front";
  // Drawing carries on unclipped after the label.
  ExpectColour( Rgb{ 0, 100, 0 }, 155, 150 );
  ExpectColour( Rgb{ 100, 0, 0 }, 300, 130 );
}

TEST_F( ScreenStreamGL, WidgetRendererClipsTheChildrenOfAListBox )
{
  SpriteBatch batcher( m_renderer );
  ASSERT_TRUE( batcher.Init() );
  GuiManager gui( m_platform->GetFileSystem(), m_renderer );
  WidgetRenderer widgets( m_platform->GetFileSystem(), &batcher, m_renderer );
  ASSERT_TRUE( widgets.Init() );

  const WidgetFactory factory;
  const Colour dark( 100, 0, 0, 255 );
  const std::unique_ptr<ListBox> list( factory.CreateListBox( 400, 300, 100, 60, dark, dark ) );
  // The list box owns its children, and this one is far larger than it.
  list->AttachChild(
    factory.CreateButton( 0, 0, 300, 200, "", std::shared_ptr<Font>(), Colour( 0, 100, 0, 255 ) ) );
  gui.Register( list.get() );

  m_renderer->Clear();
  widgets.Render( gui.GetRegisteredWidgets(), gui.GetFocusWidget() );
  glFinish();
  ASSERT_EQ( static_cast<GLenum>( GL_NO_ERROR ), glGetError() );

  ExpectColour( Rgb{ 0, 100, 0 }, 450, 330 );
  ExpectColour( Blue, 500, 330 );
  ExpectColour( Blue, 450, 360 );
}

TEST_F( ScreenStreamGL, WidgetRendererDrawsTheCaretOfTheFocusedEditControlAtItsCursor )
{
  SpriteBatch batcher( m_renderer );
  ASSERT_TRUE( batcher.Init() );
  GuiManager gui( m_platform->GetFileSystem(), m_renderer );
  WidgetRenderer widgets( m_platform->GetFileSystem(), &batcher, m_renderer );
  ASSERT_TRUE( widgets.Init() );
  const std::shared_ptr<Font> font = gui.GetFont( "fonts/consola.ttf", 24 );
  ASSERT_TRUE( font );

  const WidgetFactory factory;
  // Spaces have width but no ink, so only the caret can be white.
  const std::unique_ptr<EditControl> edit(
    factory.CreateEditControl( 100, 100, 200, "    ", font, Colour( 100, 0, 0, 255 ), CLR_WHITE ) );
  gui.Register( edit.get() );

  const int left = 100 + EditControl::PIXEL_MARGIN;
  const int row = 100 + edit->GetSize().y / 2;
  const auto draw = [&]()
  {
    m_renderer->Clear();
    widgets.Render( gui.GetRegisteredWidgets(), gui.GetFocusWidget() );
    glFinish();
  };
  const Rgb white{ 255, 255, 255 };
  const Rgb interior{ 100, 0, 0 };

  draw();
  ExpectColour( interior, left, row );

  gui.SetFocusWidget( edit.get() );
  draw();
  ExpectColour( white, left, row );
  ExpectColour( interior, left + 1, row );

  edit->SelectRange( CPSize( 2 ), CPSize( 2 ) );
  const int afterTwo = left + edit->GetLineData()[0].char_data[1].extent;
  ASSERT_GT( afterTwo, left );
  draw();
  ExpectColour( white, afterTwo, row );
  ExpectColour( interior, left, row );

  // With a selection the caret stays at its moving end, here the left one.
  edit->SelectRange( CPSize( 4 ), CPSize( 2 ) );
  draw();
  ExpectColour( white, afterTwo, row );

  gui.SetFocusWidget( nullptr );
  edit->SelectRange( CPSize( 2 ), CPSize( 2 ) );
  draw();
  ExpectColour( interior, afterTwo, row );

  // The text starts where the caret does, inside the margin.
  edit->SetText( "MMMM" );
  draw();
  const auto textPixels = [&]( int from, int to )
  {
    int count = 0;
    for ( int x = from; x < to; ++x )
    {
      for ( int y = 102; y < 134; ++y )
      {
        count += ReadColour( x, y )[1] > 60 ? 1 : 0;
      }
    }
    return count;
  };
  EXPECT_EQ( 0, textPixels( 102, left ) );
  EXPECT_GT( textPixels( left, left + 30 ), 0 );
  ASSERT_EQ( static_cast<GLenum>( GL_NO_ERROR ), glGetError() );
}

TEST_F( ScreenStreamGL, EverySizeOfAFontKeepsItsOwnGlyphs )
{
  SpriteBatch batcher( m_renderer );
  ASSERT_TRUE( batcher.Init() );
  GuiManager gui( m_platform->GetFileSystem(), m_renderer );
  WidgetRenderer widgets( m_platform->GetFileSystem(), &batcher, m_renderer );
  ASSERT_TRUE( widgets.Init() );

  const WidgetFactory factory;
  const auto label = [&]( int y, unsigned int points )
  {
    return std::unique_ptr<TextControl>( factory.CreateTextControl(
      100, y, 300, 60, "Nebulous", gui.GetFont( "fonts/consola.ttf", points ), CLR_WHITE, FORMAT_LEFT | FORMAT_TOP ) );
  };
  const auto inkIn = [&]( int top )
  {
    std::vector<int> ink;
    for ( int y = top; y < top + 40; ++y )
    {
      for ( int x = 100; x < 280; ++x )
      {
        ink.push_back( ReadColour( x, y )[1] > 128 ? 1 : 0 );
      }
    }
    return ink;
  };
  const auto draw = [&]()
  {
    m_renderer->Clear();
    widgets.Render( gui.GetRegisteredWidgets(), gui.GetFocusWidget() );
    glFinish();
  };

  const auto small = label( 200, 16 );
  gui.Register( small.get() );
  draw();
  const std::vector<int> smallAlone = inkIn( 200 );
  EXPECT_GT( std::count( smallAlone.begin(), smallAlone.end(), 1 ), 60 );

  // At 36 points the glyphs need more than one texture, and they come from the same file as the smaller size.
  const auto large = label( 100, 36 );
  gui.Register( large.get() );
  draw();
  ASSERT_EQ( static_cast<GLenum>( GL_NO_ERROR ), glGetError() );

  const std::vector<int> largeInk = inkIn( 100 );
  EXPECT_GT( std::count( largeInk.begin(), largeInk.end(), 1 ), 300 );
  EXPECT_EQ( smallAlone, inkIn( 200 ) ) << "loading the larger size changed the smaller text";
}

TEST_F( ScreenStreamGL, CentredAndBottomAlignedTextStaysInItsBox )
{
  SpriteBatch batcher( m_renderer );
  ASSERT_TRUE( batcher.Init() );
  GuiManager gui( m_platform->GetFileSystem(), m_renderer );
  WidgetRenderer widgets( m_platform->GetFileSystem(), &batcher, m_renderer );
  ASSERT_TRUE( widgets.Init() );
  const std::shared_ptr<Font> font = gui.GetFont( "fonts/consola.ttf", 24 );
  ASSERT_TRUE( font );

  const WidgetFactory factory;
  const std::unique_ptr<TextControl> bottom( factory.CreateTextControl(
    100, 100, 100, 40, "MM", font, CLR_WHITE, FORMAT_LEFT | FORMAT_BOTTOM ) );
  const std::unique_ptr<TextControl> centred( factory.CreateTextControl(
    300, 100, 100, 100, "MM", font, CLR_WHITE, FORMAT_LEFT | FORMAT_VCENTER ) );
  gui.Register( bottom.get() );
  gui.Register( centred.get() );

  m_renderer->Clear();
  widgets.Render( gui.GetRegisteredWidgets(), gui.GetFocusWidget() );
  glFinish();
  ASSERT_EQ( static_cast<GLenum>( GL_NO_ERROR ), glGetError() );

  // The first and last rows of pixels the text reaches in a column of the screen.
  const auto textRows = [&]( int left, int right )
  {
    std::pair<int, int> rows{ -1, -1 };
    for ( int y = 0; y < 300; ++y )
    {
      for ( int x = left; x < right; ++x )
      {
        if ( ReadColour( x, y )[0] > 60 )
        {
          rows.first = rows.first < 0 ? y : rows.first;
          rows.second = y;
          break;
        }
      }
    }
    return rows;
  };

  const auto atBottom = textRows( 100, 200 );
  EXPECT_GE( atBottom.first, 100 );
  EXPECT_LT( atBottom.second, 140 );
  EXPECT_GT( atBottom.second, 125 ) << "bottom-aligned text reaches the lower part of its box";

  const auto inMiddle = textRows( 300, 400 );
  EXPECT_NEAR( 150, ( inMiddle.first + inMiddle.second ) / 2, 5 );
}

/// A camera that shows 800 by 600 world units around the origin, one to a pixel.
std::shared_ptr<Camera> MakePixelCamera()
{
  auto camera = std::make_shared<Camera>();
  camera->LookAt( Vector4( 0.0f, 0.0f, 500.0f ), Vector4( 0.0f, 0.0f, 0.0f ), Vector4( 0.0f, 1.0f, 0.0f ) );
  camera->SetOrtho( 800.0f, 600.0f, 0.1f, 1000.0f );
  return camera;
}

TEST_F( ScreenStreamGL, DebugUtilDrawsItsLinesThroughTheCamera )
{
  DebugUtil debug( m_renderer );
  debug.Init();
  const auto camera = MakePixelCamera();
  debug.AddLine( Vector4( -100, 0.5f, 0, 1 ), Vector4( 100, 0.5f, 0, 1 ), Vector4( 1, 0, 0, 1 ) );
  debug.AddLine( Vector4( -100, 50.5f, 0, 1 ), Vector4( 100, 50.5f, 0, 1 ), Vector4( 0, 1, 0, 1 ) );

  m_renderer->Clear();
  debug.Draw( camera );
  glFinish();

  ASSERT_EQ( static_cast<GLenum>( GL_NO_ERROR ), glGetError() );
  ExpectColour( Red, 400, 299 );
  ExpectColour( Green, 400, 249 );
  ExpectColour( Blue, 400, 274 );
  ExpectColour( Blue, 550, 299 );

  debug.Reset();
  m_renderer->Clear();
  debug.Draw( camera );
  glFinish();
  ExpectColour( Blue, 400, 299 );
}

TEST_F( ScreenStreamGL, DebugLinesStayInPlaceAwayFromTheOriginPlane )
{
  DebugUtil debug( m_renderer );
  debug.Init();
  // The camera looks straight down z, so depth must not move a line on screen.
  debug.AddLine( Vector4( -100, 0.5f, 200, 1 ), Vector4( 100, 0.5f, -200, 1 ), Vector4( 1, 0, 0, 1 ) );
  debug.AddLine( Vector4( -100, 50.5f, -200, 1 ), Vector4( 100, 50.5f, -200, 1 ), Vector4( 0, 1, 0, 1 ) );

  m_renderer->Clear();
  debug.Draw( MakePixelCamera() );
  glFinish();

  ASSERT_EQ( static_cast<GLenum>( GL_NO_ERROR ), glGetError() );
  ExpectColour( Red, 310, 299 );
  ExpectColour( Red, 490, 299 );
  ExpectColour( Green, 310, 249 );
  ExpectColour( Green, 490, 249 );
  ExpectColour( Blue, 550, 299 );
}

TEST_F( ScreenStreamGL, DebugUtilHoldsAllOfItsLines )
{
  DebugUtil debug( m_renderer );
  debug.Init();
  for ( int i = 0; i < 127; ++i )
  {
    debug.AddLine( Vector4( -100, -100.5f, 0, 1 ), Vector4( 100, -100.5f, 0, 1 ), Vector4( 0, 1, 0, 1 ) );
  }
  debug.AddLine( Vector4( -100, 0.5f, 0, 1 ), Vector4( 100, 0.5f, 0, 1 ), Vector4( 1, 0, 0, 1 ) );

  m_renderer->Clear();
  debug.Draw( MakePixelCamera() );
  glFinish();

  ASSERT_EQ( static_cast<GLenum>( GL_NO_ERROR ), glGetError() );
  ExpectColour( Red, 400, 299 );
  ExpectColour( Green, 400, 400 );
}

TEST_F( ScreenStreamGL, PrimitiveBatchDrawsEveryLineAcrossFlushes )
{
  struct Vertex
  {
    float position[4];
    float colour[4];
  };

  Effect effect;
  effect.Init( m_renderer );
  const auto camera = MakePixelCamera();
  Matrix4 world;
  world.SetIdentity();
  effect.SetMatrices( world, camera->GetViewMatrix(), camera->GetProjectionMatrix() );

  // Room for two lines, so the third forces a flush part way through.
  PrimitiveBatch<Vertex> batch( m_renderer, 0, 4 );
  const auto line = [&]( float y, float red, float green )
  {
    batch.DrawLine( Vertex{ { -100, y, 0, 1 }, { red, green, 0, 1 } },
                    Vertex{ { 100, y, 0, 1 }, { red, green, 0, 1 } } );
  };

  m_renderer->Clear();
  batch.Begin( &effect );
  line( 0.5f, 1, 0 );
  line( 50.5f, 0, 1 );
  line( 100.5f, 1, 0 );
  batch.End();
  glFinish();

  ASSERT_EQ( static_cast<GLenum>( GL_NO_ERROR ), glGetError() );
  ExpectColour( Red, 400, 299 );
  ExpectColour( Green, 400, 249 );
  ExpectColour( Red, 400, 199 );
  ExpectColour( Blue, 400, 274 );
}

TEST_F( ScreenStreamGL, CompiledSceneStreamKeepsTheClearColour )
{
  HardwareShader* vertexShader = m_renderer->CreateShader( "batch_vs.glsl", VERTEX_SHADER );
  HardwareShader* pixelShader = m_renderer->CreateShader( "batch_fs.glsl", PIXEL_SHADER );
  ASSERT_TRUE( vertexShader && vertexShader->IsLoaded() && pixelShader && pixelShader->IsLoaded() );

  Pass pass;
  pass.SetVertexShader( vertexShader );
  pass.SetPixelShader( pixelShader );

  VertexDeceleration declaration( 1 );
  declaration.AddElement( VET_FLOAT4, VES_POSITION, 0 );
  float vertices[12] = {};

  DrawItem item;
  item.pass = &pass;
  item.inputLayout = m_renderer->CreateInputLayout( "SceneLayout", &declaration, vertexShader );
  item.geometry.m_vertexBuffer = m_renderer->CreateBuffer( "SceneBuffer", HBU_STATIC_WRITE_ONLY, sizeof( vertices ),
                                                           HBB_VERTEX, vertices );
  item.geometry.m_vertexDeceleration = &declaration;
  item.geometry.m_vertexCount = 3;
  ASSERT_TRUE( item.IsDrawable() );

  RenderQueue queue;
  queue.Add( item );
  RenderStream stream;
  StreamCompiler compiler;
  compiler.Compile( queue, nullptr, stream );
  m_renderer->ExecuteStream( stream );

  m_renderer->Clear();
  glFinish();
  ASSERT_EQ( static_cast<GLenum>( GL_NO_ERROR ), glGetError() );

  ExpectColour( Blue, 400, 300 );
}

TEST_F( ScreenStreamGL, SpriteBatchDrawsEveryTexture )
{
  SpriteBatch batcher( m_renderer );
  ASSERT_TRUE( batcher.Init() );
  Texture* white = m_renderer->CreateTexture( "white.png" );
  Texture* gradient = m_renderer->CreateTexture( "gradient.png" );
  ASSERT_TRUE( white && gradient );
  const SubTexture whiteSprite( white );
  const SubTexture gradientSprite( gradient );
  m_renderer->Clear();

  batcher.AddQuad( Point( 100, 50 ), Point( 200, 150 ), Colour( 255, 0, 0, 255 ), &whiteSprite );
  batcher.AddQuad( Point( 400, 300 ), Point( 500, 400 ), Colour( 0, 255, 0, 255 ), &whiteSprite );
  batcher.AddQuad( Point( 600, 450 ), Point( 700, 550 ), Colour( 0, 0, 0, 255 ), &gradientSprite );
  batcher.Draw();
  glFinish();
  ASSERT_EQ( static_cast<GLenum>( GL_NO_ERROR ), glGetError() );

  ExpectColour( Red, 150, 100 );
  ExpectColour( Green, 450, 350 );
  ExpectColour( Rgb{ 0, 0, 0 }, 650, 500 );
  ExpectColour( Blue, 300, 225 );
}

TEST_F( ScreenStreamGL, SpriteBatchStacksOverlappingTexturesInCallOrder )
{
  SpriteBatch batcher( m_renderer );
  ASSERT_TRUE( batcher.Init() );
  Texture* white = m_renderer->CreateTexture( "white.png" );
  Texture* gradient = m_renderer->CreateTexture( "gradient.png" );
  ASSERT_TRUE( white && gradient );
  const SubTexture whiteSprite( white );
  const SubTexture gradientSprite( gradient );
  m_renderer->Clear();

  // A black tint makes the gradient draw black. The two stacks use the textures in opposite orders.
  batcher.AddQuad( Point( 100, 100 ), Point( 200, 200 ), Colour( 255, 0, 0, 255 ), &whiteSprite );
  batcher.AddQuad( Point( 100, 100 ), Point( 200, 200 ), Colour( 0, 0, 0, 255 ), &gradientSprite );
  batcher.AddQuad( Point( 300, 100 ), Point( 400, 200 ), Colour( 0, 0, 0, 255 ), &gradientSprite );
  batcher.AddQuad( Point( 300, 100 ), Point( 400, 200 ), Colour( 0, 255, 0, 255 ), &whiteSprite );
  batcher.Draw();
  glFinish();
  ASSERT_EQ( static_cast<GLenum>( GL_NO_ERROR ), glGetError() );

  ExpectColour( Rgb{ 0, 0, 0 }, 150, 150 );
  ExpectColour( Green, 350, 150 );
}

} // namespace
