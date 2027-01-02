#ifndef NEBULAE_BETA_ANIMATION_ANIMATIONCLIP_H_
#define NEBULAE_BETA_ANIMATION_ANIMATIONCLIP_H_

#include <Nebulae/Common/Common.h>
#include <Nebulae/Beta/Animation/Skeleton.h>

#include <optional>
#include <string>
#include <vector>

namespace Nebulae
{

enum class Interpolation
{
  Linear,
  Step
};

/** Values at increasing times, in seconds.  An empty track leaves the reference pose. */
template <typename T> struct Track
{
  std::vector<float> times;
  std::vector<T> values; ///< One per time.
  Interpolation interpolation = Interpolation::Linear;
};

struct JointTracks
{
  Track<Vector4> translation;
  Track<Quaternion> rotation;
  Track<Vector4> scale;
};

/** The movement of a skeleton's joints over time. */
class AnimationClip
{
public:
  /** Makes a clip with one set of tracks per joint.  Rotations are normalised.
   *
   *  @return
   *    Nothing if a track's times are not increasing from zero or later, do not match its values or run past the
   *    duration, or if a number is not finite or a rotation has no length.
   */
  static std::optional<AnimationClip> Create( std::string name, float duration, std::vector<JointTracks> joints );

  const std::string& GetName() const;
  float GetDuration() const;
  std::size_t GetJointCount() const;
  const JointTracks& GetTracks( std::size_t joint ) const;

  /** The parent-relative poses at a time, which is held within the keys of each track.
   *
   *  @return
   *    Nothing if the clip and skeleton have different numbers of joints.
   */
  std::optional<std::vector<JointPose>> Sample( float time, const Skeleton& skeleton ) const;

private:
  AnimationClip() = default;

  std::string m_name;
  float m_duration = 0.0f;
  std::vector<JointTracks> m_joints;
}; // AnimationClip

} // namespace Nebulae

#endif // NEBULAE_BETA_ANIMATION_ANIMATIONCLIP_H_
