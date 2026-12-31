#include <Nebulae/Beta/RenderQueue/StreamCompiler.h>
#include <Nebulae/Alpha/Shaders/ParameterBlock.h>
#include <Nebulae/Beta/Material/Material.h>
#include <Nebulae/Beta/Scene/SceneObject.h>
#include <Nebulae/Beta/Scene/Geometry.h>
#include <Nebulae/Beta/Scene/SceneNode.h>
#include <Nebulae/Beta/Scene/SceneGraph.h>
#include <Nebulae/Alpha/Buffer/HardwareBuffer.h>
#include <Nebulae/Alpha/InputLayout/InputLayout.h>

#include "gtest/gtest.h"
#include <cstring>
#include <vector>

using namespace Nebulae;

namespace
{
struct Drawable
{
  HardwareBuffer buffer{ "vb", nullptr };
  InputLayout layout{ "layout", nullptr };
  Geometry geometry;

  Drawable()
  {
    geometry.m_vertexBuffer = &buffer;
    geometry.m_vertexCount = 3;
  }

  void Attach( SceneObject& object, std::size_t slot = 0 )
  {
    object.SetSlotGeometry( slot, std::make_unique<Geometry>( geometry ) );
    object.SetSlotInputLayout( slot, &layout );
  }
};

std::vector<PacketHeader> Headers( const RenderStream& stream )
{
  std::vector<PacketHeader> headers;
  for ( std::size_t offset = 0; offset < stream.Size(); )
  {
    PacketHeader header;
    std::memcpy( &header, stream.Data() + offset, sizeof( header ) );
    EXPECT_GT( header.size, 0 );
    if ( !header.size ) break;
    headers.push_back( header );
    offset += header.size;
  }
  return headers;
}

std::size_t CountPackets( const RenderStream& stream, PacketType type )
{
  std::size_t result = 0;
  for ( const auto& header : Headers( stream ) ) result += header.type == type;
  return result;
}

UniformDefinitionMap Schema()
{
  UniformDefinitionMap schema;
  UniformDefinitionBase def;
  def.type = UT_FLOAT1;
  def.logicalIndex = 3;
  schema["value"] = def;
  return schema;
}

float LastUniform( const RenderStream& stream )
{
  float value = 0;
  for ( std::size_t offset = 0; offset < stream.Size(); )
  {
    PacketHeader header;
    std::memcpy( &header, stream.Data() + offset, sizeof( header ) );
    if ( header.type == PT_SetUniform )
      std::memcpy( &value, stream.Data() + offset + sizeof( PacketSetUniform ), sizeof( value ) );
    offset += header.size;
  }
  return value;
}
} // namespace

TEST( StreamCompiler, EmitsCompleteStateForEveryDraw )
{
  Material material( "same" );
  auto* pass = material.CreatePass();
  pass->SetUniformSchema( Schema() );
  SceneObject object( nullptr );
  object.AddSlot( &material );
  Drawable drawable;
  drawable.Attach( object );
  object.AddProvider( "value", []( UniformBinder& b ) { b.Set( "value", 1.0f ); } );
  DrawItemList items;
  object.EmitDrawItems( items, 0, 0 );
  items.Add( items[0] );
  RenderStream stream;
  StreamCompiler compiler;
  compiler.Compile( items, nullptr, stream );
  EXPECT_EQ( 2u, CountPackets( stream, PT_Draw ) );
  EXPECT_EQ( 2u, CountPackets( stream, PT_SetProgram ) );
  EXPECT_EQ( 2u, CountPackets( stream, PT_SetUniform ) );
  EXPECT_EQ( 2u, CountPackets( stream, PT_SetGeometry ) );
  EXPECT_EQ( 2u, CountPackets( stream, PT_SetRenderState ) );
}

