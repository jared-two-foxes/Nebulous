
#include "SpriteAtlasUtils.h"

#include <Nebulae/Alpha/Texture/SubTexture.h>
#include <Nebulae/Alpha/Texture/Texture.h>
#include <Nebulae/Beta/Scene/SceneNode.h>
#include <Nebulae/Beta/Scene/SceneObject.h>
#include <Nebulae/Beta/SpriteAtlas/SpriteAtlas.h>

using namespace Nebulae;


SceneObject* SpriteAtlasUtils::AttachFrameToNode( std::weak_ptr<RenderSystem> renderer, Material* material,
                                                  SceneNode* pNode, SpriteAtlas* pSpriteAtlas,
                                                  const std::string& strFrameName, int iFlags )
{
  if ( renderer.expired() || pNode == nullptr || material == nullptr )
  {
    return nullptr;
  }

  SceneObject* pObj = pNode->CreateObject( material );
  if ( pObj )
  {
    SetSpriteFrame( renderer, material, pObj, pSpriteAtlas, strFrameName, iFlags );
  }

  return pObj;
}


void SpriteAtlasUtils::SetSpriteFrame( std::weak_ptr<RenderSystem> renderer, Material* material, SceneObject* pObj,
                                       SpriteAtlas* pSpriteAtlas, const std::string& strFrameName, int iFlags )
{
  NE_ASSERT( !renderer.expired(), "" );
  NE_ASSERT( material, "" );
  NE_ASSERT( pObj, "" );
  NE_ASSERT( pSpriteAtlas, "" );

  const auto renderDevicePtr = renderer.lock();
  if ( !renderDevicePtr || material == nullptr || pObj == nullptr || pSpriteAtlas == nullptr )
  {
    return;
  }
  //
  // Grab the specific frame that we are attempting to add to the scene.
  //
  SubTexture* subTexture = pSpriteAtlas->FindModuleSubTexture( strFrameName );
  NE_ASSERT( subTexture, "" );
  if ( subTexture == nullptr )
  {
    return;
  }

  SpriteDrawable::UpdateFrame( pObj->GetSpriteFrameState(), *subTexture, iFlags );

  // AddProvider registers on all existing slots. Check whether this object already has the provider.
  bool spriteProviderRegistered = false;
  for ( std::size_t slotIndex = 0; slotIndex < pObj->GetSlotCount() && !spriteProviderRegistered; ++slotIndex )
  {
    for ( const auto& entry : pObj->GetSlot( slotIndex ).providers )
    {
      if ( entry.first == "sprite_frame" )
      {
        spriteProviderRegistered = true;
        break;
      }
    }
  }

  if ( !spriteProviderRegistered )
  {
    SpriteDrawable::Prepare( *renderDevicePtr, *material, *pObj );
  }
}


bool SpriteAtlasUtils::CheckForPixelCollision( SubTexture& subtexture1, int flags1, SubTexture& subtexture2, int flags2,
                                               uint8 alphaValue )
{
  Image image1, image2;
  subtexture1.GetTexture()->ConvertToImage( image1 );
  subtexture2.GetTexture()->ConvertToImage( image2 );

  int32 width = std::min<int32>( subtexture1.GetWidth(), subtexture2.GetWidth() );
  int32 height = std::min<int32>( subtexture1.GetHeight(), subtexture2.GetHeight() );
  std::size_t image1Width = image1.getWidth();
  std::size_t image1Height = image1.getHeight();
  std::size_t image2Width = image2.getWidth();
  std::size_t image2Height = image2.getHeight();
  Vector2 min1 = subtexture1.GetMinCoord();
  Vector2 min2 = subtexture2.GetMinCoord();

  if ( flags1 & SAF_FLIPX )
  {
    image1.flipAroundY();
  }
  if ( flags1 & SAF_FLIPY )
  {
    image1.flipAroundX();
  }

  if ( flags2 & SAF_FLIPX )
  {
    image2.flipAroundY();
  }
  if ( flags2 & SAF_FLIPY )
  {
    image2.flipAroundX();
  }

  min1 *= Vector2( static_cast<float>( image1Width ),
                   static_cast<float>( image1Height ) ); // size_t-to-float, image dimensions fit in float
  min2 *= Vector2( static_cast<float>( image2Width ),
                   static_cast<float>( image2Height ) ); // size_t-to-float, image dimensions fit in float

  for ( int32 x = 0; x <= width; x++ )
  {
    for ( int32 y = 0; y <= height; y++ )
    {
      Vector2 obj1adjusted = min1 + Vector2( static_cast<float>( x ),
                                             static_cast<float>( y ) ); // int-to-float, pixel coordinates fit in float
      Vector2 obj2adjusted = min2 + Vector2( static_cast<float>( x ),
                                             static_cast<float>( y ) ); // int-to-float, pixel coordinates fit in float

      Colour colour1 = image1.getColourAt(
        static_cast<std::size_t>( obj1adjusted.x ),
        static_cast<std::size_t>( obj1adjusted.y ) ); // float-to-size_t, pixel coordinates are non-negative
      Colour colour2 = image2.getColourAt(
        static_cast<std::size_t>( obj2adjusted.x ),
        static_cast<std::size_t>( obj2adjusted.y ) ); // float-to-size_t, pixel coordinates are non-negative

      if ( colour1.a >= alphaValue && colour2.a >= alphaValue )
      {
        return true;
      }
    }
  }

  return false;
}
