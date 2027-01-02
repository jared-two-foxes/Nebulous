
#include "PrefabFactory.h"

#include <Nebulae/Alpha/InputLayout/VertexDeceleration.h>
#include <Nebulae/Alpha/RenderSystem/RenderSystem.h>
#include <Nebulae/Common/Window/Window.h>

#include <Nebulae/Beta/Scene/Geometry.h>

#include <cmath>

using namespace Nebulae;


///
/// PlaneLoader
///

PlaneLoader::PlaneLoader( RenderSystem& renderDevice ) : m_renderDevice( renderDevice ) {}

PlaneLoader::~PlaneLoader() {}

Geometry* PlaneLoader::Create( float width, float depth, int rows, int columns )
{
  int32 vertexCount = rows * columns;
  int32 indexCount = ( rows * 2 ) * ( columns - 1 );
  Real dx = width / ( columns - 1 );
  Real dz = depth / ( rows - 1 );

  VertexDeceleration* vertexDeceleration = new VertexDeceleration( 2 );
  vertexDeceleration->AddElement( VET_FLOAT3, VES_POSITION, 0 );
  vertexDeceleration->AddElement( VET_FLOAT3, VES_NORMAL, 0 );
  // vertexDeceleration->AddElement( VET_FLOAT2, VES_TEXTURE_COORDINATES, 0 );

  std::size_t vertexSize = vertexDeceleration->GetVertexSize();

  HardwareBuffer* vbuf =
    m_renderDevice.CreateBuffer( "", HBU_STATIC, vertexCount * vertexSize, HardwareBufferBinding::HBB_VERTEX, nullptr );

  HardwareBuffer* ibuf = m_renderDevice.CreateBuffer( "", HBU_STATIC, indexCount * sizeof( uint16 ),
                                                      HardwareBufferBinding::HBB_INDEX, nullptr );

  UpdateIndexBuffer( ibuf, rows, columns );
  UpdateVertexBuffer( vbuf, rows, columns, dx, dz );

  Geometry* geometry = new Geometry();
  geometry->m_vertexBuffer = vbuf;
  geometry->m_vertexDeceleration = vertexDeceleration;
  geometry->m_vertexCount = vertexCount;
  geometry->m_indexBuffer = ibuf;
  geometry->m_indexCount = indexCount;
  geometry->m_primitiveTopology = OT_TRIANGLE_STRIP;

  return geometry;
}

void PlaneLoader::UpdateVertexBuffer( HardwareBuffer* vb, int numRows, int numColumns, float dx, float dz )
{
  NE_ASSERT( vb != nullptr, "UpdateVertexBuffer recieved a null buffer parameter" );

  // Create the vertex scratch.
  int32 vertexCount = numRows * numColumns;
  Real* vertexScratch = new Real[vertexCount * 6]; // 6 elements; 3-pos, 3-norm

  int32 idx = 0;

  for ( int32 i = 0; i < numRows; ++i )
  {
    Real z = -0.5f * ( numColumns - 1 ) * dz + i * dz;

    for ( int32 j = 0; j < numColumns; ++j )
    {
      Real x = -0.5f * ( numColumns - 1 ) * dx + j * dx;

      // Calculate position.
      vertexScratch[idx++] = x;
      vertexScratch[idx++] = 0;
      vertexScratch[idx++] = z;

      // Calculate normal
      vertexScratch[idx++] = 0;
      vertexScratch[idx++] = 1.0f;
      vertexScratch[idx++] = 0;
    }
  }

  vb->WriteData( 0, vertexCount * 6 * sizeof( Real ), vertexScratch );

  delete[] vertexScratch;
}

void PlaneLoader::UpdateIndexBuffer( HardwareBuffer* ib, int rows, int columns )
{
  NE_ASSERT( ib != nullptr, "UpdateVertexBuffer recieved a null buffer parameter" );

  // Create the index scratch
  int32 indexCount = ( rows * 2 ) * ( columns - 1 );
  uint16* indexScratch = new uint16[indexCount];

  int idx = 0;
  for ( int32 i = 0; i < ( rows - 1 ); ++i )
  {
    for ( int32 j = 0; j < columns; ++j )
    {
      indexScratch[idx++] = i * columns + j;
      indexScratch[idx++] = i * columns + j + columns;
    }
  }

  ib->WriteData( 0, indexCount * sizeof( uint16 ), indexScratch );

  delete[] indexScratch;
}


