#include <Nebulae/Beta/Mesh/JointPalette.h>
#include "StreamCompiler.h"

#include <Nebulae/Beta/Camera/Camera.h>
#include <Nebulae/Beta/Material/Pass.h>
#include <Nebulae/Alpha/InputLayout/VertexDeceleration.h>

#include <Nebulae/Alpha/Shaders/ParameterBlock.h>

#include <map>
#include <limits>
#include <initializer_list>

namespace Nebulae
{
UniformProvider MakeCameraProvider( const Camera* camera )
{
  return [camera]( UniformBinder& binder ) {
    if ( camera )
    {
      binder.Set( "view", camera->GetViewMatrix() );
      binder.Set( "projection", camera->GetProjectionMatrix() );
    }
  };
}

namespace
{
struct Value
{
  UniformType type;
  std::uint16_t count = 0;
  // The block and binders survive until EmitValues copies the packet.
  std::span<const std::uint8_t> bytes;
  std::int32_t unit = 0;
  const Texture* texture = nullptr;
  bool sampler = false;
};

using Values = std::map<std::string, Value>;
Values Resolve( const ParameterBlock* parameters, const std::vector<Matrix4>* jointPalette,
                std::initializer_list<const UniformBinder*> scopes, const UniformDefinitionMap& schema )
{
  Values values;
  // GL may reflect an array by its first element. Key every override by the reflected name.
  const auto apply = [&]( const std::string& name, Value value )
  {
    const auto def = FindUniformDefinition( schema, name );
    if ( def == schema.end() || def->second.type != value.type || def->second.arraySize < value.count )
      return;

    // A partial upload leaves the previous draw's tail in GL. Keep the complete lower scope.
    auto& current = values[def->first];
    if ( value.count >= current.count )
      current = value;
  };

  if ( parameters )
  {
    std::int32_t nextUnit = 0;
    parameters->Visit( [&]( const ParameterBlock::View& value )
    {
      if ( value.type == UT_SAMPLER2D )
      {
        const auto unit = nextUnit++;
        if ( const auto texture = ParameterBindings::ReadTexture( value ) )
          apply( value.name, { value.type, value.count, {}, unit, *texture, true } );
      }
      else
        apply( value.name, { value.type, value.count, value.bytes } );
    } );
  }
  // A palette longer than the shader's array is refused by apply, as any other array would be.
  static_assert( sizeof( Matrix4 ) == GetUniformPayloadBytes( UT_MATRIX_4X4, 1 ) );
  if ( jointPalette && !jointPalette->empty() && jointPalette->size() <= MaxSkinningJoints )
  {
    apply( "joints", { UT_MATRIX_4X4, static_cast<std::uint16_t>( jointPalette->size() ),
                       { reinterpret_cast<const std::uint8_t*>( jointPalette->data() ),
                         jointPalette->size() * sizeof( Matrix4 ) } } );
  }

  for ( const auto* scope : scopes )
  {
    for ( const auto& binding : scope->GetBindings() )
    {
      apply( binding.name, { binding.type, binding.arraySize, binding.payload } );
    }
    for ( const auto& binding : scope->GetSamplerBindings() )
    {
      auto def = schema.find( binding.name );
      if ( def != schema.end() )
      {
        Value value{};
        value.type = def->second.type;
        value.count = 1;
        value.unit = binding.unit;
        value.texture = binding.tex;
        value.sampler = true;
        values[binding.name] = std::move( value );
      }
    }
  }
  return values;
}

void EmitValues( const Values& values, const UniformDefinitionMap& schema, RenderStream& stream )
{
  for ( const auto& [name, value] : values )
  {
    const auto& definition = schema.at( name );
    if ( !definition.IsValid() || definition.logicalIndex > static_cast<std::size_t>( std::numeric_limits<std::int32_t>::max() ) )
    {
      continue;
    }
    const auto location = static_cast<std::int32_t>( definition.logicalIndex );
    if ( value.sampler )
    {
      PacketSetSampler packet{};
      packet.header.type = PT_SetSampler;
      packet.write = { location, value.unit, value.texture };
      stream.Write( packet );
    }
    else
    {
      PacketSetUniform packet{};
      packet.header.type = PT_SetUniform;
      packet.write = { location, value.type, value.count, static_cast<std::uint16_t>( value.bytes.size() ) };
      stream.WritePayload( packet, value.bytes.data(), value.bytes.size() );
    }
  }
}
} // namespace

void StreamCompiler::Compile( RenderQueue& items, const Camera* camera, RenderStream& stream )
{
  stream.Clear();
  items.Sort();
  UniformBinder scene;
  MakeCameraProvider( camera )( scene );

  for ( std::size_t i = 0; i < items.Size(); ++i )
  {
    const DrawItem& item = items[i];
    if ( !item.IsDrawable() )
    {
      continue;
    }
    UniformBinder nodeScope;
    if ( item.world )
    {
      nodeScope.Set( "world", *item.world );
    }
    PacketSetProgram program{};
    program.header.type = PT_SetProgram;
    program.vertexShader = item.pass->GetVertexShader();
    program.fragmentShader = item.pass->GetPixelShader();
    stream.Write( program );

    const auto& schema = item.pass->GetUniformSchema();
    EmitValues( Resolve( item.parameters.get(), item.jointPalette.get(), { &scene, &nodeScope, &item.uniforms }, schema ), schema, stream );

    PacketSetGeometry geometry{};
    geometry.header.type = PT_SetGeometry;
    geometry.inputLayout = item.inputLayout;
    geometry.vertexBuffer = item.geometry.m_vertexBuffer;
    geometry.indexBuffer = item.geometry.m_indexBuffer;
    geometry.stride = item.geometry.m_vertexDeceleration ? item.geometry.m_vertexDeceleration->GetVertexSize() : 0;
    geometry.topology = item.geometry.m_primitiveTopology;
    stream.Write( geometry );

    PacketSetRenderState state{};
    state.header.type = PT_SetRenderState;
    const bool transparent = item.pass->GetBlendState().isTransparent;
    state.blendingEnabled = transparent;
    state.depthTestEnabled = true;
    // Transparent passes test against opaque depth but must not occlude later blended draws.
    state.depthWriteDisabled = transparent;
    stream.Write( state );

    PacketDraw draw{};
    draw.header.type = PT_Draw;
    draw.indexed = item.geometry.m_indexBuffer != nullptr;
    if ( draw.indexed )
    {
      draw.indexCount = item.geometry.m_indexCount;
    }
    else
    {
      draw.vertexCount = item.geometry.m_vertexCount;
    }
    stream.Write( draw );
  }
}
} // namespace Nebulae
