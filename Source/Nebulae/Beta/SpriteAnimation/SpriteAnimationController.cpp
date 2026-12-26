
#include "SpriteAnimationController.h"

#include <Nebulae/Beta/Scene/SceneNode.h>
#include <Nebulae/Beta/Scene/SceneObject.h>
#include <Nebulae/Beta/Scene/SpriteDrawable.h>
#include <Nebulae/Beta/SpriteAnimation/SpriteAnimation.h>
#include <Nebulae/Beta/SpriteAtlas/SpriteAtlas.h>

using namespace Nebulae;

namespace
{
const SubTexture* ResolveFrame( const SpriteAnimationFrame* frame )
{
  return frame && frame->pSpriteAtlas ? frame->pSpriteAtlas->FindModuleSubTexture( frame->strFrameName ) : nullptr;
}
} // namespace

SpriteAnimationController::SpriteAnimationController( RenderSystemPtr renderDevice, Material* material,
                                                      SceneNode* pNode )
  : m_renderDevice( renderDevice ),
    m_pNode( pNode ),
    m_pObject( nullptr ),
    m_pCurrentAnimation( nullptr ),
    m_iDisplayFlags( 0 ),
    m_iCurrentStep( 0 ),
    m_fCurrentElapsed( 0 ),
    m_fSecondsPerFrame( 1.0f / 24 ),
    m_animationCompleteCallback(),
    m_material( material )
{
}

SpriteAnimationController::~SpriteAnimationController() {}

SpriteAnimationFrame* SpriteAnimationController::GetCurrentFrame() const
{
  return m_pCurrentAnimation && m_iCurrentStep < m_pCurrentAnimation->GetFrameCount()
           ? m_pCurrentAnimation->GetFrame( m_iCurrentStep )
           : nullptr;
}

void SpriteAnimationController::Update( float elapsed )
{
  if ( !m_pObject || !m_pCurrentAnimation )
  {
    return;
  }

  m_fCurrentElapsed += elapsed;
  if ( m_fCurrentElapsed > m_fSecondsPerFrame )
  {
    m_fCurrentElapsed -= m_fSecondsPerFrame;
    if ( ++m_iCurrentStep >= m_pCurrentAnimation->GetFrameCount() )
    {
      m_iCurrentStep = 0;
      if ( m_animationCompleteCallback )
      {
        m_animationCompleteCallback();
      }
    }

    // A completion callback can stop playback or replace the current animation.
    if ( m_pObject )
    {
      if ( const auto* frame = ResolveFrame( GetCurrentFrame() ) )
      {
        auto& state = m_pObject->GetSpriteFrameState();
        const bool firstValidFrame = state.diffuseTexture == nullptr;
        SpriteDrawable::UpdateFrame( state, *frame, m_iDisplayFlags );
        if ( firstValidFrame )
        {
          m_pObject->SetVisible( true );
        }
      }
    }
  }
}

void SpriteAnimationController::Stop()
{
  // Preserve the existing cleanup for a drawable this controller attached.
  if ( m_pObject )
  {
    m_pNode->Clear();
    m_pObject = nullptr;
  }

  m_pCurrentAnimation = nullptr;
  m_fCurrentElapsed = 0.0f;
  m_iCurrentStep = 0;
  m_iDisplayFlags = 0;
}

void SpriteAnimationController::Play( const SpriteAnimation* pAnimation, int iDisplayFlags )
{
  NE_ASSERT( pAnimation, "Attempting to play a NULL animation." );

  if ( !pAnimation || pAnimation == m_pCurrentAnimation || pAnimation->GetFrameCount() == 0 ||
       !m_renderDevice || !m_material || !m_pNode )
  {
    return;
  }

  if ( m_pCurrentAnimation != nullptr )
  {
    Stop();
  }

  m_pCurrentAnimation = pAnimation;
  m_iDisplayFlags = iDisplayFlags;

  m_pObject = m_pNode->CreateObject( m_material );
  if ( const auto* frame = ResolveFrame( GetCurrentFrame() ) )
  {
    SpriteDrawable::UpdateFrame( m_pObject->GetSpriteFrameState(), *frame, m_iDisplayFlags );
  }
  else
  {
    // Keep an unresolved first frame out of the stream until a later frame resolves.
    m_pObject->SetVisible( false );
  }
  SpriteDrawable::Prepare( *m_renderDevice, *m_material, *m_pObject );
}

void SpriteAnimationController::SetCompleteCallback( std::function<void()>& animationCompleteCallback,
                                                     void* callbackContext )
{
  m_animationCompleteCallback = animationCompleteCallback;
}

void SpriteAnimationController::SetPlaybackSpeed( float seconds_per_frame )
{
  // I dont really like this concept.
  m_fSecondsPerFrame = seconds_per_frame;
}
