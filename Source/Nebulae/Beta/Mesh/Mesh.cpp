#include "Mesh.h"

#include <Nebulae/Alpha/Alpha.h>
#include <Nebulae/Alpha/Buffer/HardwareBuffer.h>
#include <Nebulae/Alpha/InputLayout/InputLayout.h>
#include <Nebulae/Alpha/RenderSystem/RenderSystem.h>

#include <Nebulae/Beta/Material/Material.h>
#include <Nebulae/Beta/Material/Pass.h>
#include <Nebulae/Beta/RenderQueue/SortKey.h>

#include <algorithm>
#include <cmath>

using namespace Nebulae;

namespace
{

/// The layout in the vertex buffer of a skinned submesh.  Joint indices are floats, which GLSL 1.20 attributes are.
struct SkinnedVertex
{
  MeshVertex vertex;
  float joints[4];
  float weights[4];
};
static_assert( sizeof( SkinnedVertex ) == 16 * sizeof( float ) );

} // namespace


Mesh::Mesh( std::shared_ptr<RenderSystem> renderSystem )
  : m_renderSystem( std::move( renderSystem ) ), m_vertexDecl( std::make_unique<VertexDeceleration>( 3 ) ),
    m_skinnedVertexDecl( std::make_unique<VertexDeceleration>( 5 ) )
{
  m_vertexDecl->AddElement( VET_FLOAT3, VES_POSITION, 0 );
  m_vertexDecl->AddElement( VET_FLOAT3, VES_NORMAL, 0 );
  m_vertexDecl->AddElement( VET_FLOAT2, VES_TEXTURE_COORDINATES, 0 );

  m_skinnedVertexDecl->AddElement( VET_FLOAT3, VES_POSITION, 0 );
  m_skinnedVertexDecl->AddElement( VET_FLOAT3, VES_NORMAL, 0 );
  m_skinnedVertexDecl->AddElement( VET_FLOAT2, VES_TEXTURE_COORDINATES, 0 );
  m_skinnedVertexDecl->AddElement( VET_FLOAT4, VES_BLEND_INDICES, 0 );
  m_skinnedVertexDecl->AddElement( VET_FLOAT4, VES_BLEND_WEIGHTS, 0 );
}

Mesh::~Mesh()
{
  for ( const SubMesh& subMesh : m_subMeshes )
  {
    m_renderSystem->DestroyBuffer( subMesh.geometry.m_vertexBuffer );
    m_renderSystem->DestroyBuffer( subMesh.geometry.m_indexBuffer );
  }
}

std::optional<std::size_t> Mesh::AddSubMesh( std::span<const MeshVertex> vertices, std::span<const uint16> indices,
                                             std::shared_ptr<const Material> material, ParameterSnapshot parameters )
{
  return Add( *m_vertexDecl, vertices.data(), vertices.size(), sizeof( MeshVertex ), indices, std::move( material ),
              std::move( parameters ) );
}

std::optional<std::size_t> Mesh::AddSkinnedSubMesh( std::span<const MeshVertex> vertices,
                                                    std::span<const MeshSkinWeights> skin,
                                                    std::span<const uint16> indices,
                                                    std::shared_ptr<const Material> material,
                                                    ParameterSnapshot parameters )
{
  if ( skin.size() != vertices.size() )
  {
    NE_LOG_WARN( "Mesh", "A skinned submesh needs weights for every vertex" );
    return std::nullopt;
  }

  std::vector<SkinnedVertex> skinned( vertices.size() );
  std::size_t jointCount = 0;
  for ( std::size_t i = 0; i < vertices.size(); ++i )
  {
    float total = 0.0f;
    for ( const float weight : skin[i].weights )
    {
      // Written so that a weight that is not a number is refused.
      if ( !( weight >= 0.0f ) || !std::isfinite( weight ) )
      {
        NE_LOG_WARN( "Mesh", "A vertex weight is negative or not finite" );
        return std::nullopt;
      }
      total += weight;
    }
    if ( !( total > 0.0f ) || !std::isfinite( total ) )
    {
      NE_LOG_WARN( "Mesh", "A vertex has no usable weight" );
      return std::nullopt;
    }

    skinned[i].vertex = vertices[i];
    for ( int c = 0; c < 4; ++c )
    {
      const float weight = skin[i].weights[c] / total;
      // A joint with no weight is not used, and is kept inside the shader's array.
      const std::size_t joint = weight > 0.0f ? skin[i].joints[c] : 0;
      if ( joint >= MaxSkinningJoints )
      {
        NE_LOG_WARN( "Mesh", "A vertex uses a joint past the most that can be skinned" );
        return std::nullopt;
      }
      jointCount = ( std::max )( jointCount, joint + 1 );
      skinned[i].joints[c] = static_cast<float>( joint );
      skinned[i].weights[c] = weight;
    }
  }

  const auto added = Add( *m_skinnedVertexDecl, skinned.data(), skinned.size(), sizeof( SkinnedVertex ), indices,
                          std::move( material ), std::move( parameters ) );
  if ( added )
  {
    m_subMeshes[*added].jointCount = jointCount;
  }
  return added;
}

