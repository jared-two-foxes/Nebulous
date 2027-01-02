#ifndef NEBULAE_BETA_PREFAB_PREFABFACTORY_H_
#define NEBULAE_BETA_PREFAB_PREFABFACTORY_H_

#include <Nebulae/Common/Common.h>
#include <Nebulae/Beta/Mesh/Mesh.h>

#include <optional>
#include <vector>

namespace Nebulae
{

// Forward Decleration
class Geometry;
class HardwareBuffer;
class Resource;
class RenderSystem;

class PlaneLoader
{
private:
  RenderSystem& m_renderDevice;
  int m_Rows;
  int m_Columns;
  float m_Width;
  float m_Depth;

public:
  PlaneLoader( RenderSystem& renderDevice );
  virtual ~PlaneLoader();

  Geometry* Create( float width, float depth, int rows = 2, int columns = 2 );

private:
  static void UpdateVertexBuffer( HardwareBuffer* vbuf, int rows, int columns, float dx, float dz );
  static void UpdateIndexBuffer( HardwareBuffer* ibuf, int rows, int columns );

}; // PlaneLoader

class CubeLoader
{
private:
  RenderSystem& m_renderDevice;
  int m_Rows;
  int m_Columns;
  int m_Slices;
  float m_Width;
  float m_Height;
  float m_Depth;

public:
  CubeLoader( RenderSystem& renderDevice );
  virtual ~CubeLoader();

  Geometry* Create( float width, float height, float depth, int rows = 2, int columns = 2, int slices = 2 );

private:
  static void UpdateVertexBuffer( HardwareBuffer* vbuf, int rows, int columns, int slices, float dx, float dy,
                                  float dz );
  static void UpdateIndexBuffer( HardwareBuffer* ibuf, int rows, int columns, int slices );

}; // CubeLoader

class SphereLoader
{
private:
  RenderSystem& m_renderSystem;

public:
  SphereLoader( RenderSystem& renderDevice );
  Geometry* Create();

}; // SphereLoader

/** Vertices and indices of a generated shape, ready for Mesh::AddSubMesh. */
struct MeshData
{
  std::vector<MeshVertex> vertices;
  std::vector<uint16> indices;
};

/** A torus around the Z axis, wound counter-clockwise seen from outside.  u runs around the ring and v around the tube.
 *
 *  @param ringRadius
 *    From the middle of the torus to the middle of its tube.
 *  @param segments
 *    Divisions around the ring, at least 3.
 *  @param sides
 *    Divisions around the tube, at least 3.
 *  @return
 *    Nothing if a radius is not positive, a count is too small or the vertices would not fit 16-bit indices.
 */
std::optional<MeshData> BuildTorus( float ringRadius, float tubeRadius, int segments, int sides );

} // namespace Nebulae

#endif // NEBULAE_BETA_PREFAB_PREFABFACTORY_H_