#ifndef NEBULAE_BETA_ANIMATION_SKELETON_H_
#define NEBULAE_BETA_ANIMATION_SKELETON_H_

#include <Nebulae/Common/Common.h>

#include <optional>
#include <span>
#include <string>
#include <vector>

namespace Nebulae
{

/** A joint's placement relative to its parent: scale, then rotation, then translation. */
struct JointPose
{
  Vector4 translation{ 0.0f, 0.0f, 0.0f };
  Quaternion rotation{ 0.0f, 0.0f, 0.0f, 1.0f };
  Vector4 scale{ 1.0f, 1.0f, 1.0f };
};

/** The matrix that applies a pose to column vectors. */
Matrix4 ToMatrix( const JointPose& pose );

struct Joint
{
  std::string name;
  int parent = -1;                         ///< Index of the parent joint, or -1 for a root.
  JointPose referencePose;                 ///< Relative to the parent, used where a clip has no track.
  Matrix4 inverseBind = Matrix4::Identity; ///< Takes a vertex from model space to this joint's space when bound.
  Matrix4 offset = Matrix4::Identity;      ///< Fixed transform between the parent joint and this one.
};

/** A hierarchy of joints, in the order that vertex joint indices refer to them. */
class Skeleton
{
public:
  /** @return Nothing if there are no joints, a parent index is out of range or the parents form a loop. */
  static std::optional<Skeleton> Create( std::vector<Joint> joints );

  std::size_t GetJointCount() const;
  const Joint& GetJoint( std::size_t index ) const;

  /** The reference pose of every joint, each relative to its parent. */
  std::vector<JointPose> GetReferencePose() const;

  /** Converts parent-relative poses to transforms in model space.
   *
   *  @return
   *    One matrix per joint, or nothing if the number of poses is not the number of joints.
   */
  std::optional<std::vector<Matrix4>> ToModelSpace( std::span<const JointPose> localPose ) const;

private:
  Skeleton() = default;

  std::vector<Joint> m_joints;
  std::vector<std::size_t> m_order; ///< Every parent comes before its children.
}; // Skeleton

} // namespace Nebulae

#endif // NEBULAE_BETA_ANIMATION_SKELETON_H_
