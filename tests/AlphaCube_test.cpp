/// @file AlphaCube_test.cpp
/// Checks the AlphaCube sample's geometry, transforms and render stream without a display.

#include "gtest/gtest.h"

#include "Samples/AlphaCube/cube_resources.h"

#include <cmath>
#include <cstring>
#include <vector>

using namespace Nebulae;
using namespace Nebulae::AlphaCube;

namespace
{

UniformDefinitionMap Schema()
{
  UniformDefinitionMap schema;
  auto& transform = schema["u_transform"];
  transform.type = UT_MATRIX_4X4;
  transform.logicalIndex = 3;
  transform.arraySize = 1;
  auto& tint = schema["u_tint"];
  tint.type = UT_FLOAT4;
  tint.logicalIndex = 7;
  tint.arraySize = 1;
  return schema;
}

TEST( AlphaCubeGeometry, EveryTriangleIsIndexedInRangeAndWindsOutwards )
{
  const auto vertices = CubeVertices();
  const auto indices = CubeIndices();
  ASSERT_EQ( 36u, indices.size() );

  std::vector<int> used( vertices.size(), 0 );
  for ( std::size_t t = 0; t < indices.size(); t += 3 )
  {
    for ( int i = 0; i < 3; ++i )
    {
      ASSERT_LT( indices[t + i], vertices.size() );
      ++used[indices[t + i]];
    }
    const Vertex& a = vertices[indices[t]];
    const Vertex& b = vertices[indices[t + 1]];
    const Vertex& c = vertices[indices[t + 2]];
    const float ux = b.x - a.x, uy = b.y - a.y, uz = b.z - a.z;
    const float vx = c.x - a.x, vy = c.y - a.y, vz = c.z - a.z;
    // The cube is centred on the origin, so an outward normal points the same way as the triangle's centre.
    const float outward = ( uy * vz - uz * vy ) * ( a.x + b.x + c.x ) + ( uz * vx - ux * vz ) * ( a.y + b.y + c.y ) +
                          ( ux * vy - uy * vx ) * ( a.z + b.z + c.z );
    EXPECT_GT( outward, 0.0f ) << "triangle " << t / 3;
  }
  for ( const int count : used )
  {
    EXPECT_GT( count, 0 );
  }
}

TEST( AlphaCubeArguments, AcceptsNothingOrAFrameCount )
{
  int limit = 9;
  const char* none[] = { "alpha_cube" };
  EXPECT_TRUE( ParseFrameLimit( 1, none, limit ) );
  EXPECT_EQ( 0, limit );
  const char* sixty[] = { "alpha_cube", "--frames", "60" };
  EXPECT_TRUE( ParseFrameLimit( 3, sixty, limit ) );
  EXPECT_EQ( 60, limit );
  for ( const char* bad : { "0", "-1", "6x", "", "1000001" } )
  {
    const char* argv[] = { "alpha_cube", "--frames", bad };
    EXPECT_FALSE( ParseFrameLimit( 3, argv, limit ) ) << bad;
    EXPECT_EQ( 60, limit );
  }
  EXPECT_EQ( AC_OK, ExitCodeFor( 0, 5 ) );
  EXPECT_EQ( AC_OK, ExitCodeFor( 5, 5 ) );
  EXPECT_EQ( AC_QUIT_EARLY, ExitCodeFor( 5, 4 ) );
}

TEST( AlphaCubeTransforms, AnglesFollowTheFrameIndexAndTheNearCubeIsInFront )
{
  EXPECT_EQ( 0.0f, FixedStepAngles( 0 ).yaw );
  EXPECT_NEAR( 1.5707963f, FixedStepAngles( 60 ).yaw, 1e-5f );
  EXPECT_EQ( FixedStepAngles( 5 ).yaw, FixedStepAngles( 245 ).yaw );

  const Vector4 centre( 0, 0, 0, 1 );
  const Vector4 nearClip = CubeTransform( Instance::Near, {} ) * centre;
  const Vector4 farClip = CubeTransform( Instance::Far, {} ) * centre;
  EXPECT_LT( nearClip.z / nearClip.w, farClip.z / farClip.w );

  // After a quarter turn the middle of the -X face is the point nearest the camera.
  const Vector4 face = CubeTransform( Instance::Near, FixedStepAngles( 60 ) ) * Vector4( -1, 0, 0, 1 );
  EXPECT_NEAR( 0.0f, face.x / face.w, 1e-5f );
  EXPECT_LT( face.z / face.w, nearClip.z / nearClip.w );
}

TEST( AlphaCubeStream, DrawsBothCubesIndexedWithTheirOwnValues )
{
  CubeResources res;
  EXPECT_FALSE( BuildCubeStream( res, {} ) );
  EXPECT_FALSE( PrepareParameters( {}, res ) );
  EXPECT_FALSE( res.values );
  ASSERT_TRUE( PrepareParameters( Schema(), res ) );

  for ( const std::uint64_t frame : { 0u, 30u } )
  {
    const Angles angles = FixedStepAngles( frame );
    const auto stream = BuildCubeStream( res, angles );
    ASSERT_TRUE( stream );

    int draws = 0;
    int transforms = 0;
    for ( std::size_t offset = 0; offset < stream->Size(); )
    {
      PacketHeader header;
      std::memcpy( &header, stream->Data() + offset, sizeof( header ) );
      ASSERT_GT( header.size, 0 );
      if ( header.type == PT_SetUniform )
      {
        PacketSetUniform packet;
        std::memcpy( &packet, stream->Data() + offset, sizeof( packet ) );
        if ( packet.write.gpuLocation == 3 )
        {
          const Matrix4 expected = CubeTransform( draws == 0 ? Instance::Near : Instance::Far, angles );
          ASSERT_EQ( sizeof( expected ), packet.write.payloadBytes );
          EXPECT_EQ( 0, std::memcmp( &expected, stream->Data() + offset + sizeof( packet ), sizeof( expected ) ) );
          ++transforms;
        }
      }
      if ( header.type == PT_Draw )
      {
        PacketDraw packet;
        std::memcpy( &packet, stream->Data() + offset, sizeof( packet ) );
        EXPECT_TRUE( packet.indexed );
        EXPECT_EQ( 36u, packet.indexCount );
        EXPECT_EQ( 0u, packet.startIndex );
        ++draws;
        EXPECT_EQ( draws, transforms );
      }
      offset += header.size;
    }
    EXPECT_EQ( 2, draws );
  }
}

} // namespace
