#include "Mesh.h"

#include <Nebulae/Alpha/Alpha.h>
#include <Nebulae/Alpha/Buffer/HardwareBuffer.h>
#include <Nebulae/Alpha/InputLayout/InputLayout.h>
#include <Nebulae/Alpha/RenderSystem/RenderSystem.h>

#include <Nebulae/Beta/Material/Material.h>
#include <Nebulae/Beta/Material/Pass.h>
#include <Nebulae/Beta/RenderQueue/SortKey.h>

#include <algorithm>

using namespace Nebulae;


Mesh::Mesh( std::shared_ptr<RenderSystem> renderSystem )
  : m_renderSystem( std::move( renderSystem ) ), m_vertexDecl( std::make_unique<VertexDeceleration>( 3 ) )
{
  m_vertexDecl->AddElement( VET_FLOAT3, VES_POSITION, 0 );
  m_vertexDecl->AddElement( VET_FLOAT3, VES_NORMAL, 0 );
  m_vertexDecl->AddElement( VET_FLOAT2, VES_TEXTURE_COORDINATES, 0 );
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
  if ( vertices.empty() || vertices.size() > MaxVertexCount )
  {
    NE_LOG_WARN( "Mesh", "A submesh needs 1 to %d vertices", static_cast<int>( MaxVertexCount ) );
    return std::nullopt;
  }
  if ( indices.empty() || indices.size() % 3 != 0 )
  {
    NE_LOG_WARN( "Mesh", "A submesh needs whole triangles" );
    return std::nullopt;
  }
  if ( std::ranges::any_of( indices, [&]( uint16 index ) { return index >= vertices.size(); } ) )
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
    InputLayout* layout = m_renderSystem->FindInputLayoutByUsage( m_vertexDecl.get(), shader );
    if ( !layout )
    {
      layout = m_renderSystem->CreateInputLayout( "", m_vertexDecl.get(), shader );
    }
    if ( !layout )
    {
      NE_LOG_WARN( "Mesh", "Could not create a submesh input layout" );
      return std::nullopt;
    }
    subMesh.inputLayouts.push_back( layout );
  }

  Geometry& geometry = subMesh.geometry;
  geometry.m_vertexDeceleration = m_vertexDecl.get();
  geometry.m_vertexCount = static_cast<uint32>( vertices.size() );
  geometry.m_indexCount = static_cast<uint32>( indices.size() );
  geometry.m_primitiveTopology = OT_TRIANGLES;
  // Static buffers are only read from the pointer given here, despite it being non-const.
  geometry.m_vertexBuffer = m_renderSystem->CreateBuffer( "", HBU_STATIC_WRITE_ONLY, vertices.size_bytes(), HBB_VERTEX,
                                                          const_cast<MeshVertex*>( vertices.data() ) );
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

void Mesh::EmitDrawItems( RenderQueue& items, const Matrix4& world, int layer ) const
{
  for ( const SubMesh& subMesh : m_subMeshes )
  {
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
      items.Add( std::move( item ) );
    }
  }
}