///
/// CubeLoader
///

CubeLoader::CubeLoader( RenderSystem& renderDevice ) : m_renderDevice( renderDevice ) {}

CubeLoader::~CubeLoader() {}

Geometry* CubeLoader::Create( float width, float height, float depth, int rows, int columns, int slices )
{
  const int NUM_VERTICES = 4 * 6; // 4 vertices per side * 6 sides
  const int NUM_ENTRIES_PER_VERTEX = 6;
  const int NUM_VERTEX_ENTRIES = NUM_VERTICES * NUM_ENTRIES_PER_VERTEX;
  const int NUM_INDICES = 3 * 2 * 6; // 3 indices per face * 2 faces per side * 6 sides

  const Real CUBE_SIZE = 2.0f;
  const Real CUBE_HALF_SIZE = CUBE_SIZE / 2.0f;

  const Real dx = width / ( rows - 1 );
  const Real dy = height / ( columns - 1 );
  const Real dz = depth / ( slices - 1 );

  Geometry* geometry = new Geometry();

  geometry->m_vertexDeceleration = new VertexDeceleration( 2 );
  geometry->m_vertexDeceleration->AddElement( VET_FLOAT3, VES_POSITION, 0 );
  geometry->m_vertexDeceleration->AddElement( VET_FLOAT3, VES_NORMAL, 0 );
  geometry->m_vertexDeceleration->AddElement( VET_FLOAT2, VES_TEXTURE_COORDINATES, 0 );

  geometry->m_vertexBuffer = m_renderDevice.CreateBuffer( "", HBU_STATIC, NUM_VERTEX_ENTRIES * sizeof( Real ),
                                                          HardwareBufferBinding::HBB_VERTEX, nullptr );
  geometry->m_indexBuffer = m_renderDevice.CreateBuffer( "", HBU_STATIC, NUM_INDICES * sizeof( uint16 ),
                                                         HardwareBufferBinding::HBB_INDEX, nullptr );

  UpdateVertexBuffer( geometry->m_vertexBuffer, rows, columns, slices, dx, dy, dz );
  UpdateIndexBuffer( geometry->m_indexBuffer, rows, columns, slices );

  geometry->m_vertexCount = NUM_VERTICES;
  // geometry->m_iVertexSize  = NUM_ENTRIES_PER_VERTEX*sizeof(float);
  geometry->m_indexCount = NUM_INDICES;
  geometry->m_primitiveTopology = OT_TRIANGLES;

  return geometry;
}

void CubeLoader::UpdateVertexBuffer( HardwareBuffer* vb, int /*rows*/, int /*columns*/, int /*slices*/, float /*dx*/,
                                     float /*dy*/, float /*dz*/ )
{
  const int NUM_VERTICES = 4 * 6; // 4 vertices per side * 6 sides
  const int NUM_ENTRIES_PER_VERTEX = 6;
  const int NUM_VERTEX_ENTRIES = NUM_VERTICES * NUM_ENTRIES_PER_VERTEX;

  Real vertexScratch[NUM_VERTEX_ENTRIES] = {
    // up side
    -1.0f,
    1.0f,
    -1.0f,
    0,
    1,
    0,
    1.0f,
    1.0f,
    -1.0f,
    0,
    1,
    0,
    1.0f,
    1.0f,
    1.0f,
    0,
    1,
    0,
    -1.0f,
    1.0f,
    1.0f,
    0,
    1,
    0,

    // down side
    -1.0f,
    -1.0f,
    -1.0f,
    0,
    -1,
    0,
    1.0f,
    -1.0f,
    -1.0f,
    0,
    -1,
    0,
    1.0f,
    -1.0f,
    1.0f,
    0,
    -1,
    0,
    -1.0f,
    -1.0f,
    1.0f,
    0,
    -1,
    0,

    // left side
    -1.0f,
    -1.0f,
    1.0f,
    -1,
    0,
    0,
    -1.0f,
    -1.0f,
    -1.0f,
    -1,
    0,
    0,
    -1.0f,
    1.0f,
    -1.0f,
    -1,
    0,
    0,
    -1.0f,
    1.0f,
    1.0f,
    -1,
    0,
    0,

    // right side
    1.0f,
    -1.0f,
    1.0f,
    1,
    0,
    0,
    1.0f,
    -1.0f,
    -1.0f,
    1,
    0,
    0,
    1.0f,
    1.0f,
    -1.0f,
    1,
    0,
    0,
    1.0f,
    1.0f,
    1.0f,
    1,
    0,
    0,

    // back side
    -1.0f,
    -1.0f,
    -1.0f,
    0,
    0,
    -1,
    1.0f,
    -1.0f,
    -1.0f,
    0,
    0,
    -1,
    1.0f,
    1.0f,
    -1.0f,
    0,
    0,
    -1,
    -1.0f,
    1.0f,
    -1.0f,
    0,
    0,
    -1,

    // front side
    -1.0f,
    -1.0f,
    1.0f,
    0,
    0,
    1,
    1.0f,
    -1.0f,
    1.0f,
    0,
    0,
    1,
    1.0f,
    1.0f,
    1.0f,
    0,
    0,
    1,
    -1.0f,
    1.0f,
    1.0f,
    0,
    0,
    1,
  };

  vb->WriteData( 0, NUM_VERTEX_ENTRIES * sizeof( Real ), vertexScratch );
}

