#include "mesh_scene.h"

#include <Nebulae/Alpha/RenderSystem/RenderSystem.h>
#include <Nebulae/Alpha/Shaders/HardwareShader.h>
#include <Nebulae/Alpha/Shaders/ParameterBlock.h>

#include <Nebulae/Beta/Material/Material.h>
#include <Nebulae/Beta/Material/Pass.h>
#include <Nebulae/Beta/Mesh/GltfModel.h>
#include <Nebulae/Beta/Mesh/GltfTexture.h>
#include <Nebulae/Beta/RenderQueue/DrawItemList.h>
#include <Nebulae/Beta/RenderQueue/StreamCompiler.h>

#include <cstdio>
#include <string>

namespace Nebulae::BetaAnimatedMesh
{

bool InitScene( const std::shared_ptr<RenderSystem>& renderSystem, FileSystem& fileSystem, MeshScene& scene )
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

  const std::optional<GltfModel> model = LoadGltf( fileSystem, "rocket.gltf" );
  if ( !model )
  {
    std::fprintf( stderr, "Failed to load rocket.gltf.\n" );
    return false;
  }

  std::vector<ParameterSnapshot> parameters;
  for ( std::size_t i = 0; i < model->materials.size(); ++i )
  {
    const GltfMaterial& source = model->materials[i];
    const bool hasTexture = !source.baseColorPng.empty();

    // Untextured materials leave the sampler out, as a null texture cannot be bound.
    ParameterLayout layout;
    const auto baseColor = layout.Add<Vector4>( "baseColor" );
    const auto textured = layout.Add<float>( "textured" );
    const auto baseTexture = hasTexture ? layout.Add<Texture*>( "baseTexture" ) : std::nullopt;
    auto block = ParameterBlock::Create( layout );
    const float* c = source.baseColor.data();
    if ( !block || !baseColor || !textured || !block->Set( *baseColor, Vector4( c[0], c[1], c[2], c[3] ) ) ||
         !block->Set( *textured, hasTexture ? 1.0f : 0.0f ) )
    {
      return false;
    }
    if ( hasTexture )
    {
      const Texture* texture =
        CreatePngTexture( *renderSystem, "rocket.gltf#" + std::to_string( i ), source.baseColorPng );
      if ( !baseTexture || !texture || !block->Set( *baseTexture, texture ) )
      {
        std::fprintf( stderr, "Failed to create a texture.\n" );
        return false;
      }
    }
    parameters.push_back( std::move( *block ).Snapshot() );
  }

  scene.mesh = std::make_unique<Mesh>( renderSystem );
  for ( const GltfPrimitive& primitive : model->primitives )
  {
    if ( !scene.mesh->AddSubMesh( primitive.vertices, primitive.indices, material, parameters[primitive.material] ) )
    {
      std::fprintf( stderr, "Failed to create a submesh.\n" );
      return false;
    }
  }
  scene.camera.LookAt( Vector4( 0.0f, 0.0f, 4.0f, 1.0f ), Vector4( 0.0f, 0.0f, 0.0f, 1.0f ),
                       Vector4( 0.0f, 1.0f, 0.0f, 0.0f ) );
  scene.camera.SetPerspective( 1.0471976f, 4.0f / 3.0f, 1.0f, 20.0f );
  renderSystem->SetClearColour( 0.0f, 0.0f, 0.0f, 1.0f );
  return true;
}

void BuildSceneStream( const MeshScene& scene, float angle, RenderStream& stream )
{
  const Matrix4 world = MatrixMakeRotation( angle, Vector4( 0.0f, 1.0f, 0.0f, 0.0f ) );
  DrawItemList items;
  scene.mesh->EmitDrawItems( items, world );
  StreamCompiler().Compile( items, &scene.camera, stream );
}

} // namespace Nebulae::BetaAnimatedMesh
