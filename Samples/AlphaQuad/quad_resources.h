#ifndef NEBULAE_ALPHAQUAD_QUAD_RESOURCES_H_
#define NEBULAE_ALPHAQUAD_QUAD_RESOURCES_H_

#include <Nebulae/Alpha/Buffer/HardwareBuffer.h>
#include <Nebulae/Alpha/InputLayout/InputLayout.h>
#include <Nebulae/Alpha/InputLayout/VertexDeceleration.h>
#include <Nebulae/Alpha/RenderStream/RenderStream.h>
#include <Nebulae/Alpha/RenderSystem/RenderSystem.h>
#include <Nebulae/Alpha/Shaders/HardwareShader.h>
#include <Nebulae/Alpha/Shaders/UniformDefinition.h>
#include <Nebulae/Alpha/Texture/Texture.h>
#include <cstdint>
#include <cstdio>
#include <cstring>

namespace Nebulae
{

class Platform;

struct Vertex
{
  float x, y, z, w;
  float u, v;
};

struct QuadResources
{
  HardwareShader* vertexShader;
  HardwareShader* pixelShader;
  HardwareBuffer* vertexBuffer;
  InputLayout* inputLayout;
  Texture* texture;
  UniformDefinition<Texture*> uniformDef;
};

/// Initialises all rendering resources for the AlphaQuad sample.
/// On failure, the QuadResources struct is left in its original state (unchanged).
/// @return true if all resources were created successfully, false otherwise.
bool InitResources( RenderSystem* renderSystem, QuadResources& res );

/// Builds a render stream that draws a full-screen textured quad.
RenderStream BuildQuadStream( const QuadResources& res );

/// Exit codes of the alpha_quad executable. See Samples/AlphaQuad/README.md.
enum AlphaQuadExit
{
  AQ_OK = 0,
  AQ_SETUP_FAILED = 1,
  AQ_BAD_ARGUMENTS = 2,
  AQ_QUIT_EARLY = 3,
};

/// The largest frame count accepted by `--frames`.
constexpr int MaxFrameLimit = 1000000;

/// Reads the sample's command line: nothing (interactive, frameLimit 0) or `--frames N`.
/// @return false, leaving frameLimit unchanged, for any other arguments.
bool ParseFrameLimit( int argc, const char* const* argv, int& frameLimit );

/// Runs the render loop until the platform asks to quit or, when frameLimit is positive, until that many frames have
/// been presented.
/// @return the number of frames presented.
std::uint64_t RenderFrame( Platform* platform, RenderSystem* renderSystem, const RenderStream& stream,
                           int frameLimit = 0 );

/// The exit code for a finished render loop.
AlphaQuadExit ExitCodeFor( int frameLimit, std::uint64_t framesPresented );

} // namespace Nebulae

#endif // NEBULAE_ALPHAQUAD_QUAD_RESOURCES_H_