TEST( StreamCompiler, ResolvesProvidersAtSubmission )
{
  Material material( "dynamic" );
  material.CreatePass()->SetUniformSchema( Schema() );
  SceneObject object( nullptr );
  object.AddSlot( &material );
  Drawable drawable;
  drawable.Attach( object );
  int invocation = 0;
  object.AddProvider( "value", [&invocation]( UniformBinder& b ) { b.Set( "value", static_cast<float>( ++invocation ) ); } );
  DrawItemList items;
  object.EmitDrawItems( items, 0, 0 );
  object.EmitDrawItems( items, 0, 0 );
  EXPECT_EQ( 2, invocation );

  RenderStream stream;
  StreamCompiler compiler;
  compiler.Compile( items, nullptr, stream );
  EXPECT_EQ( 2, invocation );
  EXPECT_EQ( 2u, CountPackets( stream, PT_SetUniform ) );
  EXPECT_FLOAT_EQ( 2.0f, LastUniform( stream ) );
}

TEST( StreamCompiler, ProgramSwitchRebindsGeometryAndDeeperScopeWins )
{
  Material material( "switch" );
  auto* first = material.CreatePass();
  auto* second = material.CreatePass();
  first->SetUniformSchema( Schema() );
  second->SetUniformSchema( Schema() );
  // Identity is only compared by the compiler; no shader is dereferenced.
  second->SetVertexShader( reinterpret_cast<HardwareShader*>( 1 ) );
  SceneObject object( nullptr );
  object.AddSlot( &material );
  Drawable drawable;
  drawable.Attach( object );
  object.AddProvider( "override", []( UniformBinder& b ) { b.Set( "value", 7.0f ); } );
  DrawItemList items;
  object.EmitDrawItems( items, 0, 0 );
  RenderStream stream;
  StreamCompiler compiler;
  compiler.Compile( items, nullptr, stream );
  EXPECT_EQ( 2u, CountPackets( stream, PT_Draw ) );
  EXPECT_EQ( 2u, CountPackets( stream, PT_SetProgram ) );
  EXPECT_EQ( 2u, CountPackets( stream, PT_SetUniform ) );
  EXPECT_EQ( 2u, CountPackets( stream, PT_SetGeometry ) );
  EXPECT_FLOAT_EQ( 7.0f, LastUniform( stream ) );
}

TEST( StreamCompiler, ObjectScopeOverridesEarlierObject )
{
  Material material( "override" );
  material.CreatePass()->SetUniformSchema( Schema() );
  SceneObject first( nullptr ), second( nullptr );
  first.AddSlot( &material );
  second.AddSlot( &material );
  Drawable drawable;
  drawable.Attach( first );
  drawable.Attach( second );
  first.AddProvider( "value", []( UniformBinder& b ) { b.Set( "value", 1.0f ); } );
  second.AddProvider( "value", []( UniformBinder& b ) { b.Set( "value", 2.0f ); } );
  DrawItemList items;
  first.EmitDrawItems( items, 0, 0 );
  second.EmitDrawItems( items, 0, 0 );
  RenderStream stream;
  StreamCompiler compiler;
  compiler.Compile( items, nullptr, stream );
  EXPECT_EQ( 2u, CountPackets( stream, PT_SetUniform ) );
  EXPECT_FLOAT_EQ( 2.0f, LastUniform( stream ) );
}

TEST( StreamCompiler, ObjectScopeOverridesNodeWorld )
{
  Material material( "scope" );
  UniformDefinitionMap schema;
  UniformDefinitionBase def;
  def.type = UT_MATRIX_4X4;
  def.logicalIndex = 4;
  schema["world"] = def;
  material.CreatePass()->SetUniformSchema( schema );
  SceneNode node( nullptr );
  SceneObject object( &node );
  object.AddSlot( &material );
  Drawable drawable;
  drawable.Attach( object );
  Matrix4 overrideWorld;
  overrideWorld.SetIdentity();
  overrideWorld[12] = 42.0f;
  object.AddProvider( "world", [overrideWorld]( UniformBinder& b ) { b.Set( "world", overrideWorld ); } );
  DrawItemList items;
  Matrix4 nodeWorld;
  nodeWorld.SetIdentity();
  object.EmitDrawItems( items, 0, 0, &nodeWorld );
  RenderStream stream;
  StreamCompiler compiler;
  compiler.Compile( items, nullptr, stream );
  ASSERT_EQ( 1u, CountPackets( stream, PT_SetUniform ) );
  for ( std::size_t offset = 0; offset < stream.Size(); )
  {
    PacketHeader header;
    std::memcpy( &header, stream.Data() + offset, sizeof( header ) );
    if ( header.type == PT_SetUniform )
    {
      Matrix4 emitted;
      std::memcpy( &emitted, stream.Data() + offset + sizeof( PacketSetUniform ), sizeof( emitted ) );
      EXPECT_EQ( overrideWorld, emitted );
    }
    offset += header.size;
  }
}

