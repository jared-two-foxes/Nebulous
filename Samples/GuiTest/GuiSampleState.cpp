#include "GuiSampleState.h"
#include "MenuPages.h"

#include <Nebulae/Common/Platform/Platform.h>
#include <Nebulae/Common/Window/Window.h>

#include <Nebulae/Alpha/RenderSystem/RenderSystem.h>
#include <Nebulae/Alpha/Texture/SubTexture.h>

#include <Nebulae/Beta/Font/Font.h>
#include <Nebulae/Beta/Gui/GuiManager.h>
#include <Nebulae/Beta/Gui/UserInterfaceInputListener.h>
#include <Nebulae/Beta/Gui/WidgetRenderer.h>
#include <Nebulae/Beta/SpriteBatch/SpriteBatch.h>
#include <Nebulae/Beta/StateStack/StateStack.h>


using namespace Nebulae;

GuiSampleState::GuiSampleState( const std::string& name ) : State( name ) {}

GuiSampleState::~GuiSampleState() = default;

bool GuiSampleState::SetupGui( StateStack* caller )
{
  m_renderSystem = caller->GetRenderSystem();
  const auto fileSystem = caller->GetPlatform()->GetFileSystem();

  // The manager holds the widgets and passes input to them. The renderer draws them through a sprite batch.
  m_gui = std::make_shared<GuiManager>( fileSystem, m_renderSystem );
  m_batcher = std::make_unique<SpriteBatch>( m_renderSystem );
  if ( !m_batcher->Init() )
  {
    NE_LOG_ERROR( "GuiTest", "Could not initialize the sprite batch" );
    return false;
  }
  m_renderer = std::make_unique<WidgetRenderer>( fileSystem, m_batcher.get(), m_renderSystem );
  if ( !m_renderer->Init() )
  {
    NE_LOG_ERROR( "GuiTest", "Could not initialize the widget renderer" );
    return false;
  }

  // Feed the window's mouse and keyboard input to the manager.
  m_inputListener = std::make_unique<UserInterfaceInputListener>( m_gui );
  caller->AddInputListener( m_inputListener.get() );

  m_renderSystem->SetClearColour( 0.09f, 0.11f, 0.16f, 1.0f );
  return true;
}

void GuiSampleState::SetupPages()
{
  const auto addGraphic = [this]( const char* texture, float top, float bottom )
  {
    m_graphics.push_back(
      std::make_unique<SubTexture>( m_renderSystem->CreateTexture( texture ), 0.0f, top, 1.0f, bottom ) );
    return m_graphics.back().get();
  };

  MenuPages::Style style;
  style.titleFont = m_gui->GetFont( "consolab.ttf", 36 );
  style.font = m_gui->GetFont( "consola.ttf", 24 );
  // Both are parts of one image that runs from white to black.
  style.banner = addGraphic( "gradient.png", 0.5f, 0.75f );
  style.pressed = addGraphic( "gradient.png", 0.25f, 0.6f );

  const auto window = m_renderSystem->GetWindow();
  m_pages = std::make_unique<MenuPages>( *m_gui, window->GetWidth(), window->GetHeight(), style );
}

void GuiSampleState::Enter( StateStack* caller )
{
  if ( !SetupGui( caller ) )
  {
    caller->GetPlatform()->Exit( 1 );
    return;
  }
  SetupPages();
}

void GuiSampleState::Exit( StateStack* caller )
{
  if ( m_inputListener )
  {
    caller->RemoveInputListener( m_inputListener.get() );
    m_inputListener.reset();
  }
  m_pages.reset();
  m_renderer.reset();
  m_batcher.reset();
  m_gui.reset();
  m_graphics.clear();
}

void GuiSampleState::Update( float /*fDeltaTimeStep*/, StateStack* /*pCaller*/ ) {}

void GuiSampleState::Render() const
{
  if ( m_pages )
  {
    m_renderer->Render( m_gui->GetRegisteredWidgets(), m_gui->GetFocusWidget() );
  }
}
