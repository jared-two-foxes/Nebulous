/// @file beta_test_animatedmesh_controls.cpp
/// The BetaAnimatedMesh sample's controls and status text, without a display.

#include "gtest/gtest.h"

#include "Samples/BetaAnimatedMesh/controls.h"

using namespace Nebulae;
using namespace Nebulae::BetaAnimatedMesh;

namespace
{

std::shared_ptr<const AnimationClip> Clip( const char* name, float duration )
{
  return std::make_shared<const AnimationClip>( AnimationClip::Create( name, duration, { JointTracks{} } ).value() );
}

class AnimatedMeshControlsTest : public testing::Test
{
protected:
  std::shared_ptr<const Skeleton> skeleton =
    std::make_shared<const Skeleton>( Skeleton::Create( { Joint{} } ).value() );
  Controls controls = Controls::Create( skeleton, { Clip( "wave", 2.0f ), Clip( "march", 1.0f ) } ).value();

  /// Presses a key as SDL reports it: a character, or a key that types none.
  void Type( uint32 codePoint ) { controls.Apply( CommandForKey( VKC_UNKNOWN, codePoint ).value() ); }
  void Press( KeyCode key ) { controls.Apply( CommandForKey( key, 0 ).value() ); }
};

TEST_F( AnimatedMeshControlsTest, StartsBothDollsRepeatingDifferentClips )
{
  EXPECT_EQ( "> Doll 1", controls.Describe( 0 )[0] );
  EXPECT_EQ( "Playing  speed 1.00x", controls.Describe( 0 )[1] );
  EXPECT_EQ( "wave 0.00/2.00s loop", controls.Describe( 0 )[2] );
  EXPECT_EQ( "next: -", controls.Describe( 0 )[3] );
  EXPECT_EQ( "  Doll 2", controls.Describe( 1 )[0] );
  EXPECT_EQ( "march 0.00/1.00s loop", controls.Describe( 1 )[2] );
  EXPECT_NE( std::string::npos, controls.Help()[0].find( "2 queue march" ) );

  EXPECT_FALSE( Controls::Create( skeleton, {} ) );
  EXPECT_FALSE( Controls::Create( nullptr, { Clip( "wave", 2.0f ) } ) );
}

TEST_F( AnimatedMeshControlsTest, QueuesSkipsRemovesAndClears )
{
  Type( '2' );
  Type( '1' );
  Type( '9' ); // There is no ninth clip.
  EXPECT_EQ( "next: march x1 wave x1", controls.Describe( 0 )[3] );
  Press( VKC_BACKSPACE );
  EXPECT_EQ( "next: march x1", controls.Describe( 0 )[3] );
  Type( 'n' );
  EXPECT_EQ( "march 0.00/1.00s x1", controls.Describe( 0 )[2] );
  Type( 'C' );
  EXPECT_EQ( "Finished  speed 1.00x", controls.Describe( 0 )[1] );
  EXPECT_EQ( "no clip", controls.Describe( 0 )[2] );
  Type( 'n' ); // Nothing to skip, remove or repeat.
  Press( VKC_BACKSPACE );
  Type( 'r' );

  for ( int i = 0; i < 6; ++i )
  {
    Type( '1' );
  }
  EXPECT_EQ( "next: wave x1 wave x1 wave x1 +2", controls.Describe( 0 )[3] );
}

TEST_F( AnimatedMeshControlsTest, RepeatOffLetsTheQueueMoveOn )
{
  Type( '2' );
  controls.Advance( 3.0f );
  EXPECT_EQ( "wave 1.00/2.00s loop", controls.Describe( 0 )[2] );
  Type( 'r' );
  controls.Advance( 1.5f );
  EXPECT_EQ( "march 0.50/1.00s x1", controls.Describe( 0 )[2] );
  Type( 'r' );
  EXPECT_EQ( "march 0.50/1.00s loop", controls.Describe( 0 )[2] );
}

TEST_F( AnimatedMeshControlsTest, PausesAndChangesSpeedForTheSelectedDollAlone )
{
  Press( VKC_TAB );
  EXPECT_EQ( 1u, controls.GetSelected() );
  Type( ' ' );
  controls.Advance( 0.5f );
  EXPECT_EQ( "Paused  speed 1.00x", controls.Describe( 1 )[1] );
  EXPECT_FLOAT_EQ( 0.0f, controls.GetPlayer( 1 ).GetTime() );
  EXPECT_FLOAT_EQ( 0.5f, controls.GetPlayer( 0 ).GetTime() );
  Type( ' ' );

  for ( int i = 0; i < 20; ++i )
  {
    Press( VKC_UP );
  }
  EXPECT_FLOAT_EQ( Controls::MaxSpeed, controls.GetPlayer( 1 ).GetSpeed() );
  for ( int i = 0; i < 20; ++i )
  {
    Type( '-' );
  }
  EXPECT_FLOAT_EQ( Controls::SpeedStep, controls.GetPlayer( 1 ).GetSpeed() );
  EXPECT_FLOAT_EQ( 1.0f, controls.GetPlayer( 0 ).GetSpeed() );

  Press( VKC_TAB );
  EXPECT_EQ( 0u, controls.GetSelected() );
}

TEST_F( AnimatedMeshControlsTest, IgnoresOtherKeys )
{
  EXPECT_FALSE( CommandForKey( VKC_UNKNOWN, 'x' ) );
  EXPECT_FALSE( CommandForKey( VKC_UNKNOWN, '0' ) );
  EXPECT_FALSE( CommandForKey( VKC_LEFT, 0 ) );
}

} // namespace
