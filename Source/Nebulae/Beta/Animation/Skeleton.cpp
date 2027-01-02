#include "Skeleton.h"

using namespace Nebulae;


Matrix4 Nebulae::ToMatrix( const JointPose& pose )
{
  const Vector4& q = pose.rotation.m_vec;
  const Vector4& s = pose.scale;
  const Vector4& t = pose.translation;
  return Matrix4( ( 1 - 2 * ( q.y * q.y + q.z * q.z ) ) * s.x, 2 * ( q.x * q.y - q.z * q.w ) * s.y,
                  2 * ( q.x * q.z + q.y * q.w ) * s.z, t.x, //
                  2 * ( q.x * q.y + q.z * q.w ) * s.x, ( 1 - 2 * ( q.x * q.x + q.z * q.z ) ) * s.y,
                  2 * ( q.y * q.z - q.x * q.w ) * s.z, t.y, //
                  2 * ( q.x * q.z - q.y * q.w ) * s.x, 2 * ( q.y * q.z + q.x * q.w ) * s.y,
                  ( 1 - 2 * ( q.x * q.x + q.y * q.y ) ) * s.z, t.z, //
                  0, 0, 0, 1 );
}

std::optional<Skeleton> Skeleton::Create( std::vector<Joint> joints )
{
  const int count = static_cast<int>( joints.size() );
  if ( joints.empty() )
  {
    return std::nullopt;
  }

  std::vector<std::vector<std::size_t>> children( joints.size() );
  Skeleton skeleton;
  for ( std::size_t i = 0; i < joints.size(); ++i )
  {
    const int parent = joints[i].parent;
    if ( parent < -1 || parent >= count )
    {
      return std::nullopt;
    }
    if ( parent == -1 )
    {
      skeleton.m_order.push_back( i );
    }
    else
    {
      children[parent].push_back( i );
    }
  }

  // Walking down from the roots puts parents first.  Joints in a loop are never reached.
  for ( std::size_t next = 0; next < skeleton.m_order.size(); ++next )
  {
    const auto& below = children[skeleton.m_order[next]];
    skeleton.m_order.insert( skeleton.m_order.end(), below.begin(), below.end() );
  }
  if ( skeleton.m_order.size() != joints.size() )
  {
    return std::nullopt;
  }

  skeleton.m_joints = std::move( joints );
  return skeleton;
}

std::size_t Skeleton::GetJointCount() const { return m_joints.size(); }

const Joint& Skeleton::GetJoint( std::size_t index ) const { return m_joints[index]; }

std::vector<JointPose> Skeleton::GetReferencePose() const
{
  std::vector<JointPose> pose;
  pose.reserve( m_joints.size() );
  for ( const Joint& joint : m_joints )
  {
    pose.push_back( joint.referencePose );
  }
  return pose;
}

std::optional<std::vector<Matrix4>> Skeleton::ToModelSpace( std::span<const JointPose> localPose ) const
{
  if ( localPose.size() != m_joints.size() )
  {
    return std::nullopt;
  }
  std::vector<Matrix4> model( m_joints.size(), Matrix4::Identity );
  for ( const std::size_t i : m_order )
  {
    const Matrix4 local = m_joints[i].offset * ToMatrix( localPose[i] );
    const int parent = m_joints[i].parent;
    model[i] = parent == -1 ? local : model[parent] * local;
  }
  return model;
}
