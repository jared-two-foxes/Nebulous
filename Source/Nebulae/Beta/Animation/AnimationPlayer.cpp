#include "AnimationPlayer.h"

#include <algorithm>
#include <cmath>

using namespace Nebulae;


AnimationPlayer::AnimationPlayer( std::shared_ptr<const Skeleton> skeleton )
  : m_skeleton( std::move( skeleton ) ), m_pose( m_skeleton->GetReferencePose() )
{
}

std::optional<AnimationPlayer> AnimationPlayer::Create( std::shared_ptr<const Skeleton> skeleton )
{
  if ( !skeleton )
  {
    return std::nullopt;
  }
  return AnimationPlayer( std::move( skeleton ) );
}

std::optional<AnimationPlayer::EntryId> AnimationPlayer::Queue( std::shared_ptr<const AnimationClip> clip,
                                                                uint32 plays )
{
  if ( !clip || clip->GetJointCount() != m_skeleton->GetJointCount() )
  {
    return std::nullopt;
  }
  const EntryId id = m_nextId++;
  m_queue.push_back( { id, std::move( clip ), plays } );
  m_started = true;
  if ( m_queue.size() == 1 )
  {
    m_time = 0.0;
    UpdatePose();
  }
  return id;
}

bool AnimationPlayer::Remove( EntryId id )
{
  const auto found = std::ranges::find( m_queue, id, &Entry::id );
  if ( found == m_queue.end() )
  {
    return false;
  }
  if ( found == m_queue.begin() )
  {
    StartNext();
  }
  else
  {
    m_queue.erase( found );
  }
  return true;
}

bool AnimationPlayer::SetPlays( EntryId id, uint32 plays )
{
  const auto found = std::ranges::find( m_queue, id, &Entry::id );
  if ( found == m_queue.end() )
  {
    return false;
  }
  found->plays = plays;
  return true;
}

bool AnimationPlayer::Skip()
{
  if ( m_queue.empty() )
  {
    return false;
  }
  StartNext();
  return true;
}

void AnimationPlayer::Clear()
{
  m_queue.clear();
  m_time = 0.0;
}

void AnimationPlayer::Advance( float seconds )
{
  if ( m_paused || m_queue.empty() || !std::isfinite( seconds ) || seconds < 0.0f )
  {
    return;
  }
  m_time += static_cast<double>( seconds ) * m_speed;

  // Every pass either removes an entry or stops.  Whole plays are counted at once, however large the step.
  while ( !m_queue.empty() )
  {
    Entry& entry = m_queue.front();
    const double duration = entry.clip->GetDuration();
    if ( entry.plays == Forever )
    {
      // A clip with no length that repeats for ever holds its pose and uses up the time.
      m_time = duration > 0.0 ? std::fmod( m_time, duration ) : 0.0;
      break;
    }

    if ( duration > 0.0 )
    {
      const double finished = std::floor( m_time / duration );
      if ( finished < entry.plays )
      {
        entry.plays -= static_cast<uint32>( finished );
        m_time = ( std::max )( 0.0, m_time - finished * duration );
        break;
      }
      m_time = ( std::max )( 0.0, m_time - entry.plays * duration );
    }

    // The entry is over.  Show where it ended, which stays if nothing follows.
    if ( auto pose = entry.clip->Sample( static_cast<float>( duration ), *m_skeleton ) )
    {
      m_pose = std::move( *pose );
    }
    m_queue.erase( m_queue.begin() );
  }

  if ( m_queue.empty() )
  {
    m_time = 0.0;
  }
  UpdatePose();
}

void AnimationPlayer::Pause() { m_paused = true; }

void AnimationPlayer::Resume() { m_paused = false; }

bool AnimationPlayer::SetSpeed( float speed )
{
  if ( !std::isfinite( speed ) || speed < 0.0f )
  {
    return false;
  }
  m_speed = speed;
  return true;
}

float AnimationPlayer::GetSpeed() const { return m_speed; }

PlaybackState AnimationPlayer::GetState() const
{
  if ( m_queue.empty() )
  {
    return m_started ? PlaybackState::Finished : PlaybackState::Empty;
  }
  return m_paused ? PlaybackState::Paused : PlaybackState::Playing;
}

const std::vector<AnimationPlayer::Entry>& AnimationPlayer::GetQueue() const { return m_queue; }

float AnimationPlayer::GetTime() const { return static_cast<float>( m_time ); }

const std::vector<JointPose>& AnimationPlayer::GetPose() const { return m_pose; }

const Skeleton& AnimationPlayer::GetSkeleton() const { return *m_skeleton; }

void AnimationPlayer::StartNext()
{
  m_queue.erase( m_queue.begin() );
  m_time = 0.0;
  UpdatePose();
}

void AnimationPlayer::UpdatePose()
{
  if ( m_queue.empty() )
  {
    return;
  }
  if ( auto pose = m_queue.front().clip->Sample( static_cast<float>( m_time ), *m_skeleton ) )
  {
    m_pose = std::move( *pose );
  }
}
