#include "SpriteDrawable.h"

#include <Nebulae/Alpha/InputLayout/VertexDeceleration.h>
#include <Nebulae/Alpha/RenderSystem/RenderSystem.h>
#include <Nebulae/Alpha/Shaders/UniformBinder.h>
#include <Nebulae/Alpha/Texture/SubTexture.h>
#include <Nebulae/Beta/Material/Material.h>
#include <Nebulae/Beta/Scene/Geometry.h>
#include <Nebulae/Beta/Scene/SceneObject.h>

#include <memory>

namespace Nebulae::SpriteDrawable
{
namespace
{
float billboardVertices[] = { 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 1.0f, 1.0f, 0.0f, 1.0f, 1.0f, 0.0f, 1.0f };

// Shared by every sprite. Input layouts keep a pointer to the declaration they were created from and
// dereference it in FindInputLayoutByUsage, so it must outlive every renderer: it is never freed.
VertexDeceleration* BillboardDeclaration()
{
  static VertexDeceleration* const declaration = []
  {
    auto* decl = new VertexDeceleration( 2 );
    decl->AddElement( VET_FLOAT2, VES_POSITION, 0 );
    return decl;
  }();
  return declaration;
}
} // namespace

void Prepare( RenderSystem& renderer, Material& material, SceneObject& object )
{
  if ( material.GetPassCount() > 0 && object.GetSlotCount() > 0 )
  {
    HardwareBuffer* buffer = renderer.FindBufferByName( "billboardVertexBuffer" );
    if ( buffer == nullptr )
    {
      buffer = renderer.CreateBuffer( "billboardVertexBuffer", HBU_STATIC_WRITE_ONLY, sizeof( billboardVertices ),
                                      HBB_VERTEX, billboardVertices );
    }

    auto* vertexDecl = BillboardDeclaration();

    auto geometry = std::make_unique<Geometry>();
    geometry->m_vertexBuffer = buffer;
    geometry->m_vertexDeceleration = vertexDecl;
    geometry->m_vertexCount = 6;
    geometry->m_primitiveTopology = OT_TRIANGLES;

    auto* vertexShader = material.GetPass( 0 )->GetVertexShader();
    auto* inputLayout = renderer.FindInputLayoutByUsage( vertexDecl, vertexShader );
    if ( inputLayout == nullptr )
    {
      inputLayout = renderer.CreateInputLayout( "", vertexDecl, vertexShader );
    }
    object.SetSlotGeometry( 0, std::move( geometry ) );
    object.SetSlotInputLayout( 0, inputLayout );
  }

  const auto* state = &object.GetSpriteFrameState();
  object.AddProvider( "sprite_frame",
                      [state]( UniformBinder& binder )
                      {
                        binder.Set( "size", state->size );
                        binder.Set( "offset", state->offset );
                        binder.Set( "min_uv", state->minUv );
                        binder.Set( "max_uv", state->maxUv );
                        binder.SetTexture( "diffuseTexture", state->diffuseTexture, 0 );
                      } );
}

void UpdateFrame( SpriteFrameState& state, const SubTexture& frame, int flags )
{
  const auto* uv = frame.GetTexCoords();
  const bool flipX = ( flags & SAF_FLIPX ) != 0;
  const bool flipY = ( flags & SAF_FLIPY ) != 0;
  state = { Vector2( static_cast<float>( frame.GetWidth() ), static_cast<float>( frame.GetHeight() ) ),
            Vector2( 0.0f, 0.0f ),
            Vector2( uv[flipX ? 2 : 0], uv[flipY ? 3 : 1] ),
            Vector2( uv[flipX ? 0 : 2], uv[flipY ? 1 : 3] ),
            frame.GetTexture() };
}
} // namespace Nebulae::SpriteDrawable