TEST( SceneTraversal, HiddenParentAndObjectAreCulled )
{
  SceneNode node( nullptr );
  Material material( "visible" );
  material.CreatePass();
  auto* object = node.CreateObject( &material );
  DrawItemList items;
  object->SetVisible( false );
  node.TraverseNode( items );
  EXPECT_EQ( 0u, items.Size() );
  object->SetVisible( true );
  node.SetVisible( false );
  node.TraverseNode( items );
  EXPECT_EQ( 0u, items.Size() );
  node.SetVisible( true );
  node.TraverseNode( items );
  ASSERT_EQ( 1u, items.Size() );
  EXPECT_TRUE( items[0].world.has_value() );
}

TEST( StreamCompiler, SkipsSlotsWithoutDrawableGeometry )
{
  Material material( "uninitialized" );
  material.CreatePass();
  SceneObject object( nullptr );
  object.AddSlot( &material );
  DrawItemList items;
  object.EmitDrawItems( items, 0, 0 );

  RenderStream stream;
  StreamCompiler compiler;
  compiler.Compile( items, nullptr, stream );
  EXPECT_EQ( 0u, stream.Size() );

  Drawable drawable;
  object.SetSlotGeometry( 0, std::make_unique<Geometry>( drawable.geometry ) );
  items.Clear();
  object.EmitDrawItems( items, 0, 0 );
  compiler.Compile( items, nullptr, stream );
  EXPECT_EQ( 0u, stream.Size() ); // A vertex buffer without an input layout is still unsafe.
}

TEST( StreamCompiler, EmitsIndexedDrawAndPrimitiveTopology )
{
  Material material( "indexed" );
  material.CreatePass();
  SceneObject object( nullptr );
  object.AddSlot( &material );
  Drawable drawable;
  HardwareBuffer indices( "ib", nullptr );
  drawable.geometry.m_indexBuffer = &indices;
  drawable.geometry.m_indexCount = 6;
  drawable.geometry.m_primitiveTopology = OT_TRIANGLE_STRIP;
  drawable.Attach( object );
  DrawItemList items;
  object.EmitDrawItems( items, 0, 0 );

  RenderStream stream;
  StreamCompiler compiler;
  compiler.Compile( items, nullptr, stream );
  ASSERT_EQ( 1u, CountPackets( stream, PT_Draw ) );
  for ( std::size_t offset = 0; offset < stream.Size(); )
  {
    PacketHeader header;
    std::memcpy( &header, stream.Data() + offset, sizeof( header ) );
    if ( header.type == PT_SetGeometry )
    {
      PacketSetGeometry packet;
      std::memcpy( &packet, stream.Data() + offset, sizeof( packet ) );
      EXPECT_EQ( OT_TRIANGLE_STRIP, packet.topology );
    }
    if ( header.type == PT_Draw )
    {
      PacketDraw packet;
      std::memcpy( &packet, stream.Data() + offset, sizeof( packet ) );
      EXPECT_TRUE( packet.indexed );
      EXPECT_EQ( 6u, packet.indexCount );
    }
    offset += header.size;
  }
}

TEST( SceneTraversal, WorldMatrixIncludesRotationAndTranslation )
{
  SceneNode node( nullptr );
  Material material( "transform" );
  material.CreatePass();
  node.CreateObject( &material );
  node.SetPosition( Vector4( 5.0f, 6.0f, 0.0f ) );
  node.SetRotation( Quaternion( Vector4( 0.0f, 0.0f, 1.0f ), 1.57079632679f ) );
  DrawItemList items;
  node.TraverseNode( items );
  ASSERT_EQ( 1u, items.Size() );
  ASSERT_TRUE( items[0].world.has_value() );
  const Matrix4* world = &*items[0].world;
  EXPECT_NEAR( 0.0f, ( *world )[0], 0.0001f );
  EXPECT_NEAR( -1.0f, ( *world )[1], 0.0001f );
  EXPECT_NEAR( 1.0f, ( *world )[4], 0.0001f );
  EXPECT_NEAR( 5.0f, ( *world )[3], 0.0001f );
  EXPECT_NEAR( 6.0f, ( *world )[7], 0.0001f );
}

