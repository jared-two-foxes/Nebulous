#ifndef NEBULOUS_SAMPLES_BETAANIMATEDMESH_CONTROLS_H_
#define NEBULOUS_SAMPLES_BETAANIMATEDMESH_CONTROLS_H_

#include <Nebulae/Beta/Animation/AnimationPlayer.h>
#include <Nebulae/Common/Window/KeyCodes.h>

#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace Nebulae::BetaAnimatedMesh
{

/// What a key asks for.  Everything but SelectNextDoll acts on the selected doll.
struct Command
{
  enum class Type
  {
    QueueClip, ///< Adds the clip numbered `clip` to the end of the queue.
    Skip,
    RemoveLast,
    ToggleRepeat,
    Clear,
    TogglePause,
    Faster,
    Slower,
    SelectNextDoll
  };

  Type type;
  std::size_t clip = 0;
};

/** The command for a key press, if any.  Keys that type a character are known by codePoint, which is all that SDL
 *  reports for them, and the others by key.
 */
std::optional<Command> CommandForKey( KeyCode key, uint32 codePoint );

/** The two dolls' playback: each has its own queue, speed and pause over the same skeleton and clips. */
class Controls
{
public:
  static constexpr std::size_t DollCount = 2;
  static constexpr float SpeedStep = 0.25f;
  static constexpr float MaxSpeed = 3.0f;

  /** @return Nothing if there is no skeleton or no clip, or a clip does not fit the skeleton.  The first doll starts
   *  on the first clip and the second on the last, both repeating.
   */
  static std::optional<Controls> Create( std::shared_ptr<const Skeleton> skeleton,
                                         std::vector<std::shared_ptr<const AnimationClip>> clips );

  void Apply( const Command& command );
  void Advance( float seconds );

  std::size_t GetSelected() const;
  const AnimationPlayer& GetPlayer( std::size_t doll ) const;

  /** The status of one doll, a line at a time: its name, state and speed, the clip playing and its time, and what is
   *  queued after it.
   */
  std::vector<std::string> Describe( std::size_t doll ) const;

  /** The keys, a line at a time. */
  std::vector<std::string> Help() const;

private:
  Controls( std::vector<AnimationPlayer> players, std::vector<std::shared_ptr<const AnimationClip>> clips );

  std::vector<AnimationPlayer> m_players;
  std::vector<std::shared_ptr<const AnimationClip>> m_clips;
  std::size_t m_selected = 0;
};

} // namespace Nebulae::BetaAnimatedMesh

#endif // NEBULOUS_SAMPLES_BETAANIMATEDMESH_CONTROLS_H_
