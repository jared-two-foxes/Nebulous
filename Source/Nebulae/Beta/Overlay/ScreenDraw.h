#ifndef NEBULAE_BETA_OVERLAY_SCREENDRAW_H_
#define NEBULAE_BETA_OVERLAY_SCREENDRAW_H_

#include <Nebulae/Common/Common.h>

#include <Nebulae/Alpha/RenderStream/RenderStream.h>
#include <Nebulae/Alpha/RenderSystem/OperationType.h>
#include <Nebulae/Alpha/Shaders/UniformBinder.h>

#include <cstddef>

namespace Nebulae
{

class HardwareBuffer;
class InputLayout;
class Pass;
class RenderSystem;

/// Links a screen-space pass and stores its uniform locations on it. Call once, when the pass is set up:
/// WriteScreenDraw() can only set the uniforms recorded here.
bool ReflectScreenPass( RenderSystem& renderSystem, Pass& pass );

/// Orthographic projection in window pixels, with the origin in the bottom left corner.
Matrix4 MakeScreenProjection( int width, int height );

/// Appends one non-indexed draw, of a triangle list unless \a topology says otherwise: program, uniforms, geometry and draw. It writes no render state
/// packet, so blending, depth and scissor stay as the caller left them. Bindings that the pass does not declare, or
/// declares with another type, are skipped. The geometry is left unchanged if the buffer or layout is null.
void WriteScreenDraw( RenderStream& stream, const Pass& pass, const UniformBinder& uniforms,
                      HardwareBuffer* vertexBuffer, InputLayout* inputLayout, std::size_t stride,
                      std::size_t vertexCount, OperationType topology = OT_TRIANGLES );

} // namespace Nebulae

#endif // NEBULAE_BETA_OVERLAY_SCREENDRAW_H_
