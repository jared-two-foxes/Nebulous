
#include "GuiSampleState.h"
#include "GuiInputListener.h"

#include <boost/bind.hpp>

#include <Nebulae/Common/Platform/Platform.h>
#include <Nebulae/Common/Window/Window.h>

#include <Nebulae/Alpha/RenderSystem/RenderSystem.h>
#include <Nebulae/Alpha/Texture/SubTexture.h>

#include <Nebulae/Beta/Camera/Camera.h>
#include <Nebulae/Beta/Font/Font.h>
#include <Nebulae/Beta/Font/FontManager.h>
#include <Nebulae/Beta/Gui/Control/ButtonControl.h>
#include <Nebulae/Beta/Gui/Control/StaticGraphic.h>
#include <Nebulae/Beta/Gui/Control/TextControl.h>
#include <Nebulae/Beta/Gui/GuiManager.h>
#include <Nebulae/Beta/Gui/WidgetFactory.h>
#include <Nebulae/Beta/Gui/WidgetRenderer.h>
#include <Nebulae/Beta/StateStack/StateStack.h>
#include <Nebulae/Beta/SpriteBatch/SpriteBatch.h>


using namespace Nebulae;

void PlayButtonPressed( void* pOwner ) { printf( "%s", "The play button was pressed!\n" ); }

void HighScoreButtonPressed( void* pOwner ) { printf( "%s", "The high score button was pressed!\n" ); }

void OptionsButtonPressed( void* pOwner ) { printf( "%s", "The options button was pressed!\n" ); }

void AboutButtonPressed( void* pOwner ) { printf( "%s", "The about button was pressed!\n" ); }


GuiSampleState::GuiSampleState( const std::string& name )
  : State( name ), m_pCamera( NULL ), m_pGuiManager( NULL ), m_inputListener( NULL ), m_fontMgr( NULL )
{
}

GuiSampleState::~GuiSampleState() {}

void GuiSampleState::SetupInternalSystems( StateStack* caller )
{
  // Grab Application variables to help with setup.
  m_pRenderSystem = caller->GetRenderSystem();

  // Setup camera
  m_pCamera = new Camera();
  Vector4 vCameraEye( 0.0f, 0.0f, 5.0f );
  Vector4 vLookAt( 0.0f, 0.0f, 0.0f );
  Vector4 vUp( 0.0f, 1.0f, 0.0f );
  m_pCamera->LookAt( vCameraEye, vLookAt, vUp );
  m_pCamera->SetOrtho( 640.0f, 960.0f, 0, 1.0f );

  // Setup Gui Subsystems.
  m_fontMgr = new FontManager();
  m_pGuiManager = new GuiManager( caller->GetPlatform()->GetFileSystem(), m_pRenderSystem );
  m_inputListener = new GuiInputListener( *m_pGuiManager );
  m_batcher = std::make_unique<SpriteBatch>( m_pRenderSystem );
  if ( !m_batcher->Init() )
  {
    NE_LOG_ERROR( "GuiTest", "Could not initialize the sprite batch" );
    caller->GetPlatform()->Exit( 1 );
    return;
  }
  m_renderer = new WidgetRenderer( caller->GetPlatform()->GetFileSystem(), m_batcher.get(), m_pRenderSystem );
  if ( !m_renderer->Init() )
  {
    NE_LOG_ERROR( "GuiTest", "Could not initialize the widget renderer" );
    caller->GetPlatform()->Exit( 1 );
  }
}

