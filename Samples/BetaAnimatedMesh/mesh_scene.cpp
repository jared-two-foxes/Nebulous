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
#include <Nebulae/Common/FileSystem/File.h>

#include <cstdio>
#include <string>

namespace Nebulae::BetaAnimatedMesh
{
namespace
{

std::shared_ptr<Material> MakeMaterial( RenderSystem& renderSystem, const char* vertexShaderFile,
                                        HardwareShader* pixelShader )
{
  HardwareShader* vertexShader = renderSystem.CreateShader( vertexShaderFile, VERTEX_SHADER );
  if ( !vertexShader || !vertexShader->IsLoaded() )
  {
    std::fprintf( stderr, "Failed to create %s.\n", vertexShaderFile );
    return nullptr;
  }

  auto material = std::make_shared<Material>( vertexShaderFile );
  Pass* pass = material->CreatePass();
  pass->SetVertexShader( vertexShader );
  pass->SetPixelShader( pixelShader );

  // Link the program so that its uniforms can be reflected.
  renderSystem.SetShaders( vertexShader, pixelShader );
  material->RefreshUniformSchemas( &renderSystem );
  if ( pass->GetUniformSchema().empty() )
  {
    std::fprintf( stderr, "Failed to reflect %s.\n", vertexShaderFile );
    return nullptr;
  }
  return material;
}

/** Adds every primitive of the model to mesh, skinned or not as the model says. */
bool FillMesh( RenderSystem& renderSystem, const GltfModel& model, const std::string& name,
               const std::shared_ptr<Material>& material, Mesh& mesh )
{
  std::vector<ParameterSnapshot> parameters;
  for ( std::size_t i = 0; i < model.materials.size(); ++i )
  {
    const GltfMaterial& source = model.materials[i];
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
      const Texture* texture = CreatePngTexture( renderSystem, name + "#" + std::to_string( i ), source.baseColorPng );
      if ( !baseTexture || !texture || !block->Set( *baseTexture, texture ) )
      {
        std::fprintf( stderr, "Failed to create a texture.\n" );
        return false;
      }
    }
    parameters.push_back( std::move( *block ).Snapshot() );
  }

  for ( const GltfPrimitive& primitive : model.primitives )
  {
    std::optional<std::size_t> added;
    if ( primitive.skin )
    {
      std::vector<MeshSkinWeights> skin( primitive.joints.size() );
      for ( std::size_t i = 0; i < skin.size(); ++i )
      {
        skin[i] = { primitive.joints[i], primitive.weights[i] };
      }
      added =
        mesh.AddSkinnedSubMesh( primitive.vertices, skin, primitive.indices, material, parameters[primitive.material] );
    }
    else
    {
      added = mesh.AddSubMesh( primitive.vertices, primitive.indices, material, parameters[primitive.material] );
    }
    if ( !added )
    {
      std::fprintf( stderr, "Failed to create a submesh of %s.\n", name.c_str() );
      return false;
    }
  }
  return true;
}

constexpr float DollX[Controls::DollCount] = { -1.25f, 0.5f };
constexpr int LineHeight = 20;

bool InitText( const std::shared_ptr<RenderSystem>& renderSystem, FileSystem& fileSystem, MeshScene& scene )
{
  const std::string name = "fonts/LiberationMono-Regular.ttf";
  const auto font = std::make_shared<Font>( name, 14 );
  scene.batcher = std::make_unique<SpriteBatch>( renderSystem );
  scene.text = std::make_unique<FontRenderer>( renderSystem, scene.batcher.get(), font );
  if ( !scene.batcher->Init() )
  {
    return false;
  }

  // The font measures its glyphs and the renderer draws them, each reading the file from the start.
  for ( const bool measure : { true, false } )
  {
    File* file = fileSystem.Open( "disk", name );
    if ( !file )
    {
      return false;
    }
    const bool read = measure ? font->Load( file ) : scene.text->Init( file );
    fileSystem.Close( file );
    if ( !read )
    {
      return false;
    }
  }
  return true;
}

} // namespace

