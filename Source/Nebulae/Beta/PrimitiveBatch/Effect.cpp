#include "Effect.h"

#include <Nebulae/Alpha/RenderSystem/RenderSystem.h>
#include <Nebulae/Alpha/Shaders/UniformBinder.h>

#include <Nebulae/Beta/Overlay/ScreenDraw.h>

using Nebulae::Effect;


const Nebulae::HardwareShader* Effect::GetVertexShader() const { return m_pass.GetVertexShader(); }

const Nebulae::HardwareShader* Effect::GetPixleShader() const { return m_pass.GetPixelShader(); }


Effect::Effect()
{
  m_world.SetIdentity();
  m_view.SetIdentity();
  m_projection.SetIdentity();
}


void Effect::Init( RenderSystemPtr renderDevice )
{
  NE_ASSERT( !m_pass.GetVertexShader(), "Init called but vertex shader already exists." );
  NE_ASSERT( !m_pass.GetPixelShader(), "Init called but pixel shader already exists." );

  m_pass.SetVertexShader( renderDevice->CreateShader( "debug_vs.glsl", VERTEX_SHADER ) );
  m_pass.SetPixelShader( renderDevice->CreateShader( "debug_fs.glsl", PIXEL_SHADER ) );
  if ( !ReflectScreenPass( *renderDevice, m_pass ) )
  {
    NE_LOG_WARN( "Effect", "Failed to reflect the debug shaders; their uniforms will not be set." );
  }
}


void Effect::Draw( RenderSystemPtr renderDevice, HardwareBuffer* vertexBuffer, InputLayout* inputLayout,
                   std::size_t stride, std::size_t vertexCount, OperationType topology )
{
  UniformBinder uniforms;
  uniforms.Set( "world", m_world );
  uniforms.Set( "view", m_view );
  uniforms.Set( "projection", m_projection );

  m_stream.Clear();
  WriteScreenDraw( m_stream, m_pass, uniforms, vertexBuffer, inputLayout, stride, vertexCount, topology );
  renderDevice->ExecuteStream( m_stream );
}


void Effect::SetWorld( Matrix4 value ) { m_world = value; }


void Effect::SetView( Matrix4 value ) { m_view = value; }


void Effect::SetProjection( Matrix4 value ) { m_projection = value; }


void Effect::SetMatrices( Matrix4 world, Matrix4 view, Matrix4 projection )
{
  m_world = world;
  m_view = view;
  m_projection = projection;
}
