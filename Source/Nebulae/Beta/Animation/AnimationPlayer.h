#ifndef NEBULAE_BETA_ANIMATION_ANIMATIONPLAYER_H_
#define NEBULAE_BETA_ANIMATION_ANIMATIONPLAYER_H_

#include <Nebulae/Common/Common.h>
#include <Nebulae/Beta/Animation/AnimationClip.h>
#include <Nebulae/Beta/Animation/Skeleton.h>

#include <memory>
#include <optional>
#include <vector>

namespace Nebulae
{

enum class PlaybackState
{
  Empty, ///< Nothing has been queued; the pose is the reference pose.
  Playing,
  Paused,
  Finished ///< The queue has run out; the last pose is held.
};

/** Plays a queue of clips on one instance of a skeleton.  The skeleton and clips are only read, so any number of
 *  players can share them.  Time moves only when Advance is called.
 */
class AnimationPlayer
{
public:
  using EntryId = uint32;

  /// A play count that repeats until the entry is skipped or removed.
  static constexpr uint32 Forever = 0;

  struct Entry
  {
    EntryId id = 0;
    std::shared_ptr<const AnimationClip> clip;
    uint32 plays = 1; ///< Plays left, counting the one under way, or Forever.
  };

  /** @return Nothing if there is no skeleton. */
  static std::optional<AnimationPlayer> Create( std::shared_ptr<const Skeleton> skeleton );

  /** Adds a clip to the end of the queue.  If the queue was empty it starts at once, unless paused.
   *
   *  @return
   *    A handle to the entry, or nothing if there is no clip or it is for a different number of joints.
   */
  std::optional<EntryId> Queue( std::shared_ptr<const AnimationClip> clip, uint32 plays = 1 );

  /** Takes an entry out.  Removing the one playing starts the next. */
  bool Remove( EntryId id );

  /** Changes how many more times an entry plays. */
  bool SetPlays( EntryId id, uint32 plays );

  /** Ends the entry playing, whatever plays it has left, and starts the next. */
  bool Skip();

  /** Empties the queue, holding the current pose. */
  void Clear();

  /** Moves playback on.  Time left over from a clip carries into the next.  Ignored while paused, and for a time that
   *  is negative or not finite.
   */
  void Advance( float seconds );

  void Pause();
  void Resume();

  /** Scales the time given to Advance.  @return False, changing nothing, if negative or not finite. */
  bool SetSpeed( float speed );
  float GetSpeed() const;

  PlaybackState GetState() const;

  /** The entry playing first, then those waiting. */
  const std::vector<Entry>& GetQueue() const;

  /** Seconds into the current play of the first entry; zero when the queue is empty. */
  float GetTime() const;

  /** Each joint's pose relative to its parent; Skeleton::ToModelSpace places them. */
  const std::vector<JointPose>& GetPose() const;

  const Skeleton& GetSkeleton() const;

private:
  explicit AnimationPlayer( std::shared_ptr<const Skeleton> skeleton );

  /// Removes the first entry and starts the next at its beginning.
  void StartNext();
  /// Samples the first entry, leaving the pose as it is if there is none.
  void UpdatePose();

  std::shared_ptr<const Skeleton> m_skeleton;
  std::vector<Entry> m_queue;
  std::vector<JointPose> m_pose;
  double m_time = 0.0;
  float m_speed = 1.0f;
  EntryId m_nextId = 1;
  bool m_paused = false;
  bool m_started = false; ///< Whether anything has ever been queued.
}; // AnimationPlayer

} // namespace Nebulae

#endif // NEBULAE_BETA_ANIMATION_ANIMATIONPLAYER_H_
