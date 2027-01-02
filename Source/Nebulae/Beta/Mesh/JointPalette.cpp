#include "JointPalette.h"

using namespace Nebulae;


JointPalette Nebulae::MakeJointPalette( const Skeleton& skeleton, std::span<const JointPose> localPose )
{
  if ( skeleton.GetJointCount() > MaxSkinningJoints )
  {
    return nullptr;
  }
  auto matrices = skeleton.ToModelSpace( localPose );
  if ( !matrices )
  {
    return nullptr;
  }
  for ( std::size_t i = 0; i < matrices->size(); ++i )
  {
    ( *matrices )[i] = ( *matrices )[i] * skeleton.GetJoint( i ).inverseBind;
  }
  return std::make_shared<const std::vector<Matrix4>>( std::move( *matrices ) );
}
