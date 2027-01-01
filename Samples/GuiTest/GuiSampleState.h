#ifndef NEBULAE_GUITEST_GUISAMPLESTATE_H_
#define NEBULAE_GUITEST_GUISAMPLESTATE_H_

#include <Nebulae/Beta/StateStack/State.h>
#include <Nebulae/Common/Common.h>

#include <memory>
#include <vector>

namespace Nebulae
{
class GuiManager;
class MenuPages;
class RenderSystem;
class SpriteBatch;
class SubTexture;
class UserInterfaceInputListener;
class WidgetRenderer;

/** Shows how to use the GUI: set up the manager and renderer, feed the manager input, and build pages of widgets.
 */
class GuiSampleState : public State
{
private:
  std::shared_ptr<RenderSystem> m_renderSystem;
  std::shared_ptr<GuiManager> m_gui;
  std::unique_ptr<UserInterfaceInputListener> m_inputListener;
  std::unique_ptr<SpriteBatch> m_batcher;
  std::unique_ptr<WidgetRenderer> m_renderer;
  std::vector<std::unique_ptr<SubTexture>> m_graphics;
  std::unique_ptr<MenuPages> m_pages;

public:
  /** \name Structors */ ///@{
  GuiSampleState( const std::string& name );
  ~GuiSampleState() override;
  //@}

  /** \name Mutators */ ///@{
  void Enter( StateStack* caller ) override;
  void Exit( StateStack* caller ) override;
  void Update( float fDeltaTimeStep, StateStack* pCaller ) override;
  void Render() const override;
  //@}

private:
  bool SetupGui( StateStack* caller );
  void SetupPages();

}; // GuiSampleState

} // namespace Nebulae

#endif // NEBULAE_GUITEST_GUISAMPLESTATE_H_
