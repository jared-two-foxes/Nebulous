/// @file beta_test_animation.cpp
/// Skeletons, clips and their loading from Assets/gltf/skinned.gltf, without a graphics device.

#include "gtest/gtest.h"

#include <Nebulae/Common/Common.h>
#include <Nebulae/Beta/Animation/AnimationClip.h>
#include <Nebulae/Beta/Animation/Skeleton.h>
#include <Nebulae/Beta/Mesh/GltfModel.h>

#include <json/json.h>

#include <cmath>
#include <fstream>
#include <functional>
#include <iterator>
#include <limits>

using namespace Nebulae;

namespace
{

constexpr float Root2 = 0.70710678f;

Joint MakeJoint( int parent, float x, float y )
{
  Joint joint;
  joint.parent = parent;
  joint.referencePose.translation = Vector4( x, y, 0.0f );
  return joint;
}

Quaternion AboutZ( float degrees )
{
  const float half = degrees * 3.14159265f / 360.0f;
  return Quaternion( 0.0f, 0.0f, std::sin( half ), std::cos( half ) );
}

/// Where a model-space transform takes a point.
Vector4 Apply( const Matrix4& m, float x, float y, float z ) { return m * Vector4( x, y, z, 1.0f ); }

void ExpectPoint( float x, float y, float z, const Vector4& actual )
{
  EXPECT_NEAR( x, actual.x, 1e-5f );
  EXPECT_NEAR( y, actual.y, 1e-5f );
  EXPECT_NEAR( z, actual.z, 1e-5f );
}

std::optional<GltfModel> LoadSkinned( const std::function<void( Json::Value& )>& change = {} )
{
  std::ifstream file( "../Assets/gltf/skinned.gltf", std::ios::binary );
  std::string text( ( std::istreambuf_iterator<char>( file ) ), std::istreambuf_iterator<char>() );
  if ( change )
  {
    Json::Value json;
    Json::Reader().parse( text, json );
    change( json );
    text = Json::writeString( Json::StreamWriterBuilder(), json );
  }
  return ParseGltf( std::vector<uint8>( text.begin(), text.end() ), {} );
}

TEST( SkeletonTest, ResolvesAHierarchyWhateverOrderTheJointsAreIn )
{
  // A grandchild listed first, then the root, then the child.
  const auto skeleton =
    Skeleton::Create( { MakeJoint( 2, 1.0f, 0.0f ), MakeJoint( -1, 0.0f, 1.0f ), MakeJoint( 1, 2.0f, 0.0f ) } );
  ASSERT_TRUE( skeleton );
  std::vector<JointPose> pose = skeleton->GetReferencePose();
  auto model = skeleton->ToModelSpace( pose );
  ASSERT_TRUE( model );
  ExpectPoint( 3.0f, 1.0f, 0.0f, Apply( ( *model )[0], 0, 0, 0 ) );

  // Turning the root swings everything below it.
  pose[1].rotation = AboutZ( 90.0f );
  model = skeleton->ToModelSpace( pose );
  ASSERT_TRUE( model );
  ExpectPoint( 0.0f, 4.0f, 0.0f, Apply( ( *model )[0], 0, 0, 0 ) );
}

TEST( SkeletonTest, ScalesThenRotatesThenTranslates )
{
  JointPose pose;
  pose.translation = Vector4( 10.0f, 0.0f, 0.0f );
  pose.rotation = AboutZ( 90.0f );
  pose.scale = Vector4( 2.0f, 3.0f, 4.0f );
  ExpectPoint( 7.0f, 2.0f, 4.0f, Apply( ToMatrix( pose ), 1.0f, 1.0f, 1.0f ) );
}

TEST( SkeletonTest, RefusesAnUnusableHierarchy )
{
  EXPECT_FALSE( Skeleton::Create( {} ) );
  EXPECT_FALSE( Skeleton::Create( { MakeJoint( 5, 0, 0 ) } ) );
  EXPECT_FALSE( Skeleton::Create( { MakeJoint( -2, 0, 0 ) } ) );
  EXPECT_FALSE( Skeleton::Create( { MakeJoint( 0, 0, 0 ) } ) );
  EXPECT_FALSE( Skeleton::Create( { MakeJoint( -1, 0, 0 ), MakeJoint( 2, 0, 0 ), MakeJoint( 1, 0, 0 ) } ) );
  const auto skeleton = Skeleton::Create( { MakeJoint( -1, 0, 0 ) } );
  ASSERT_TRUE( skeleton );
  EXPECT_FALSE( skeleton->ToModelSpace( {} ) );
}

JointTracks MovingTracks( Interpolation interpolation )
{
  JointTracks tracks;
  tracks.translation = {
    { 1.0f, 2.0f, 4.0f }, { Vector4( 0, 0, 0 ), Vector4( 10, 0, 0 ), Vector4( 10, 20, 0 ) }, interpolation };
  tracks.rotation = { { 1.0f, 2.0f }, { AboutZ( 0.0f ), AboutZ( 90.0f ) }, interpolation };
  return tracks;
}

float TranslationX( const AnimationClip& clip, const Skeleton& skeleton, float time )
{
  return clip.Sample( time, skeleton ).value()[0].translation.x;
}

TEST( AnimationClipTest, InterpolatesBetweenKeysAndHoldsOutsideThem )
{
  const auto skeleton = Skeleton::Create( { MakeJoint( -1, 5.0f, 6.0f ) } );
  const auto clip = AnimationClip::Create( "move", 4.0f, { MovingTracks( Interpolation::Linear ) } );
  ASSERT_TRUE( skeleton && clip );

  EXPECT_FLOAT_EQ( 0.0f, TranslationX( *clip, *skeleton, -5.0f ) );
  EXPECT_FLOAT_EQ( 0.0f, TranslationX( *clip, *skeleton, 1.0f ) );
  EXPECT_FLOAT_EQ( 5.0f, TranslationX( *clip, *skeleton, 1.5f ) );
  EXPECT_FLOAT_EQ( 10.0f, TranslationX( *clip, *skeleton, 2.0f ) );
  EXPECT_FLOAT_EQ( 10.0f, clip->Sample( 3.0f, *skeleton ).value()[0].translation.y );
  EXPECT_FLOAT_EQ( 20.0f, clip->Sample( 4.0f, *skeleton ).value()[0].translation.y );
  EXPECT_FLOAT_EQ( 20.0f, clip->Sample( 99.0f, *skeleton ).value()[0].translation.y );
  EXPECT_FLOAT_EQ( 0.0f, TranslationX( *clip, *skeleton, std::numeric_limits<float>::quiet_NaN() ) );

  // Half way through the turn, and past the end of the rotation track.
  const Quaternion half = clip->Sample( 1.5f, *skeleton ).value()[0].rotation;
  EXPECT_NEAR( AboutZ( 45.0f ).m_vec.z, half.m_vec.z, 1e-5f );
  EXPECT_NEAR( AboutZ( 45.0f ).m_vec.w, half.m_vec.w, 1e-5f );
  EXPECT_NEAR( Root2, clip->Sample( 3.0f, *skeleton ).value()[0].rotation.m_vec.w, 1e-5f );
  // The scale has no track, so the reference pose shows through.
  EXPECT_FLOAT_EQ( 1.0f, clip->Sample( 1.5f, *skeleton ).value()[0].scale.x );
}

TEST( AnimationClipTest, StepsFromKeyToKey )
{
  const auto skeleton = Skeleton::Create( { MakeJoint( -1, 0, 0 ) } );
  const auto clip = AnimationClip::Create( "move", 4.0f, { MovingTracks( Interpolation::Step ) } );
  ASSERT_TRUE( skeleton && clip );
  EXPECT_FLOAT_EQ( 0.0f, TranslationX( *clip, *skeleton, 1.999f ) );
  EXPECT_FLOAT_EQ( 10.0f, TranslationX( *clip, *skeleton, 2.0f ) );
}

TEST( AnimationClipTest, TurnsTheShortWayBetweenNearbyAndOppositeSignedRotations )
{
  const auto skeleton = Skeleton::Create( { MakeJoint( -1, 0, 0 ) } );
  for ( const float degrees : { 0.0f, 0.5f, 120.0f } )
  {
    JointTracks tracks;
    tracks.rotation = { { 0.0f, 1.0f }, { AboutZ( 0.0f ), -AboutZ( degrees ) } };
    const auto clip = AnimationClip::Create( "turn", 1.0f, { tracks } );
    ASSERT_TRUE( skeleton && clip );
    const Quaternion half = clip->Sample( 0.5f, *skeleton ).value()[0].rotation;
    EXPECT_NEAR( std::fabs( AboutZ( degrees / 2 ).m_vec.z ), std::fabs( half.m_vec.z ), 1e-5f ) << degrees;
    EXPECT_NEAR( 1.0f, half.length(), 1e-5f ) << degrees;
  }
}

TEST( AnimationClipTest, RefusesUnusableTracks )
{
  const float nan = std::numeric_limits<float>::quiet_NaN();
  const auto refused = []( const std::function<void( JointTracks& )>& change )
  {
    JointTracks tracks = MovingTracks( Interpolation::Linear );
    change( tracks );
    return !AnimationClip::Create( "bad", 4.0f, { tracks } );
  };
  EXPECT_TRUE( refused( []( JointTracks& t ) { t.translation.times.pop_back(); } ) );
  EXPECT_TRUE( refused( []( JointTracks& t ) { t.translation.times[1] = 1.0f; } ) );
  EXPECT_TRUE( refused( []( JointTracks& t ) { t.translation.times[0] = -1.0f; } ) );
  EXPECT_TRUE( refused( []( JointTracks& t ) { t.translation.times[2] = 5.0f; } ) );
  EXPECT_TRUE( refused( [nan]( JointTracks& t ) { t.translation.times[1] = nan; } ) );
  EXPECT_TRUE( refused( [nan]( JointTracks& t ) { t.translation.values[1].x = nan; } ) );
  EXPECT_TRUE( refused( []( JointTracks& t ) { t.rotation.values[0] = Quaternion( 0, 0, 0, 0 ); } ) );
  EXPECT_FALSE( AnimationClip::Create( "bad", nan, {} ) );

  const auto clip = AnimationClip::Create( "two", 4.0f, { JointTracks{}, JointTracks{} } );
  const auto skeleton = Skeleton::Create( { MakeJoint( -1, 0, 0 ) } );
  ASSERT_TRUE( clip && skeleton );
  EXPECT_FALSE( clip->Sample( 0.0f, *skeleton ) );
}

TEST( GltfSkinTest, LoadsASkeletonAndItsClip )
{
  const auto model = LoadSkinned();
  ASSERT_TRUE( model );
  ASSERT_EQ( 1u, model->skins.size() );
  ASSERT_EQ( 1u, model->primitives.size() );
  EXPECT_EQ( 0u, model->primitives[0].skin.value() );
  // The node that holds a skinned mesh does not place it.
  EXPECT_FLOAT_EQ( 0.0f, model->primitives[0].vertices[0].position[0] );

  const Skeleton& skeleton = model->skins[0].skeleton;
  ASSERT_EQ( 2u, skeleton.GetJointCount() );
  EXPECT_EQ( "knee", skeleton.GetJoint( 0 ).name );
  EXPECT_EQ( 1, skeleton.GetJoint( 0 ).parent );
  EXPECT_EQ( -1, skeleton.GetJoint( 1 ).parent );

  // The armature above the hip lifts both joints by one, and binding cancels the reference pose exactly.
  const auto reference = skeleton.ToModelSpace( skeleton.GetReferencePose() );
  ASSERT_TRUE( reference );
  ExpectPoint( 0.0f, 4.0f, 0.0f, Apply( ( *reference )[0], 0, 0, 0 ) );
  for ( std::size_t i = 0; i < 2; ++i )
  {
    ExpectPoint( 1.0f, 2.0f, 3.0f, Apply( ( *reference )[i] * skeleton.GetJoint( i ).inverseBind, 1, 2, 3 ) );
  }

  ASSERT_EQ( 1u, model->skins[0].clips.size() );
  const AnimationClip& clip = model->skins[0].clips[0];
  EXPECT_EQ( "bend", clip.GetName() );
  EXPECT_FLOAT_EQ( 2.0f, clip.GetDuration() );

  // At one second the knee has turned a quarter and the hip has stepped one to the side.
  const auto pose = clip.Sample( 1.0f, skeleton );
  ASSERT_TRUE( pose );
  const auto posed = skeleton.ToModelSpace( *pose );
  ASSERT_TRUE( posed );
  ExpectPoint( 1.0f, 4.0f, 0.0f, Apply( ( *posed )[0], 0, 0, 0 ) );
  ExpectPoint( 0.0f, 4.0f, 0.0f, Apply( ( *posed )[0], 0, 1, 0 ) );
}

TEST( GltfSkinTest, RefusesUnusableSkinsAndAnimations )
{
  ASSERT_TRUE( LoadSkinned( []( Json::Value& ) {} ) );
  const auto sampler = []( Json::Value& json ) -> Json::Value& { return json["animations"][0]["samplers"][0]; };
  const std::vector<std::pair<const char*, std::function<void( Json::Value& )>>> cases{
    { "cubic spline", [&]( Json::Value& j ) { sampler( j )["interpolation"] = "CUBICSPLINE"; } },
    { "no skin", []( Json::Value& j ) { j["nodes"][3]["skin"] = 4; } },
    { "no joints", []( Json::Value& j ) { j["skins"][0]["joints"] = Json::arrayValue; } },
    { "repeated joint", []( Json::Value& j ) { j["skins"][0]["joints"][1] = 2; } },
    { "missing joint", []( Json::Value& j ) { j["skins"][0]["joints"][1] = 40; } },
    { "vertex joint outside the skin",
      []( Json::Value& j )
      {
        j["skins"][0]["joints"] = Json::arrayValue;
        j["skins"][0]["joints"][0] = 1;
        j["skins"][0].removeMember( "inverseBindMatrices" );
      } },
    { "skinned primitive without weights",
      []( Json::Value& j )
      {
        j["meshes"][0]["primitives"][0]["attributes"].removeMember( "JOINTS_0" );
        j["meshes"][0]["primitives"][0]["attributes"].removeMember( "WEIGHTS_0" );
      } },
    { "too few bind matrices",
      []( Json::Value& j ) { j["accessors"][j["skins"][0]["inverseBindMatrices"].asUInt()]["count"] = 1; } },
    { "node with two parents", []( Json::Value& j ) { j["nodes"][3]["children"][0] = 2; } },
    { "joint loop", []( Json::Value& j ) { j["nodes"][2]["children"][0] = 1; } },
    { "no sampler", []( Json::Value& j ) { j["animations"][0]["channels"][0]["sampler"] = 9; } },
    { "times that go backwards", [&]( Json::Value& j ) { sampler( j )["input"] = sampler( j )["output"]; } },
    { "mismatched values", [&]( Json::Value& j ) { j["accessors"][sampler( j )["output"].asUInt()]["count"] = 1; } },
    { "the same track twice",
      []( Json::Value& j ) { j["animations"][0]["channels"][2] = j["animations"][0]["channels"][0]; } },
    { "wrong types", []( Json::Value& j ) { j["animations"][0] = 3; } },
  };
  for ( const auto& [name, change] : cases )
  {
    EXPECT_FALSE( LoadSkinned( change ) ) << name;
  }
}

TEST( GltfSkinTest, LoadsNoMoreJointsThanCanBeSkinned )
{
  // Adds unused joints to the file's two, without inverse bind matrices to match.
  const auto withJoints = []( int count )
  {
    return [count]( Json::Value& j )
    {
      for ( int i = 2; i < count; ++i )
      {
        j["skins"][0]["joints"].append( j["nodes"].size() );
        j["nodes"].append( Json::Value( Json::objectValue ) );
      }
      j["skins"][0].removeMember( "inverseBindMatrices" );
    };
  };
  EXPECT_TRUE( LoadSkinned( withJoints( 60 ) ) );
  EXPECT_FALSE( LoadSkinned( withJoints( 61 ) ) );
}

} // namespace
