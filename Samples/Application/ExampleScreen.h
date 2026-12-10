#ifndef NEBULAE_APPLICATION_EXAMPLESCREEN_H_
#define NEBULAE_APPLICATION_EXAMPLESCREEN_H_

#include <Nebulae/Beta/StateStack/State.h>
#include <Nebulae/Common/Common.h>

namespace Nebulae
{

class Camera;
class RenderSystem;
class Material;


class ExampleScreen : public State, public InputListener
{
public:
  typedef std::shared_ptr<RenderSystem> RenderSystemPtr;
  typedef std::shared_ptr<Camera> CameraPtr;

private:
  RenderSystemPtr m_renderSystem; ///< The rendering system.
  CameraPtr m_camera;             ///< The camera for scene.
  Real m_rotation;
  Platform* m_platform = nullptr;

public:
  /** \name Structors */ ///@{
  ExampleScreen( const std::string& name, RenderSystemPtr renderSystem );
  virtual ~ExampleScreen();
  //@}

  /** \name Mutators */ ///@{
  virtual void Enter( StateStack* caller );
  virtual void Exit( StateStack* caller );
  virtual void Update( float fDeltaTimeStep, StateStack* pCaller );
  virtual void Render() const;
  void KeyPressed( KeyCode key, uint32, Flags<ModKey> ) override;
  //@}

  /** \name Accessors */ ///@{
  const RenderSystemPtr GetRenderSystem() const { return m_renderSystem; }
  const CameraPtr GetCamera() const { return m_camera; }
  //@}

protected:
  void DrawCube( Matrix4& model, Matrix4& view, Matrix4& projection, Vector4& diffuseColour ) const;

}; // ExampleScreen


} // namespace Nebulae

#endif // NEBULAE_APPLICATION_EXAMPLESCREEN_H_
