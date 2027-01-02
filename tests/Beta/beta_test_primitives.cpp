/// @file beta_test_primitives.cpp
/// Checks the generated shapes without a graphics device.

#include "gtest/gtest.h"

#include <Nebulae/Common/Common.h>
#include <Nebulae/Beta/Prefab/PrefabFactory.h>

#include <cmath>
#include <limits>

using namespace Nebulae;

namespace
{

TEST( PrimitiveTest, BuildsATorusOfTheRequestedSize )
{
  const auto torus = BuildTorus( 2.0f, 0.5f, 8, 6 );
  ASSERT_TRUE( torus );
  EXPECT_EQ( 9u * 7u, torus->vertices.size() );
  EXPECT_EQ( 8u * 6u * 6u, torus->indices.size() );

  for ( const MeshVertex& vertex : torus->vertices )
  {
    // Every vertex is the tube radius from the ring, along its normal.
    const float ring = std::hypot( vertex.position[0], vertex.position[1] );
    EXPECT_NEAR( 0.5f, std::hypot( ring - 2.0f, vertex.position[2] ), 1e-5f );
    EXPECT_NEAR( 1.0f, std::hypot( vertex.normal[0], vertex.normal[1], vertex.normal[2] ), 1e-5f );
  }
}

TEST( PrimitiveTest, WindsTheTorusCounterClockwiseFromOutside )
{
  const auto torus = BuildTorus( 1.0f, 0.4f, 12, 8 );
  ASSERT_TRUE( torus );
  for ( std::size_t i = 0; i < torus->indices.size(); i += 3 )
  {
    const MeshVertex& a = torus->vertices.at( torus->indices[i] );
    const MeshVertex& b = torus->vertices.at( torus->indices[i + 1] );
    const MeshVertex& c = torus->vertices.at( torus->indices[i + 2] );
    float u[3], v[3];
    for ( int k = 0; k < 3; ++k )
    {
      u[k] = b.position[k] - a.position[k];
      v[k] = c.position[k] - a.position[k];
    }
    const float facing = ( u[1] * v[2] - u[2] * v[1] ) * a.normal[0] + ( u[2] * v[0] - u[0] * v[2] ) * a.normal[1] +
                         ( u[0] * v[1] - u[1] * v[0] ) * a.normal[2];
    EXPECT_GT( facing, 0.0f ) << "triangle " << i / 3;
  }
}

TEST( PrimitiveTest, RefusesAnUnusableTorus )
{
  const float nan = std::numeric_limits<float>::quiet_NaN();
  EXPECT_FALSE( BuildTorus( 0.0f, 0.4f, 8, 6 ) );
  EXPECT_FALSE( BuildTorus( 1.0f, -0.4f, 8, 6 ) );
  EXPECT_FALSE( BuildTorus( nan, 0.4f, 8, 6 ) );
  EXPECT_FALSE( BuildTorus( 1.0f, 0.4f, 2, 6 ) );
  EXPECT_FALSE( BuildTorus( 1.0f, 0.4f, 8, 2 ) );
  EXPECT_FALSE( BuildTorus( 1.0f, 0.4f, 256, 256 ) );
  EXPECT_FALSE( BuildTorus( 1.0f, 0.4f, std::numeric_limits<int>::max(), 6 ) );
  EXPECT_TRUE( BuildTorus( 1.0f, 0.4f, 255, 255 ) ); // 65536 vertices, the most that fit.
}

} // namespace
