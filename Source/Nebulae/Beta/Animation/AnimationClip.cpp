#include "AnimationClip.h"

#include <algorithm>
#include <cmath>

using namespace Nebulae;

namespace
{

bool IsFinite( const Vector4& v )
{
  return std::isfinite( v.x ) && std::isfinite( v.y ) && std::isfinite( v.z ) && std::isfinite( v.w );
}

bool Prepare( Vector4& value ) { return IsFinite( value ); }

bool Prepare( Quaternion& value )
{
  const float length = value.length();
  if ( !IsFinite( value.m_vec ) || !std::isfinite( length ) || length <= 0.0f )
  {
    return false;
  }
  value /= length;
  return true;
}

template <typename T> bool Prepare( Track<T>& track, float duration )
{
  if ( track.times.size() != track.values.size() )
  {
    return false;
  }
  float previous = -1.0f;
  for ( const float time : track.times )
  {
    // Written so that a time that is not a number is refused.
    if ( !( time >= 0.0f && time > previous && time <= duration ) )
    {
      return false;
    }
    previous = time;
  }
  return std::ranges::all_of( track.values, []( T& value ) { return Prepare( value ); } );
}

Vector4 Blend( const Vector4& from, const Vector4& to, float t )
{
  return Vector4( from.x + ( to.x - from.x ) * t, from.y + ( to.y - from.y ) * t, from.z + ( to.z - from.z ) * t,
                  from.w + ( to.w - from.w ) * t );
}

Quaternion Blend( const Quaternion& from, const Quaternion& to, float t ) { return from.slerp( to, t ).normalized(); }

/// Leaves value alone if the track is empty.
template <typename T> void SampleTrack( const Track<T>& track, float time, T& value )
{
  if ( track.times.empty() )
  {
    return;
  }
  const auto after = std::ranges::upper_bound( track.times, time );
  if ( after == track.times.begin() )
  {
    value = track.values.front();
    return;
  }
  const std::size_t i = static_cast<std::size_t>( after - track.times.begin() ) - 1;
  if ( after == track.times.end() || track.interpolation == Interpolation::Step )
  {
    value = track.values[i];
    return;
  }
  const float t = ( time - track.times[i] ) / ( track.times[i + 1] - track.times[i] );
  value = Blend( track.values[i], track.values[i + 1], t );
}

} // namespace

std::optional<AnimationClip> AnimationClip::Create( std::string name, float duration, std::vector<JointTracks> joints )
{
  if ( !std::isfinite( duration ) || duration < 0.0f )
  {
    return std::nullopt;
  }
  for ( JointTracks& tracks : joints )
  {
    if ( !Prepare( tracks.translation, duration ) || !Prepare( tracks.rotation, duration ) ||
         !Prepare( tracks.scale, duration ) )
    {
      return std::nullopt;
    }
  }
  AnimationClip clip;
  clip.m_name = std::move( name );
  clip.m_duration = duration;
  clip.m_joints = std::move( joints );
  return clip;
}

const std::string& AnimationClip::GetName() const { return m_name; }

float AnimationClip::GetDuration() const { return m_duration; }

std::size_t AnimationClip::GetJointCount() const { return m_joints.size(); }

const JointTracks& AnimationClip::GetTracks( std::size_t joint ) const { return m_joints[joint]; }

std::optional<std::vector<JointPose>> AnimationClip::Sample( float time, const Skeleton& skeleton ) const
{
  if ( skeleton.GetJointCount() != m_joints.size() )
  {
    return std::nullopt;
  }
  if ( std::isnan( time ) )
  {
    time = 0.0f;
  }
  std::vector<JointPose> pose = skeleton.GetReferencePose();
  for ( std::size_t i = 0; i < m_joints.size(); ++i )
  {
    SampleTrack( m_joints[i].translation, time, pose[i].translation );
    SampleTrack( m_joints[i].rotation, time, pose[i].rotation );
    SampleTrack( m_joints[i].scale, time, pose[i].scale );
  }
  return pose;
}