void CubeLoader::UpdateIndexBuffer( HardwareBuffer* ibuf, int /*rows*/, int /*columns*/, int /*slices*/ )
{
  const int NUM_INDICES = 3 * 2 * 6; // 3 indices per face * 2 faces per side * 6 sides

  // Create index buffer
  uint16 indexScratch[NUM_INDICES] = { 3,  1,  0,  2,  1,  3,

                                       6,  4,  5,  7,  4,  6,

                                       11, 9,  8,  10, 9,  11,

                                       14, 12, 13, 15, 12, 14,

                                       19, 17, 16, 18, 17, 19,

                                       22, 20, 21, 23, 20, 22 };

  ibuf->WriteData( 0, NUM_INDICES * sizeof( uint16 ), indexScratch );
}


///
/// Torus
///

std::optional<MeshData> Nebulae::BuildTorus( float ringRadius, float tubeRadius, int segments, int sides )
{
  constexpr float Turn = 6.2831853f;
  constexpr int MaxDivisions = static_cast<int>( Mesh::MaxVertexCount );

  // The comparisons are written so that a radius that is not a number is refused.
  if ( !( ringRadius > 0.0f ) || !( tubeRadius > 0.0f ) || !std::isfinite( ringRadius ) ||
       !std::isfinite( tubeRadius ) || segments < 3 || sides < 3 || segments >= MaxDivisions || sides >= MaxDivisions ||
       static_cast<std::size_t>( segments + 1 ) > Mesh::MaxVertexCount / static_cast<std::size_t>( sides + 1 ) )
  {
    return std::nullopt;
  }

  // The first row and column are repeated at the end so that the texture coordinates can run from 0 to 1.
  MeshData torus;
  for ( int i = 0; i <= segments; ++i )
  {
    const float u = static_cast<float>( i ) / segments;
    const float ringCos = std::cos( u * Turn ), ringSin = std::sin( u * Turn );
    for ( int j = 0; j <= sides; ++j )
    {
      const float v = static_cast<float>( j ) / sides;
      const float tubeCos = std::cos( v * Turn ), tubeSin = std::sin( v * Turn );
      const float radius = ringRadius + tubeRadius * tubeCos;
      torus.vertices.push_back( { { radius * ringCos, radius * ringSin, tubeRadius * tubeSin },
                                  { tubeCos * ringCos, tubeCos * ringSin, tubeSin },
                                  { u, v } } );
    }
  }

  for ( int i = 0; i < segments; ++i )
  {
    for ( int j = 0; j < sides; ++j )
    {
      const int first = i * ( sides + 1 ) + j;
      const int next = first + sides + 1;
      for ( const int index : { first, next, next + 1, next + 1, first + 1, first } )
      {
        torus.indices.push_back( static_cast<uint16>( index ) );
      }
    }
  }
  return torus;
}
