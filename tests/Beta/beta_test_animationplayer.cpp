/// @file beta_test_animationplayer.cpp
/// Drives AnimationPlayer with explicit time steps.

#include "gtest/gtest.h"

#include <Nebulae/Common/Common.h>
#include <Nebulae/Beta/Animation/AnimationPlayer.h>

#include <limits>

using namespace Nebulae;

namespace
{

/// A clip whose one joint moves along x from start to start + duration, so that the pose tells both clip and time.
std::shared_ptr<const AnimationClip> Slide( float start, float duration )
{
  JointTracks tracks;
  if ( duration > 0.0f )
  {
    tracks.translation = { { 0.0f, duration }, { Vector4( start, 0, 0 ), Vector4( start + duration, 0, 0 ) } };
  }
  else
  {
    tracks.translation = { { 0.0f }, { Vector4( start, 0, 0 ) } };
  }
  return std::make_shared<const AnimationClip>( AnimationClip::Create( "slide", duration, { tracks } ).value() );
}

std::shared_ptr<const Skeleton> OneJoint()
{
  Joint joint;
  joint.referencePose.translation = Vector4( -1.0f, 0, 0 );
  return std::make_shared<const Skeleton>( Skeleton::Create( { joint } ).value() );
}

float X( const AnimationPlayer& player ) { return player.GetPose()[0].translation.x; }

class AnimationPlayerTest : public testing::Test
{
protected:
  std::shared_ptr<const Skeleton> skeleton = OneJoint();
  AnimationPlayer player = AnimationPlayer::Create( skeleton ).value();
  std::shared_ptr<const AnimationClip> walk = Slide( 10.0f, 2.0f );
  std::shared_ptr<const AnimationClip> jump = Slide( 20.0f, 1.0f );
};

TEST_F( AnimationPlayerTest, StartsEmptyAtTheReferencePose )
{
  EXPECT_EQ( PlaybackState::Empty, player.GetState() );
  EXPECT_FLOAT_EQ( -1.0f, X( player ) );
  player.Advance( 1.0f );
  EXPECT_FALSE( player.Skip() );
  EXPECT_EQ( PlaybackState::Empty, player.GetState() );
  EXPECT_FALSE( AnimationPlayer::Create( nullptr ) );
}

TEST_F( AnimationPlayerTest, RefusesAClipThatDoesNotFit )
{
  EXPECT_FALSE( player.Queue( nullptr ) );
  const auto two = std::make_shared<const AnimationClip>(
    AnimationClip::Create( "two", 1.0f, { JointTracks{}, JointTracks{} } ).value() );
  EXPECT_FALSE( player.Queue( two ) );
  EXPECT_EQ( PlaybackState::Empty, player.GetState() );
}

TEST_F( AnimationPlayerTest, CarriesLeftOverTimeIntoTheNextClipAndHoldsTheEnd )
{
  ASSERT_TRUE( player.Queue( walk ) );
  ASSERT_TRUE( player.Queue( jump ) );
  EXPECT_EQ( PlaybackState::Playing, player.GetState() );
  EXPECT_FLOAT_EQ( 10.0f, X( player ) );

  player.Advance( 1.5f );
  EXPECT_FLOAT_EQ( 11.5f, X( player ) );
  player.Advance( 0.75f );
  EXPECT_EQ( 1u, player.GetQueue().size() );
  EXPECT_FLOAT_EQ( 0.25f, player.GetTime() );
  EXPECT_FLOAT_EQ( 20.25f, X( player ) );

  player.Advance( 5.0f );
  EXPECT_EQ( PlaybackState::Finished, player.GetState() );
  EXPECT_FLOAT_EQ( 21.0f, X( player ) );
  EXPECT_FLOAT_EQ( 0.0f, player.GetTime() );
  player.Advance( 5.0f );
  EXPECT_FLOAT_EQ( 21.0f, X( player ) );

  // A new clip starts from its beginning.
  ASSERT_TRUE( player.Queue( walk ) );
  EXPECT_EQ( PlaybackState::Playing, player.GetState() );
  EXPECT_FLOAT_EQ( 10.0f, X( player ) );
}

TEST_F( AnimationPlayerTest, RunsThroughSeveralEntriesInOneLargeStep )
{
  ASSERT_TRUE( player.Queue( walk, 3 ) );
  ASSERT_TRUE( player.Queue( jump, 2 ) );
  ASSERT_TRUE( player.Queue( walk ) );
  player.Advance( 8.5f ); // Three walks, two jumps and half a second.
  ASSERT_EQ( 1u, player.GetQueue().size() );
  EXPECT_FLOAT_EQ( 10.5f, X( player ) );
}

TEST_F( AnimationPlayerTest, CountsRepeats )
{
  ASSERT_TRUE( player.Queue( jump, 3 ) );
  player.Advance( 1.0f );
  EXPECT_EQ( 2u, player.GetQueue()[0].plays );
  EXPECT_FLOAT_EQ( 20.0f, X( player ) );
  player.Advance( 2.0f );
  EXPECT_EQ( PlaybackState::Finished, player.GetState() );
  EXPECT_FLOAT_EQ( 21.0f, X( player ) );
}

TEST_F( AnimationPlayerTest, RepeatsForEverUntilToldOtherwise )
{
  const auto looping = player.Queue( walk, AnimationPlayer::Forever );
  ASSERT_TRUE( looping && player.Queue( jump ) );
  player.Advance( 2000001.5f );
  EXPECT_EQ( 2u, player.GetQueue().size() );
  EXPECT_FLOAT_EQ( 11.5f, X( player ) );

  // One more play, then on to the jump.
  EXPECT_TRUE( player.SetPlays( *looping, 1 ) );
  player.Advance( 1.0f );
  EXPECT_FLOAT_EQ( 20.5f, X( player ) );
  EXPECT_FALSE( player.SetPlays( *looping, 1 ) );
}

TEST_F( AnimationPlayerTest, SkipsAndRemovesDuringPlayback )
{
  const auto first = player.Queue( walk, AnimationPlayer::Forever );
  const auto second = player.Queue( jump );
  const auto third = player.Queue( walk );
  ASSERT_TRUE( first && second && third );
  player.Advance( 0.5f );

  EXPECT_TRUE( player.Remove( *second ) ); // Waiting entries go without disturbing playback.
  EXPECT_FLOAT_EQ( 10.5f, X( player ) );
  EXPECT_FALSE( player.Remove( *second ) );

  EXPECT_TRUE( player.Remove( *first ) ); // Removing the current one starts the next.
  EXPECT_FLOAT_EQ( 0.0f, player.GetTime() );
  EXPECT_EQ( *third, player.GetQueue()[0].id );

  player.Advance( 0.5f );
  EXPECT_TRUE( player.Skip() );
  EXPECT_EQ( PlaybackState::Finished, player.GetState() );
  EXPECT_FLOAT_EQ( 10.5f, X( player ) ); // Skipping the last entry holds what was showing.
}

TEST_F( AnimationPlayerTest, ClearHoldsThePose )
{
  ASSERT_TRUE( player.Queue( walk ) );
  player.Advance( 1.0f );
  player.Clear();
  EXPECT_EQ( PlaybackState::Finished, player.GetState() );
  EXPECT_FLOAT_EQ( 11.0f, X( player ) );
}

TEST_F( AnimationPlayerTest, PausesResumesAndChangesSpeed )
{
  ASSERT_TRUE( player.Queue( walk ) );
  player.Pause();
  EXPECT_EQ( PlaybackState::Paused, player.GetState() );
  player.Advance( 1.0f );
  EXPECT_FLOAT_EQ( 10.0f, X( player ) );
  player.Resume();

  EXPECT_TRUE( player.SetSpeed( 0.5f ) );
  player.Advance( 1.0f );
  EXPECT_FLOAT_EQ( 10.5f, X( player ) );
  EXPECT_TRUE( player.SetSpeed( 2.0f ) );
  player.Advance( 0.5f );
  EXPECT_FLOAT_EQ( 11.5f, X( player ) );

  const float nan = std::numeric_limits<float>::quiet_NaN();
  EXPECT_FALSE( player.SetSpeed( -1.0f ) );
  EXPECT_FALSE( player.SetSpeed( nan ) );
  EXPECT_FLOAT_EQ( 2.0f, player.GetSpeed() );
  player.Advance( -1.0f );
  player.Advance( nan );
  player.Advance( std::numeric_limits<float>::infinity() );
  EXPECT_FLOAT_EQ( 11.5f, X( player ) );
}

TEST_F( AnimationPlayerTest, PassesThroughZeroLengthClips )
{
  const auto still = Slide( 30.0f, 0.0f );
  ASSERT_TRUE( player.Queue( walk ) );
  ASSERT_TRUE( player.Queue( still, 5 ) );
  ASSERT_TRUE( player.Queue( jump ) );
  player.Advance( 2.25f );
  EXPECT_FLOAT_EQ( 20.25f, X( player ) );

  player.Clear();
  ASSERT_TRUE( player.Queue( still ) );
  EXPECT_FLOAT_EQ( 30.0f, X( player ) );
  player.Advance( 0.0f );
  EXPECT_EQ( PlaybackState::Finished, player.GetState() );
  EXPECT_FLOAT_EQ( 30.0f, X( player ) );

  ASSERT_TRUE( player.Queue( still, AnimationPlayer::Forever ) );
  ASSERT_TRUE( player.Queue( jump ) );
  player.Advance( 100.0f );
  EXPECT_EQ( 2u, player.GetQueue().size() );
  EXPECT_FLOAT_EQ( 30.0f, X( player ) );
  EXPECT_TRUE( player.Skip() );
  EXPECT_FLOAT_EQ( 20.0f, X( player ) );
}

TEST_F( AnimationPlayerTest, SharesTheSkeletonAndClipsWithoutSharingPlayback )
{
  AnimationPlayer other = AnimationPlayer::Create( skeleton ).value();
  ASSERT_TRUE( player.Queue( walk, 2 ) );
  ASSERT_TRUE( other.Queue( walk, 2 ) );
  other.SetSpeed( 2.0f );
  player.Advance( 0.5f );
  other.Advance( 1.5f );
  EXPECT_FLOAT_EQ( 10.5f, X( player ) );
  EXPECT_FLOAT_EQ( 11.0f, X( other ) );
  EXPECT_EQ( 2u, player.GetQueue()[0].plays );
  EXPECT_EQ( 1u, other.GetQueue()[0].plays );
}

} // namespace
