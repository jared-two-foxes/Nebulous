#ifndef NEBULAE_BETA_MESH_JOINTPALETTE_H_
#define NEBULAE_BETA_MESH_JOINTPALETTE_H_

#include <Nebulae/Common/Common.h>
#include <Nebulae/Beta/Animation/Skeleton.h>

#include <memory>
#include <span>
#include <vector>

namespace Nebulae
{

/// The most joints a skinned mesh can use.  Skinning shaders declare `uniform mat4 joints[60]`, which leaves room for
/// the other uniforms within the 1024 vertex components that OpenGL 3 guarantees.
constexpr std::size_t MaxSkinningJoints = 60;

/** The matrices that move bound vertices to a pose, one per joint.  Immutable, so one palette can be shared by every
 *  draw of an instance and stays as it was until the last of them has gone.
 */
using JointPalette = std::shared_ptr<const std::vector<Matrix4>>;

/** Combines a pose with the skeleton's inverse bind matrices.
 *
 *  @param localPose
 *    Each joint relative to its parent, as AnimationClip::Sample and AnimationPlayer give it.
 *  @return
 *    The palette, or nullptr if the pose does not fit the skeleton or it has more than MaxSkinningJoints joints.
 */
JointPalette MakeJointPalette( const Skeleton& skeleton, std::span<const JointPose> localPose );

} // namespace Nebulae

#endif // NEBULAE_BETA_MESH_JOINTPALETTE_H_
