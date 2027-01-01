
#include <Nebulae/Common/FileSystem/DiskFileDevice.h>
#include <Nebulae/Common/FileSystem/ZipFileDevice.h>

#include <Nebulae/Alpha/Buffer/HardwareBuffer.h>
#include <Nebulae/Alpha/InputLayout/InputLayout.h>
#include <Nebulae/Alpha/InputLayout/InputLayoutImpl.h>
#include <Nebulae/Alpha/InputLayout/VertexDeceleration.h>
#include <Nebulae/Alpha/RenderStream/RenderStream.h>
#include <Nebulae/Alpha/Texture/TextureImpl.h>

#include <Nebulae/Beta/Gui/Control/ButtonControl.h>
#include <Nebulae/Beta/Gui/Control/EditControl.h>
#include <Nebulae/Beta/Gui/GuiManager.h>
#include <Nebulae/Beta/Gui/Widget.h>
#include <Nebulae/Beta/Gui/WidgetRenderer.h>
#include <Nebulae/Beta/Material/Material.h>

#include <Mock/MockRenderSystem.h>
#include <Mock/MockWidget.h>
#include <Mock/MockWindow.h>

#include "gmock/gmock.h"
#include "gtest/gtest.h"

#include <cstring>

using namespace Nebulae;

using ::testing::NiceMock;

namespace
{
int CountDraws( const RenderStream& stream )
{
  int draws = 0;
  for ( std::size_t offset = 0; offset < stream.Size(); )
  {
    PacketHeader header{};
    std::memcpy( &header, stream.Data() + offset, sizeof( header ) );
    draws += header.type == PT_Draw ? 1 : 0;
    offset += header.size;
  }
  return draws;
}
} // namespace

class WidgetRendererFixture : public ::testing::Test
{
protected:
  std::shared_ptr<FileSystem> fileSystem;
  std::shared_ptr<Window> window;
  std::shared_ptr<NiceMock<MockRenderDevice>> device;
  WidgetRenderer* renderer;

protected:
  virtual void SetUp()
  {
    fileSystem = std::make_shared<FileSystem>();
    fileSystem->Mount( "disk", new DiskFileDevice( "../../tests/Assets" ) );
    window = std::make_shared<MockWindow>();

    device = std::make_shared<NiceMock<MockRenderDevice>>( fileSystem, window );

    device->Initiate();

    renderer = new WidgetRenderer( fileSystem, nullptr, device );
  };

  virtual void TearDown()
  {
    delete renderer;
    renderer = nullptr;
    device.reset();
    device = nullptr;
    fileSystem.reset();
    fileSystem = nullptr;
    window.reset();
    window = nullptr;
  }
};

TEST_F( WidgetRendererFixture, Render_DrawsButtons )
{
  using ::testing::_;

  ::testing::DefaultValue<UniformDefinitionBase>::Set( UniformDefinitionBase() );

  // arrange
  renderer->Init();

  GuiManager mgr( fileSystem, device );
  std::list<Widget*> widgetList;
  widgetList.push_back( new ButtonControl( *mgr.GetWidgetFactory(), 0, 0, 1, 1, "caption", std::shared_ptr<Font>(),
                                           CLR_BLACK, CLR_WHITE ) );

  // The button is drawn as four bevels and an interior, each submitted through a RenderStream.
  int draws = 0;
  ON_CALL( *device, ExecuteStream( _ ) )
    .WillByDefault( [&draws]( const RenderStream& stream ) { draws += CountDraws( stream ); } );
  EXPECT_CALL( *device, Draw( _, _ ) ).Times( 0 );

  // act
  renderer->Render( widgetList, nullptr );

  EXPECT_EQ( 5, draws );
}

TEST_F( WidgetRendererFixture, Render_DrawsACaretOnlyInTheFocusedEditControl )
{
  using ::testing::_;

  ::testing::DefaultValue<UniformDefinitionBase>::Set( UniformDefinitionBase() );
  // Loading a font fills textures and looks up input layouts, which the mock device otherwise cannot create. The
  // layout reports its own copy of the quad declaration, because the renderer frees the one it passes in.
  VertexDeceleration quad( 2 );
  quad.AddElement( VET_FLOAT2, VES_POSITION, 0 );
  ON_CALL( *device, CreateTextureImpl( _ ) )
    .WillByDefault( []( const std::string& name ) { return new TextureImpl( name ); } );
  ON_CALL( *device, CreateInputLayoutImpl( _, _ ) )
    .WillByDefault( [&quad]( const VertexDeceleration*, const HardwareShader* shader )
                    { return new InputLayoutImpl( &quad, shader ); } );
  renderer->Init();

  GuiManager mgr( fileSystem, device );
  const std::shared_ptr<Font> font = mgr.GetFont( "fonts/consola.ttf", 24 );
  ASSERT_TRUE( font );
  // Empty, so that no glyphs are drawn and every draw is a rectangle.
  EditControl edit( *mgr.GetWidgetFactory(), 0, 0, 100, "", font, CLR_BLACK );
  ButtonControl other( *mgr.GetWidgetFactory(), 0, 50, 10, 10, "", std::shared_ptr<Font>(), CLR_BLACK, CLR_WHITE );
  const std::list<Widget*> widgetList{ &edit };

  int draws = 0;
  ON_CALL( *device, ExecuteStream( _ ) )
    .WillByDefault( [&draws]( const RenderStream& stream ) { draws += CountDraws( stream ); } );
  const auto drawsWithFocusOn = [&]( const Widget* focus )
  {
    draws = 0;
    renderer->Render( widgetList, focus );
    return draws;
  };

  const int unfocused = drawsWithFocusOn( nullptr );
  EXPECT_GT( unfocused, 0 );
  EXPECT_EQ( unfocused + 1, drawsWithFocusOn( &edit ) );
  EXPECT_EQ( unfocused, drawsWithFocusOn( &other ) );
  // The caret goes away again, and a disabled control never shows one.
  EXPECT_EQ( unfocused, drawsWithFocusOn( nullptr ) );
  edit.SetDisabled( true );
  EXPECT_EQ( unfocused, drawsWithFocusOn( &edit ) );
}