TEST( StreamCompiler, TransparentPassesTestDepthButDoNotWriteIt )
{
  for ( const bool transparent : { false, true } )
  {
    Material material( "depth" );
    auto* pass = material.CreatePass();
    pass->SetUniformSchema( Schema() );
    BlendState blend;
    blend.isTransparent = transparent;
    pass->SetBlendState( blend );
    SceneObject object( nullptr );
    object.AddSlot( &material );
    Drawable drawable;
    drawable.Attach( object );
    DrawItemList items;
    object.EmitDrawItems( items, 0, 0 );
    RenderStream stream;
    StreamCompiler compiler;
    compiler.Compile( items, nullptr, stream );

    bool found = false;
    for ( std::size_t offset = 0; offset < stream.Size(); )
    {
      PacketHeader header;
      std::memcpy( &header, stream.Data() + offset, sizeof( header ) );
      if ( header.type == PT_SetRenderState )
      {
        PacketSetRenderState state;
        std::memcpy( &state, stream.Data() + offset, sizeof( state ) );
        EXPECT_TRUE( state.depthTestEnabled );
        EXPECT_EQ( transparent, state.depthWriteDisabled );
        found = true;
      }
      offset += header.size;
    }
    EXPECT_TRUE( found );
  }
}

TEST( RenderQueue, CapturesGeometryAndUniformsBeforeTheSourceIsDestroyed )
{
  Material material( "snapshot" );
  material.CreatePass()->SetUniformSchema( Schema() );
  Drawable drawable;
  RenderQueue queue;
  float value = 7.0f;
  {
    SceneObject object( nullptr );
    object.AddSlot( &material );
    drawable.Attach( object );
    object.AddProvider( "value", [&value]( UniformBinder& binder ) { binder.Set( "value", value ); } );
    object.EmitDrawItems( queue, 0, 0 );
    value = 23.0f;
    object.SetSlotGeometry( 0, nullptr );
  }

  StreamCompiler compiler;
  RenderStream stream;
  compiler.Compile( queue, nullptr, stream );
  EXPECT_EQ( 1u, CountPackets( stream, PT_Draw ) );
  EXPECT_FLOAT_EQ( 7.0f, LastUniform( stream ) );

  queue.Clear();
  compiler.Compile( queue, nullptr, stream );
  EXPECT_EQ( 0u, stream.Size() );
}

TEST( RenderQueue, SceneSubmissionAppendsToIndependentDrawsWithoutExecuting )
{
  Material material( "mixed" );
  auto* pass = material.CreatePass();
  pass->SetUniformSchema( Schema() );
  Drawable drawable;
  RenderQueue queue;
  DrawItem direct;
  direct.pass = pass;
  direct.geometry = drawable.geometry;
  direct.inputLayout = &drawable.layout;
  direct.uniforms.Set( "value", 1.0f );
  queue.Add( direct );

  SceneGraph graph( nullptr );
  ASSERT_TRUE( graph.Initialize() );
  auto* object = graph.GetRootSceneNode()->CreateObject( &material );
  drawable.Attach( *object );
  object->AddProvider( "value", []( UniformBinder& binder ) { binder.Set( "value", 2.0f ); } );
  graph.Submit( queue );
  ASSERT_EQ( 2u, queue.Size() );
  EXPECT_FALSE( queue[0].world.has_value() );
  EXPECT_TRUE( queue[1].world.has_value() );

  RenderStream stream;
  StreamCompiler compiler;
  compiler.Compile( queue, nullptr, stream );
  EXPECT_EQ( 2u, CountPackets( stream, PT_Draw ) );
  EXPECT_FLOAT_EQ( 2.0f, LastUniform( stream ) );
}

