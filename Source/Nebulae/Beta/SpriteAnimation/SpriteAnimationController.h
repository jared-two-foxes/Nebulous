#ifndef NEBULAE_BETA_SPRITEANIMATION_SPRITEANIMATIONCONTROLLER_H_
#define NEBULAE_BETA_SPRITEANIMATION_SPRITEANIMATIONCONTROLLER_H_

#include <Nebulae/Common/Common.h>

#include <Nebulae/Beta/Scene/SpriteDrawable.h>

namespace Nebulae
{

// Forward Decelerations
class Material;
class RenderSystem;
class SceneNode;
class SceneObject;
class SpriteAnimation;
struct SpriteAnimationFrame;

/** SpriteAnimationController.
 */
class SpriteAnimationController
{
public:
  typedef std::shared_ptr<RenderSystem> RenderSystemPtr;

private:
  RenderSystemPtr m_renderDevice; ///< Render device retained for drawable setup in Play().
  SceneNode* m_pNode;             ///< Weak reference to the node that the animation is to be attached to.
  std::shared_ptr<SpriteDrawable::FrameState> m_frameState;
  SceneObject* m_pObject;         ///< Weak reference to the SceneObject being used to display the animation frames.
  const SpriteAnimation* m_pCurrentAnimation; ///< Reference to the currently executing animation.
  int m_iDisplayFlags;                        ///< The current flags being used to display the frames.
  std::size_t m_iCurrentStep;                 ///< Current step in the animation.
  float m_fCurrentElapsed;                    ///< Time which the frame has been visible.
  float m_fSecondsPerFrame;                   ///< Max time to display each frame for.
  std::function<void()>
    m_animationCompleteCallback; ///< Callback function to be invoked when the animation is complete.
  Material* m_material;          ///< Material used for drawable setup in Play().

public:
  /** \name Structors */ ///@{
  SpriteAnimationController( RenderSystemPtr renderDevice, Material* material, SceneNode* pObj );
  virtual ~SpriteAnimationController();
  //@}

  /** \name Accessors */ ///@{
  SpriteAnimationFrame* GetCurrentFrame() const;
  //@}

  /** \name Mutators */ ///@{
  void Update( float fElapsed );
  void Play( const SpriteAnimation* pAnimation, int iDisplayFlags = 0 );
  void Stop();
  void SetCompleteCallback( std::function<void()>& pAnimationCompleteCallback, void* pCallbackContext );
  void SetPlaybackSpeed( float seconds_per_frame );
  //@}

}; // SpriteAnimationController

} // namespace Nebulae

#endif // NEBULAE_BETA_SPRITEANIMATION_SPRITEANIMATIONCONTROLLER_H_