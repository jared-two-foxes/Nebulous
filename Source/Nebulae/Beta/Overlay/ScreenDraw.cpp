#include "ScreenDraw.h"

#include <Nebulae/Alpha/RenderSystem/RenderSystem.h>
#include <Nebulae/Alpha/Shaders/UniformLookup.h>

#include <Nebulae/Beta/Material/Pass.h>

namespace Nebulae
{

bool ReflectScreenPass( RenderSystem& renderSystem, Pass& pass )
{
  HardwareShader* vertexShader = pass.GetVertexShader();
  HardwareShader* pixelShader = pass.GetPixelShader();
  if ( !vertexShader || !pixelShader )
  {
    return false;
  }

  // The backend links a program the first time it is bound, and only a linked program can be reflected.
  renderSystem.SetShaders( vertexShader, pixelShader );

  UniformDefinitionMap schema;
  if ( !renderSystem.ReflectProgramShaders( vertexShader, pixelShader, schema ) )
  {
    return false;
  }

  pass.SetUniformSchema( schema );
  return true;
}

Matrix4 MakeScreenProjection( int width, int height )
{
  Matrix4 projection;
  projection.MakeOrthoMatrix( 0.0f, static_cast<Real>( width ), 0.0f, static_cast<Real>( height ), 0.001f, 1000.0f );
  return projection;
}

void WriteScreenDraw( RenderStream& stream, const Pass& pass, const UniformBinder& uniforms,
                      HardwareBuffer* vertexBuffer, InputLayout* inputLayout, std::size_t stride,
                      std::size_t vertexCount, OperationType topology )
{
  PacketSetProgram program{};
  program.header.type = PT_SetProgram;
  program.vertexShader = pass.GetVertexShader();
  program.fragmentShader = pass.GetPixelShader();
  stream.Write( program );

  const UniformDefinitionMap& schema = pass.GetUniformSchema();
  for ( const auto& binding : uniforms.GetBindings() )
  {
    const auto definition = FindUniformDefinition( schema, binding.name );
    if ( definition == schema.end() || !definition->second.IsValid() || definition->second.type != binding.type )
    {
      continue;
    }

    PacketSetUniform packet{};
    packet.header.type = PT_SetUniform;
    packet.write = { static_cast<std::int32_t>( definition->second.logicalIndex ), binding.type, binding.arraySize,
                     static_cast<std::uint16_t>( binding.payload.size() ) };
    stream.WritePayload( packet, binding.payload.data(), binding.payload.size() );
  }

  for ( const auto& binding : uniforms.GetSamplerBindings() )
  {
    const auto definition = FindUniformDefinition( schema, binding.name );
    if ( definition == schema.end() || !definition->second.IsValid() || binding.tex == nullptr )
    {
      continue;
    }

    PacketSetSampler packet{};
    packet.header.type = PT_SetSampler;
    packet.write = { static_cast<std::int32_t>( definition->second.logicalIndex ), binding.unit, binding.tex };
    stream.Write( packet );
  }

  if ( vertexBuffer && inputLayout )
  {
    PacketSetGeometry geometry{};
    geometry.header.type = PT_SetGeometry;
    geometry.vertexBuffer = vertexBuffer;
    geometry.inputLayout = inputLayout;
    geometry.stride = stride;
    geometry.topology = topology;
    stream.Write( geometry );
  }

  PacketDraw draw{};
  draw.header.type = PT_Draw;
  draw.vertexCount = vertexCount;
  stream.Write( draw );
}

} // namespace Nebulae