std::optional<std::size_t> Mesh::Add( const VertexDeceleration& declaration, const void* vertexData,
                                      std::size_t vertexCount, std::size_t vertexSize, std::span<const uint16> indices,
                                      std::shared_ptr<const Material> material, ParameterSnapshot parameters )
{
  if ( vertexCount == 0 || vertexCount > MaxVertexCount )
  {
    NE_LOG_WARN( "Mesh", "A submesh needs 1 to %d vertices", static_cast<int>( MaxVertexCount ) );
    return std::nullopt;
  }
  if ( indices.empty() || indices.size() % 3 != 0 )
  {
    NE_LOG_WARN( "Mesh", "A submesh needs whole triangles" );
    return std::nullopt;
  }
  if ( std::ranges::any_of( indices, [&]( uint16 index ) { return index >= vertexCount; } ) )
  {
    NE_LOG_WARN( "Mesh", "A submesh index is out of range" );
    return std::nullopt;
  }
  if ( !material || material->GetPassCount() == 0 )
  {
    NE_LOG_WARN( "Mesh", "A submesh needs a material with a pass" );
    return std::nullopt;
  }

  SubMesh subMesh;
  for ( std::size_t i = 0; i < material->GetPassCount(); ++i )
  {
    HardwareShader* shader = material->GetPass( i )->GetVertexShader();
    if ( !shader )
    {
      NE_LOG_WARN( "Mesh", "A submesh material pass needs a vertex shader" );
      return std::nullopt;
    }
    // The render system takes a declaration that it does not change.
    auto* elements = const_cast<VertexDeceleration*>( &declaration );
    InputLayout* layout = m_renderSystem->FindInputLayoutByUsage( elements, shader );
    if ( !layout )
    {
      layout = m_renderSystem->CreateInputLayout( "", elements, shader );
    }
    if ( !layout )
    {
      NE_LOG_WARN( "Mesh", "Could not create a submesh input layout" );
      return std::nullopt;
    }
    subMesh.inputLayouts.push_back( layout );
  }

  Geometry& geometry = subMesh.geometry;
  geometry.m_vertexDeceleration = const_cast<VertexDeceleration*>( &declaration );
  geometry.m_vertexCount = static_cast<uint32>( vertexCount );
  geometry.m_indexCount = static_cast<uint32>( indices.size() );
  geometry.m_primitiveTopology = OT_TRIANGLES;
  // Static buffers are only read from the pointer given here, despite it being non-const.
  geometry.m_vertexBuffer = m_renderSystem->CreateBuffer( "", HBU_STATIC_WRITE_ONLY, vertexCount * vertexSize,
                                                          HBB_VERTEX, const_cast<void*>( vertexData ) );
  geometry.m_indexBuffer = m_renderSystem->CreateBuffer( "", HBU_STATIC_WRITE_ONLY, indices.size_bytes(), HBB_INDEX,
                                                         const_cast<uint16*>( indices.data() ) );
  if ( !geometry.m_vertexBuffer || !geometry.m_vertexBuffer->IsLoaded() || !geometry.m_indexBuffer ||
       !geometry.m_indexBuffer->IsLoaded() )
  {
    NE_LOG_WARN( "Mesh", "Could not create the submesh buffers" );
    m_renderSystem->DestroyBuffer( geometry.m_vertexBuffer );
    m_renderSystem->DestroyBuffer( geometry.m_indexBuffer );
    return std::nullopt;
  }

  subMesh.material = std::move( material );
  subMesh.parameters = std::move( parameters );
  m_subMeshes.push_back( std::move( subMesh ) );
  return m_subMeshes.size() - 1;
}

std::size_t Mesh::GetSubMeshCount() const { return m_subMeshes.size(); }

void Mesh::EmitDrawItems( RenderQueue& items, const Matrix4& world, int layer, const JointPalette& palette ) const
{
  for ( const SubMesh& subMesh : m_subMeshes )
  {
    if ( subMesh.jointCount > 0 && ( !palette || palette->size() < subMesh.jointCount ) )
    {
      continue;
    }
    // A pass added to the material after the submesh has no input layout, so it is not drawn.
    const std::size_t passCount = ( std::min )( subMesh.inputLayouts.size(), subMesh.material->GetPassCount() );
    for ( std::size_t i = 0; i < passCount; ++i )
    {
      DrawItem item;
      item.pass = subMesh.material->GetPass( i );
      item.sortKey = MakeSortKey( item.pass, layer );
      item.submissionOrder = static_cast<int>( items.Size() );
      item.geometry = subMesh.geometry;
      item.inputLayout = subMesh.inputLayouts[i];
      item.world = world;
      item.parameters = subMesh.parameters;
      if ( subMesh.jointCount > 0 )
      {
        item.jointPalette = palette;
      }
      items.Add( std::move( item ) );
    }
  }
}
