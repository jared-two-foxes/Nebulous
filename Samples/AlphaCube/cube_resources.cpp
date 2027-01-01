#include "cube_resources.h"

#include <Nebulae/Alpha/Alpha.h>
#include <Nebulae/Alpha/InputLayout/VertexDeceleration.h>
#include <Nebulae/Common/Platform/Platform.h>

#include <charconv>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace Nebulae::AlphaCube
{

namespace
{

constexpr float Aspect = 4.0f / 3.0f;
constexpr float NearPlane = 1.0f;
constexpr float FarPlane = 20.0f;

/// A 60 degree vertical field of view, looking down -Z.
Matrix4 Projection()
{
  const float f = std::sqrt( 3.0f );
  const float depth = NearPlane - FarPlane;
  return Matrix4( f / Aspect, 0, 0, 0,                                                   //
                  0, f, 0, 0,                                                            //
                  0, 0, ( FarPlane + NearPlane ) / depth, 2 * FarPlane * NearPlane / depth, //
                  0, 0, -1, 0 );
}

} // namespace

std::array<Vertex, VertexCount> CubeVertices()
{
  // Each face: its normal and two edge directions with u x v = normal, then its colour.
  struct Face
  {
    float n[3], u[3], v[3], colour[3];
  };
  constexpr Face faces[6] = {
    { { 0, 0, 1 }, { 1, 0, 0 }, { 0, 1, 0 }, { 1, 0, 0 } },   // +Z red
    { { 0, 0, -1 }, { -1, 0, 0 }, { 0, 1, 0 }, { 0, 1, 1 } }, // -Z cyan
    { { 1, 0, 0 }, { 0, 0, -1 }, { 0, 1, 0 }, { 0, 1, 0 } },  // +X green
    { { -1, 0, 0 }, { 0, 0, 1 }, { 0, 1, 0 }, { 1, 0, 1 } },  // -X magenta
    { { 0, 1, 0 }, { 1, 0, 0 }, { 0, 0, -1 }, { 0, 0, 1 } },  // +Y blue
    { { 0, -1, 0 }, { 1, 0, 0 }, { 0, 0, 1 }, { 1, 1, 0 } },  // -Y yellow
  };
  constexpr float corners[4][2] = { { -1, -1 }, { 1, -1 }, { 1, 1 }, { -1, 1 } };

  std::array<Vertex, VertexCount> vertices{};
  std::size_t next = 0;
  for ( const Face& face : faces )
  {
    for ( const auto& corner : corners )
    {
      float p[3];
      for ( int i = 0; i < 3; ++i )
      {
        p[i] = face.n[i] + corner[0] * face.u[i] + corner[1] * face.v[i];
      }
      vertices[next++] = { p[0], p[1], p[2], 1.0f, face.colour[0], face.colour[1], face.colour[2], 1.0f };
    }
  }
  return vertices;
}

std::array<std::uint16_t, IndexCount> CubeIndices()
{
  constexpr std::uint16_t quad[6] = { 0, 1, 2, 2, 3, 0 };
  std::array<std::uint16_t, IndexCount> indices{};
  for ( std::size_t i = 0; i < IndexCount; ++i )
  {
    indices[i] = static_cast<std::uint16_t>( ( i / 6 ) * 4 + quad[i % 6] );
  }
  return indices;
}

Angles FixedStepAngles( std::uint64_t frame )
{
  // Wrap at a full turn so long runs keep their precision.
  return { static_cast<float>( frame % 240 ) * RadiansPerFrame, 0.0f };
}

Matrix4 CubeTransform( Instance instance, const Angles& angles )
{
  const bool nearCube = instance == Instance::Near;
  const float size = nearCube ? 0.5f : 1.2f;
  const float distance = nearCube ? -3.0f : -6.0f;
  return Projection() * MatrixMakeTranslation( 0.0f, 0.0f, distance ) *
         MatrixMakeRotation( angles.pitch, Vector4( 1, 0, 0, 0 ) ) *
         MatrixMakeRotation( angles.yaw, Vector4( 0, 1, 0, 0 ) ) * MatrixMakeScale( size, size, size );
}

Vector4 CubeTint( Instance instance )
{
  const float level = instance == Instance::Near ? 1.0f : 0.6f;
  return Vector4( level, level, level, 1.0f );
}

bool PrepareParameters( const UniformDefinitionMap& schema, CubeResources& res )
{
  ParameterLayout layout;
  const auto transform = layout.Add<Matrix4>( "u_transform" );
  const auto tint = layout.Add<Vector4>( "u_tint" );
  auto values = ParameterBlock::Create( layout );
  auto bindings = ParameterBindings::Create( layout, schema );
  if ( !transform || !tint || !values || !bindings )
  {
    return false;
  }

  res.transform = transform;
  res.tint = tint;
  res.values = std::move( values );
  res.bindings = std::move( bindings );
  return true;
}

bool InitResources( RenderSystem* renderSystem, CubeResources& res )
{
  // The render system owns what it creates, so a failure only has to leave res alone.
  CubeResources tmp;

  tmp.vertexShader = renderSystem->CreateShader( "cube_vs.glsl", VERTEX_SHADER );
  tmp.pixelShader = renderSystem->CreateShader( "cube_ps.glsl", PIXEL_SHADER );
  if ( !tmp.vertexShader || !tmp.vertexShader->IsLoaded() || !tmp.pixelShader || !tmp.pixelShader->IsLoaded() )
  {
    std::fprintf( stderr, "Failed to create the cube shaders.\n" );
    return false;
  }

  auto vertices = CubeVertices();
  tmp.vertexBuffer = renderSystem->CreateBuffer( "CubeVertexBuffer", HBU_STATIC_WRITE_ONLY, sizeof( vertices ),
                                                 HBB_VERTEX, vertices.data() );
  auto indices = CubeIndices();
  tmp.indexBuffer = renderSystem->CreateBuffer( "CubeIndexBuffer", HBU_STATIC_WRITE_ONLY, sizeof( indices ),
                                                HBB_INDEX, indices.data() );
  if ( !tmp.vertexBuffer || !tmp.vertexBuffer->IsLoaded() || !tmp.indexBuffer || !tmp.indexBuffer->IsLoaded() )
  {
    std::fprintf( stderr, "Failed to create the cube buffers.\n" );
    return false;
  }

  VertexDeceleration vertexDecl( 2 );
  vertexDecl.AddElement( VET_FLOAT4, VES_POSITION, 0 );
  vertexDecl.AddElement( VET_FLOAT4, VES_DIFFUSE, 0 );
  tmp.inputLayout = renderSystem->CreateInputLayout( "CubeLayout", &vertexDecl, tmp.vertexShader );
  if ( !tmp.inputLayout || !tmp.inputLayout->IsLoaded() )
  {
    std::fprintf( stderr, "Failed to create the input layout.\n" );
    return false;
  }

  // Link the program so that its uniforms can be reflected.
  renderSystem->SetShaders( tmp.vertexShader, tmp.pixelShader );
  UniformDefinitionMap schema;
  if ( !renderSystem->ReflectProgramShaders( tmp.vertexShader, tmp.pixelShader, schema ) ||
       !PrepareParameters( schema, tmp ) )
  {
    std::fprintf( stderr, "Failed to bind the cube parameters.\n" );
    return false;
  }

  renderSystem->SetClearColour( 0.0f, 0.0f, 0.0f, 1.0f );
  res = std::move( tmp );
  return true;
}

std::optional<RenderStream> BuildCubeStream( CubeResources& res, const Angles& angles, bool depthTest )
{
  if ( !res.transform || !res.tint || !res.values || !res.bindings )
  {
    return std::nullopt;
  }

  RenderStream stream;

  PacketSetProgram program{};
  program.header.type = PT_SetProgram;
  program.vertexShader = res.vertexShader;
  program.fragmentShader = res.pixelShader;
  bool written = stream.Write( program );

  PacketSetGeometry geometry{};
  geometry.header.type = PT_SetGeometry;
  geometry.vertexBuffer = res.vertexBuffer;
  geometry.indexBuffer = res.indexBuffer;
  geometry.inputLayout = res.inputLayout;
  geometry.stride = sizeof( Vertex );
  geometry.offset = 0;
  geometry.topology = OT_TRIANGLES;
  written = stream.Write( geometry ) && written;

  PacketSetRenderState state{};
  state.header.type = PT_SetRenderState;
  state.blendingEnabled = false;
  state.depthTestEnabled = depthTest;
  state.applyClearColour = true;
  state.clearColourA = 1.0f;
  written = stream.Write( state ) && written;

  for ( const Instance instance : { Instance::Near, Instance::Far } )
  {
    written = res.values->Set( *res.transform, CubeTransform( instance, angles ) ) && written;
    written = res.values->Set( *res.tint, CubeTint( instance ) ) && written;
    written = res.bindings->Write( *res.values, stream ) && written;

    PacketDraw draw{};
    draw.header.type = PT_Draw;
    draw.indexed = true;
    draw.indexCount = IndexCount;
    written = stream.Write( draw ) && written;
  }

  if ( !written )
  {
    return std::nullopt;
  }
  return stream;
}

bool ParseFrameLimit( int argc, const char* const* argv, int& frameLimit )
{
  if ( argc <= 1 )
  {
    frameLimit = 0;
    return true;
  }
  if ( argc != 3 || std::strcmp( argv[1], "--frames" ) != 0 )
  {
    return false;
  }

  const char* first = argv[2];
  const char* last = first + std::strlen( first );
  int value = 0;
  const auto [end, error] = std::from_chars( first, last, value );
  if ( error != std::errc() || end != last || value < 1 || value > MaxFrameLimit )
  {
    return false;
  }

  frameLimit = value;
  return true;
}

std::uint64_t RunFrames( Platform* platform, RenderSystem* renderSystem, CubeResources& res, int frameLimit )
{
  using Clock = std::chrono::steady_clock;
  constexpr float radiansPerSecond = 1.5707963f;

  std::uint64_t frames = 0;
  Angles angles;
  auto previous = Clock::now();
  while ( ( frameLimit <= 0 || frames < static_cast<std::uint64_t>( frameLimit ) ) && !platform->ShouldExit() &&
          !platform->MessagePump() )
  {
    if ( frameLimit > 0 )
    {
      angles = FixedStepAngles( frames );
    }
    else
    {
      const auto now = Clock::now();
      const float step = radiansPerSecond * std::chrono::duration<float>( now - previous ).count();
      previous = now;
      const Keyboard& keyboard = platform->GetKeyboard();
      if ( keyboard.IsKeyDown( VKC_LEFT ) ) angles.yaw -= step;
      if ( keyboard.IsKeyDown( VKC_RIGHT ) ) angles.yaw += step;
      if ( keyboard.IsKeyDown( VKC_UP ) ) angles.pitch -= step;
      if ( keyboard.IsKeyDown( VKC_DOWN ) ) angles.pitch += step;
    }

    const auto stream = BuildCubeStream( res, angles );
    if ( !stream )
    {
      break;
    }
    renderSystem->Clear();
    renderSystem->ExecuteStream( *stream );
    renderSystem->SwapBuffers();
    ++frames;
  }
  return frames;
}

AlphaCubeExit ExitCodeFor( int frameLimit, std::uint64_t framesPresented )
{
  const bool quitEarly = frameLimit > 0 && framesPresented < static_cast<std::uint64_t>( frameLimit );
  return quitEarly ? AC_QUIT_EARLY : AC_OK;
}

} // namespace Nebulae::AlphaCube
