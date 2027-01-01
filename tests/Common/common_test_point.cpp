#include <Nebulae/Common/Common.h>

#include "gtest/gtest.h"

#include <cstring>
#include <new>

using namespace Nebulae;

// Widgets take their minimum size from a default Point, so leftover memory there would resize them.
TEST( Point, ADefaultPointIsTheOrigin )
{
  alignas( Point ) unsigned char storage[sizeof( Point )];
  std::memset( storage, 0x5A, sizeof( storage ) );

  const Point* point = new ( storage ) Point;

  EXPECT_EQ( 0, point->x );
  EXPECT_EQ( 0, point->y );
}
