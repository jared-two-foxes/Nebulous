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
struct FrameState : ProviderState
{
  Vector2 size;
  Vector2 offset;
  Vector2 minUv;
  Vector2 maxUv;
  const Texture* diffuseTexture = nullptr;
};

namespace
{
struct FrameProvider
{
  std::shared_ptr<FrameState> state;

  void operator()( UniformBinder& binder ) const
  {
    binder.Set( "size", state->size );
    binder.Set( "offset", state->offset );
    binder.Set( "min_uv", state->minUv );
    binder.Set( "max_uv", state->maxUv );
    binder.SetTexture( "diffuseTexture", state->diffuseTexture, 0 );
  }
};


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

std::shared_ptr<FrameState> Prepare( RenderSystem& renderer, Material& material, SceneObject& object )
{
  std::size_t index = 0;
  while ( index < object.GetSlotCount() && object.GetSlot( index ).material != &material )
  {
    ++index;
  }
  if ( index == object.GetSlotCount() )
  {
    index = object.AddSlot( &material );
  }

  // The callback may be wrapped. Its weak handle survives decoration without owning the frame.
  for ( const auto& entry : object.GetSlot( index ).providers )
  {
    if ( entry.first == "sprite_frame" )
    {
      if ( auto state = std::dynamic_pointer_cast<FrameState>( entry.updateHandle.lock() ) )
      {
        return state;
      }
    }
  }

  if ( material.GetPassCount() > 0 )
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
    object.SetSlotGeometry( index, std::move( geometry ) );
    object.SetSlotInputLayout( index, inputLayout );
  }

  auto state = std::make_shared<FrameState>();
  object.SetSlotProvider( index, "sprite_frame", FrameProvider{ state }, state );
  return state;
}

bool UpdateFrame( FrameState& state, const SubTexture& frame, int flags )
{
  const bool firstValidFrame = state.diffuseTexture == nullptr;
  const auto* uv = frame.GetTexCoords();
  const bool flipX = ( flags & SAF_FLIPX ) != 0;
  const bool flipY = ( flags & SAF_FLIPY ) != 0;
  state.size = Vector2( static_cast<float>( frame.GetWidth() ), static_cast<float>( frame.GetHeight() ) );
  state.offset = Vector2( 0.0f, 0.0f );
  state.minUv = Vector2( uv[flipX ? 2 : 0], uv[flipY ? 3 : 1] );
  state.maxUv = Vector2( uv[flipX ? 0 : 2], uv[flipY ? 1 : 3] );
  state.diffuseTexture = frame.GetTexture();
  return firstValidFrame;
}
} // namespace Nebulae::SpriteDrawable