void GuiSampleState::SetupGuiComponents( StateStack* caller )
{
  // Should be created and passed to the GuiManager on initiation?
  Texture* pPlayTexture = m_pRenderSystem->CreateTexture( "menu_btn_play.png" );
  Texture* pAboutTexture = m_pRenderSystem->CreateTexture( "default.png" );
  Texture* pHighScoreTexture = m_pRenderSystem->CreateTexture( "gradient.png" );
  Texture* pOptionsTexture = m_pRenderSystem->CreateTexture( "white.png" );
  const auto addGraphic = [&]( Texture* texture )
  {
    m_buttonGraphics.push_back( std::make_unique<SubTexture>( texture, 0, 0, 1.0f, 1.0f ) );
    return m_buttonGraphics.back().get();
  };

  SubTexture* pPlaySubTexture = addGraphic( pPlayTexture );
  SubTexture* pAboutSubTexture = addGraphic( pAboutTexture );
  SubTexture* pHighScoreSubTexture = addGraphic( pHighScoreTexture );
  SubTexture* pOptionsSubTexture = addGraphic( pOptionsTexture );

  const std::shared_ptr<Nebulae::WidgetFactory> factory = m_pGuiManager->GetWidgetFactory();

  Widget* pWidget = new Control( *factory, 0, 0, 960, 640 );

  {
    ButtonControl* pButton = factory->CreateButton( 0, 0, 364, 100, "", std::shared_ptr<Font>(), CLR_BLACK );
    pButton->ClickedSignal.connect( boost::bind( &PlayButtonPressed, this ) );
    pButton->SetUnpressedGraphic( *pPlaySubTexture );
    pButton->SetPressedGraphic( *pAboutSubTexture );
    pWidget->AttachChild( pButton );
  }

  {
    ButtonControl* pButton = factory->CreateButton( 0, 100, 364, 100, "", std::shared_ptr<Font>(), CLR_BLACK );
    pButton->ClickedSignal.connect( boost::bind( &AboutButtonPressed, this ) );
    pButton->SetUnpressedGraphic( *pAboutSubTexture );
    pButton->SetPressedGraphic( *pPlaySubTexture );
    pWidget->AttachChild( pButton );
  }

  {
    ButtonControl* pButton = factory->CreateButton( 0, 200, 364, 94, "", std::shared_ptr<Font>(), CLR_BLACK );
    pButton->ClickedSignal.connect( boost::bind( &HighScoreButtonPressed, this ) );
    pButton->SetUnpressedGraphic( *pHighScoreSubTexture );
    pButton->SetPressedGraphic( *pAboutSubTexture );
    pWidget->AttachChild( pButton );
  }

  {
    ButtonControl* pButton = factory->CreateButton( 0, 300, 314, 84, "", std::shared_ptr<Font>(), CLR_BLACK );
    pButton->ClickedSignal.connect( boost::bind( &OptionsButtonPressed, this ) );
    pButton->SetUnpressedGraphic( *pOptionsSubTexture );
    pButton->SetPressedGraphic( *pAboutSubTexture );
    pWidget->AttachChild( pButton );
  }

  m_pGuiManager->Register( pWidget );

  // Buttons with no graphic are drawn as bevelled rectangles. The second one sits in front of a textured button.
  const auto addPlainButton = [&]( int x, int y, int w, int h )
  {
    ButtonControl* pButton =
      factory->CreateButton( x, y, w, h, "", std::shared_ptr<Font>(), Colour( 0, 120, 0, 255 ) );
    m_pGuiManager->Register( pButton );
  };
  addPlainButton( 40, 440, 200, 100 );
  {
    ButtonControl* pButton = factory->CreateButton( 320, 420, 220, 100, "", std::shared_ptr<Font>(), CLR_WHITE );
    pButton->SetUnpressedGraphic( *pHighScoreSubTexture );
    pButton->SetPressedGraphic( *pAboutSubTexture );
    m_pGuiManager->Register( pButton );
  }
  addPlainButton( 420, 450, 180, 110 );


  //
  // Setup text labels.
  //
  std::shared_ptr<Font> regularFont = m_pGuiManager->GetFont( "consola.ttf", 24 );
  std::shared_ptr<Font> boldFont = m_pGuiManager->GetFont( "consolab.ttf", 24 );
  std::shared_ptr<Font> italicFont = m_pGuiManager->GetFont( "consolai.ttf", 24 );

  TextControl* pLabel1 =
    factory->CreateTextControl( 0, 600, 200, 100, "The quick brown fox jumps over the lazy dog!", regularFont, CLR_YELLOW,
                                FORMAT_TOP | FORMAT_LEFT | FORMAT_WORDBREAK );
  TextControl* pLabel2 =
    factory->CreateTextControl( 440, 600, 200, 100, "The quick brown fox jumps over the lazy dog!", boldFont,
                                CLR_BLUE, FORMAT_TOP | FORMAT_RIGHT | FORMAT_WORDBREAK );
  TextControl* pLabel3 =
    factory->CreateTextControl( 220, 700, 200, 100, "The quick brown fox jumps over the lazy dog!", italicFont,
                                CLR_WHITE, FORMAT_BOTTOM | FORMAT_CENTER | FORMAT_WORDBREAK );

  m_pGuiManager->Register( pLabel1 );
  m_pGuiManager->Register( pLabel2 );
  m_pGuiManager->Register( pLabel3 );


  //
  // Attach GuiManager to the main window listener.
  //
  caller->AddInputListener( m_inputListener );
}

void GuiSampleState::Enter( StateStack* caller )
{
  SetupInternalSystems( caller );
  if ( m_renderer )
    SetupGuiComponents( caller );
}

void GuiSampleState::Exit( StateStack* caller )
{
  caller->RemoveInputListener( m_inputListener );
  delete m_renderer;
  m_renderer = nullptr;
  m_batcher.reset();

  if ( m_pGuiManager )
  {
    delete m_pGuiManager;
  }
  m_pGuiManager = NULL;
  m_buttonGraphics.clear();

  if ( m_inputListener )
  {
    delete m_inputListener;
  }
  m_inputListener = NULL;

  if ( m_fontMgr )
  {
    delete m_fontMgr;
  }
  m_fontMgr = NULL;

  if ( m_pCamera )
  {
    delete m_pCamera;
  }
  m_pCamera = NULL;
}

void GuiSampleState::Update( float fDeltaTimeStep, StateStack* pCaller ) {}

void GuiSampleState::Render() const
{
  if ( m_renderer != NULL )
  {
    m_renderer->Render( m_pGuiManager->GetRegisteredWidgets(), m_pGuiManager->GetFocusWidget() );
  }
}