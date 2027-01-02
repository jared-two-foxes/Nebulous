#include "mesh_scene.h"

#include <Nebulae/Alpha/RenderSystem/RenderSystem.h>
#include <Nebulae/Alpha/Shaders/HardwareShader.h>

#include <Nebulae/Beta/Material/Material.h>
#include <Nebulae/Beta/Material/Pass.h>
#include <Nebulae/Beta/RenderQueue/DrawItemList.h>
#include <Nebulae/Beta/RenderQueue/StreamCompiler.h>

#include <cmath>
#include <cstdio>

namespace Nebulae::BetaAnimatedMesh
{

TorusData BuildTorus( int segments, int sides )
{
  constexpr float Turn = 6.2831853f;

  // The first row and column are repeated at the end so that the texture coordinates can run from 0 to 1.
  TorusData torus;
  for ( int i = 0; i <= segments; ++i )
  {
    const float u = static_cast<float>( i ) / segments;
    const float ringCos = std::cos( u * Turn ), ringSin = std::sin( u * Turn );
    for ( int j = 0; j <= sides; ++j )
    {
      const float v = static_cast<float>( j ) / sides;
      const float tubeCos = std::cos( v * Turn ), tubeSin = std::sin( v * Turn );
      const float radius = RingRadius + TubeRadius * tubeCos;
      torus.vertices.push_back( { { radius * ringCos, radius * ringSin, TubeRadius * tubeSin },
                                  { tubeCos * ringCos, tubeCos * ringSin, tubeSin },
                                  { u, v } } );
    }
  }

  for ( int i = 0; i < segments; ++i )
  {
    for ( int j = 0; j < sides; ++j )
    {
      const auto first = static_cast<uint16>( i * ( sides + 1 ) + j );
      const auto next = static_cast<uint16>( first + sides + 1 );
      for ( const int index : { first + 0, next + 0, next + 1, next + 1, first + 1, first + 0 } )
      {
        torus.indices.push_back( static_cast<uint16>( index ) );
      }
    }
  }
  return torus;
}

bool InitScene( const std::shared_ptr<RenderSystem>& renderSystem, MeshScene& scene )
{
  HardwareShader* vertexShader = renderSystem->CreateShader( "lit_vs.glsl", VERTEX_SHADER );
  HardwareShader* pixelShader = renderSystem->CreateShader( "lit_ps.glsl", PIXEL_SHADER );
  if ( !vertexShader || !vertexShader->IsLoaded() || !pixelShader || !pixelShader->IsLoaded() )
  {
    std::fprintf( stderr, "Failed to create the mesh shaders.\n" );
    return false;
  }

  auto material = std::make_shared<Material>( "lit" );
  Pass* pass = material->CreatePass();
  pass->SetVertexShader( vertexShader );
  pass->SetPixelShader( pixelShader );

  // Link the program so that its uniforms can be reflected.
  renderSystem->SetShaders( vertexShader, pixelShader );
  material->RefreshUniformSchemas( renderSystem.get() );
  if ( pass->GetUniformSchema().empty() )
  {
    std::fprintf( stderr, "Failed to reflect the mesh shaders.\n" );
    return false;
  }

  const TorusData torus = BuildTorus( 48, 24 );
  scene.mesh = std::make_unique<Mesh>( renderSystem );
  if ( !scene.mesh->AddSubMesh( torus.vertices, torus.indices, std::move( material ) ) )
  {
    std::fprintf( stderr, "Failed to create the torus.\n" );
    return false;
  }

  scene.camera.LookAt( Vector4( 0.0f, 0.0f, 4.0f, 1.0f ), Vector4( 0.0f, 0.0f, 0.0f, 1.0f ),
                       Vector4( 0.0f, 1.0f, 0.0f, 0.0f ) );
  scene.camera.SetPerspective( 1.0471976f, 4.0f / 3.0f, 1.0f, 20.0f );
  renderSystem->SetClearColour( 0.0f, 0.0f, 0.0f, 1.0f );
  return true;
}

void BuildSceneStream( const MeshScene& scene, float angle, RenderStream& stream )
{
  const Matrix4 world = MatrixMakeRotation( angle, Vector4( 0.0f, 1.0f, 0.0f, 0.0f ) ) *
                        MatrixMakeRotation( angle * 0.5f, Vector4( 1.0f, 0.0f, 0.0f, 0.0f ) );
  DrawItemList items;
  scene.mesh->EmitDrawItems( items, world );
  StreamCompiler().Compile( items, &scene.camera, stream );
}

} // namespace Nebulae::BetaAnimatedMesh
