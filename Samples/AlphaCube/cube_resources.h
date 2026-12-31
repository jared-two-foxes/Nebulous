#ifndef NEBULAE_ALPHACUBE_CUBE_RESOURCES_H_
#define NEBULAE_ALPHACUBE_CUBE_RESOURCES_H_

#include <Nebulae/Alpha/Buffer/HardwareBuffer.h>
#include <Nebulae/Alpha/InputLayout/InputLayout.h>
#include <Nebulae/Alpha/RenderStream/RenderStream.h>
#include <Nebulae/Alpha/RenderSystem/RenderSystem.h>
#include <Nebulae/Alpha/Shaders/HardwareShader.h>
#include <Nebulae/Alpha/Shaders/ParameterBlock.h>

#include <array>
#include <cstdint>
#include <optional>

namespace Nebulae
{

class Platform;

namespace AlphaCube
{

struct Vertex
{
  float x, y, z, w;
  float r, g, b, a;
};

constexpr std::size_t VertexCount = 24; ///< Four per face, so each face has its own colour.
constexpr std::size_t IndexCount = 36;

/// A cube from -1 to 1. Faces are ordered +Z, -Z, +X, -X, +Y, -Y and wind counter-clockwise seen from outside.
std::array<Vertex, VertexCount> CubeVertices();
std::array<std::uint16_t, IndexCount> CubeIndices();

/// Rotation in radians. Yaw turns about the Y axis, then pitch tilts about the screen's X axis.
struct Angles
{
  float yaw = 0.0f;
  float pitch = 0.0f;
};

/// Rotation speed of the fixed timestep mode: a quarter turn of yaw every 60 frames.
constexpr float RadiansPerFrame = 3.14159265358979f / 120.0f;

/// The rotation shown on a frame of the fixed timestep mode. Frame 0 is unrotated.
Angles FixedStepAngles( std::uint64_t frame );

/// The small near cube is drawn before the large far one, so only the depth test keeps it in front.
enum class Instance
{
  Near,
  Far,
};

/// Model, view and projection of an instance, for column vectors.
Matrix4 CubeTransform( Instance instance, const Angles& angles );

/// The colour multiplier of an instance. The far cube is dimmed to tell the two apart.
Vector4 CubeTint( Instance instance );

struct CubeResources
{
  HardwareShader* vertexShader = nullptr;
  HardwareShader* pixelShader = nullptr;
  HardwareBuffer* vertexBuffer = nullptr;
  HardwareBuffer* indexBuffer = nullptr;
  InputLayout* inputLayout = nullptr;

  // Prepared once. Each frame only writes new values.
  std::optional<ParameterLayout::Key<Matrix4>> transform;
  std::optional<ParameterLayout::Key<Vector4>> tint;
  std::optional<ParameterBlock> values;
  std::optional<ParameterBindings> bindings;
};

/// Declares the parameters and binds them to a linked program's uniforms.
/// @return false, leaving res unchanged, when the schema does not provide them.
bool PrepareParameters( const UniformDefinitionMap& schema, CubeResources& res );

/// Creates the shaders, buffers, input layout and parameters.
/// @return false, leaving res unchanged, when anything fails.
bool InitResources( RenderSystem* renderSystem, CubeResources& res );

/// Records both cubes at the given rotation.
/// @return nothing when the parameters are not prepared or cannot be written.
std::optional<RenderStream> BuildCubeStream( CubeResources& res, const Angles& angles, bool depthTest = true );

/// Exit codes of the alpha_cube executable. See Samples/AlphaCube/README.md.
enum AlphaCubeExit
{
  AC_OK = 0,
  AC_SETUP_FAILED = 1,
  AC_BAD_ARGUMENTS = 2,
  AC_QUIT_EARLY = 3,
};

/// The largest frame count accepted by `--frames`.
constexpr int MaxFrameLimit = 1000000;

/// Reads the sample's command line: nothing (interactive, frameLimit 0) or `--frames N`.
/// @return false, leaving frameLimit unchanged, for any other arguments.
bool ParseFrameLimit( int argc, const char* const* argv, int& frameLimit );

/// Runs the render loop until the platform asks to quit or, when frameLimit is positive, until that many frames have
/// been presented. A positive frameLimit rotates by FixedStepAngles. Otherwise the arrow keys rotate the cubes.
/// @return the number of frames presented.
std::uint64_t RunFrames( Platform* platform, RenderSystem* renderSystem, CubeResources& res, int frameLimit = 0 );

/// The exit code for a finished render loop.
AlphaCubeExit ExitCodeFor( int frameLimit, std::uint64_t framesPresented );

} // namespace AlphaCube
} // namespace Nebulae

#endif // NEBULAE_ALPHACUBE_CUBE_RESOURCES_H_