TEST( RenderQueue, ParameterSnapshotSurvivesUpdatesAndAllowsPerDrawOverrides )
{
  Material material( "defaults" );
  auto* pass = material.CreatePass();
  pass->SetUniformSchema( Schema() );
  Drawable drawable;
  RenderQueue queue;
  DrawItem item;
  item.pass = pass;
  item.geometry = drawable.geometry;
  item.inputLayout = &drawable.layout;
  {
    ParameterLayout layout;
    auto key = layout.Add<float>( "value" );
    auto block = ParameterBlock::Create( layout );
    ASSERT_TRUE( key && block );
    EXPECT_TRUE( block->Set( *key, 3.0f ) );
    item.parameters = block->Snapshot();
    queue.Add( item );
    EXPECT_TRUE( block->Set( *key, 5.0f ) );
  }
  StreamCompiler compiler;
  RenderStream stream;
  compiler.Compile( queue, nullptr, stream );
  EXPECT_FLOAT_EQ( 3.0f, LastUniform( stream ) );

  item.uniforms.Set( "value", 7.0f );
  queue.Add( item );
  compiler.Compile( queue, nullptr, stream );
  EXPECT_EQ( 2u, CountPackets( stream, PT_SetUniform ) );
  EXPECT_FLOAT_EQ( 7.0f, LastUniform( stream ) );
}

static_assert( !std::is_assignable_v<decltype( DrawItem::parameters )&, std::shared_ptr<ParameterBlock>> );

TEST( StreamCompiler, ArrayAliasesOverrideDefaultsOnlyWithACompleteUpload )
{
  for ( const std::string reflected : { "bones", "bones[0]" } )
  {
    SCOPED_TRACE( reflected );
    const std::string alias = reflected == "bones" ? "bones[0]" : "bones";
    Material material( "skinned" );
    auto* pass = material.CreatePass();
    UniformDefinitionMap schema;
    auto& bones = schema[reflected];
    bones.type = UT_MATRIX_4X4;
    bones.logicalIndex = 5;
    bones.arraySize = 2;
    pass->SetUniformSchema( schema );

    Matrix4 palette[2];
    palette[0].SetIdentity();
    palette[1].SetIdentity();
    ParameterLayout layout;
    const auto key = layout.Add<Matrix4>( alias, 2 );
    auto defaults = ParameterBlock::Create( layout );
    ASSERT_TRUE( key && defaults );
    EXPECT_TRUE( defaults->SetArray( *key, palette, 2 ) );

    Drawable drawable;
    DrawItem item;
    item.pass = pass;
    item.geometry = drawable.geometry;
    item.inputLayout = &drawable.layout;
    item.parameters = defaults->Snapshot();
    Matrix4 overrides[] = { palette[0], palette[1] };
    overrides[0][3] = 7.0f;
    overrides[1][7] = 13.0f;

    RenderQueue queue;
    item.uniforms.SetSchema( &schema );
    item.uniforms.SetArray( alias, overrides, 2 );
    queue.Add( item );
    // A shorter override must preserve both defaults, including the second matrix.
    item.uniforms.SetArray( alias, overrides, 1 );
    queue.Add( item );

    RenderStream stream;
    StreamCompiler compiler;
    compiler.Compile( queue, nullptr, stream );
    ASSERT_EQ( 2u, CountPackets( stream, PT_SetUniform ) );
    int draws = 0;
    int uploads = 0;
    for ( std::size_t offset = 0; offset < stream.Size(); )
    {
      PacketHeader header;
      std::memcpy( &header, stream.Data() + offset, sizeof( header ) );
      ASSERT_GT( header.size, 0 );
      ASSERT_LE( header.size, stream.Size() - offset );
      if ( header.type == PT_SetUniform )
      {
        PacketSetUniform packet;
        ASSERT_GE( header.size, sizeof( packet ) + sizeof( palette ) );
        std::memcpy( &packet, stream.Data() + offset, sizeof( packet ) );
        EXPECT_EQ( 5, packet.write.gpuLocation );
        EXPECT_EQ( 2, packet.write.arraySize );
        EXPECT_EQ( sizeof( palette ), packet.write.payloadBytes );
        const auto* expected = draws == 0 ? overrides : palette;
        EXPECT_EQ( 0, std::memcmp( expected, stream.Data() + offset + sizeof( packet ), sizeof( palette ) ) );
        ++uploads;
      }
      if ( header.type == PT_Draw )
        EXPECT_EQ( ++draws, uploads );
      offset += header.size;
    }
    EXPECT_EQ( 2, draws );
  }
}