bool InitScene( const std::shared_ptr<RenderSystem>& renderSystem, FileSystem& fileSystem, MeshScene& scene )
{
  HardwareShader* pixelShader = renderSystem->CreateShader( "lit_ps.glsl", PIXEL_SHADER );
  if ( !pixelShader || !pixelShader->IsLoaded() )
  {
    std::fprintf( stderr, "Failed to create the mesh shaders.\n" );
    return false;
  }
  const auto lit = MakeMaterial( *renderSystem, "lit_vs.glsl", pixelShader );
  const auto skinned = MakeMaterial( *renderSystem, "skinned_vs.glsl", pixelShader );
  if ( !lit || !skinned )
  {
    return false;
  }

  std::optional<GltfModel> character = LoadGltf( fileSystem, "character.gltf" );
  const std::optional<GltfModel> rocket = LoadGltf( fileSystem, "rocket.gltf" );
  if ( !character || !rocket || character->skins.empty() || character->skins[0].clips.empty() )
  {
    std::fprintf( stderr, "Failed to load the models.\n" );
    return false;
  }

  scene.doll = std::make_unique<Mesh>( renderSystem );
  scene.rocket = std::make_unique<Mesh>( renderSystem );
  if ( !FillMesh( *renderSystem, *character, "character.gltf", skinned, *scene.doll ) ||
       !FillMesh( *renderSystem, *rocket, "rocket.gltf", lit, *scene.rocket ) )
  {
    return false;
  }

  GltfSkin& skin = character->skins[0];
  std::vector<std::shared_ptr<const AnimationClip>> clips;
  for ( AnimationClip& clip : skin.clips )
  {
    clips.push_back( std::make_shared<const AnimationClip>( std::move( clip ) ) );
  }
  scene.controls =
    Controls::Create( std::make_shared<const Skeleton>( std::move( skin.skeleton ) ), std::move( clips ) );
  if ( !scene.controls )
  {
    std::fprintf( stderr, "Failed to start the animations.\n" );
    return false;
  }

  if ( !InitText( renderSystem, fileSystem, scene ) )
  {
    std::fprintf( stderr, "Failed to set up the text.\n" );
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
  DrawItemList items;
  for ( std::size_t doll = 0; doll < Controls::DollCount; ++doll )
  {
    // Both draws share the mesh's buffers; only the place and the palette differ.
    const AnimationPlayer& player = scene.controls->GetPlayer( doll );
    scene.doll->EmitDrawItems( items, MatrixMakeTranslation( DollX[doll], 0.0f, 0.0f ), 0,
                               MakeJointPalette( player.GetSkeleton(), player.GetPose() ) );
  }

  // Smaller, to the right of the dolls, and turning.
  const Matrix4 place( 0.55f, 0, 0, 1.95f, 0, 0.55f, 0, -0.55f, 0, 0, 0.55f, 0, 0, 0, 0, 1 );
  scene.rocket->EmitDrawItems( items, place * MatrixMakeRotation( angle, Vector4( 0.0f, 1.0f, 0.0f, 0.0f ) ) );

  StreamCompiler().Compile( items, &scene.camera, stream );
}

void DrawStatus( RenderSystem& renderSystem, MeshScene& scene )
{
  const Colour plain( 180, 180, 180, 255 );
  const Colour selected( 255, 220, 120, 255 );
  const auto write = [&]( int x, int y, const std::vector<std::string>& lines, const Colour& colour )
  {
    for ( const std::string& line : lines )
    {
      scene.text->RenderText( Point( x, y ), line, colour );
      y += LineHeight;
    }
  };

  // Text is blended over the scene, whatever its depth.
  renderSystem.SetBlendingState( true );
  renderSystem.SetDepthTest( false );
  for ( std::size_t doll = 0; doll < Controls::DollCount; ++doll )
  {
    write( 16 + static_cast<int>( doll ) * 392, 12, scene.controls->Describe( doll ),
           doll == scene.controls->GetSelected() ? selected : plain );
  }
  write( 16, 548, scene.controls->Help(), plain );
  scene.batcher->Draw();
  renderSystem.SetBlendingState( false );
  renderSystem.SetDepthTest( true );
}

} // namespace Nebulae::BetaAnimatedMesh
