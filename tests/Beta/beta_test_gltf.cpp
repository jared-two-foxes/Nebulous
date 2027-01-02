/// @file beta_test_gltf.cpp
/// Loads the glTF fixtures in Assets/gltf without a graphics device, and checks that broken variants are refused.

#include "gtest/gtest.h"

#include <Nebulae/Common/Common.h>
#include <Nebulae/Common/FileSystem/FileSystem.h>
#include <Nebulae/Common/FileSystem/ManifestDiskFileDevice.h>
#include <Nebulae/Beta/Mesh/GltfModel.h>

#include <json/json.h>

#include <algorithm>
#include <cstdio>
#include <fstream>
#include <functional>
#include <iterator>

using namespace Nebulae;

namespace
{

std::vector<uint8> ReadFixture( const std::string& name )
{
  std::ifstream file( "../Assets/gltf/" + name, std::ios::binary );
  return std::vector<uint8>( std::istreambuf_iterator<char>( file ), std::istreambuf_iterator<char>() );
}

std::optional<std::vector<uint8>> ReadResource( const std::string& uri )
{
  std::vector<uint8> bytes = ReadFixture( uri );
  return bytes.empty() ? std::nullopt : std::optional( std::move( bytes ) );
}

std::optional<GltfModel> Parse( const std::string& text )
{
  return ParseGltf( std::vector<uint8>( text.begin(), text.end() ), ReadResource );
}

/// The external-buffer fixture with one change made to it.
std::optional<GltfModel> ParseChanged( const std::function<void( Json::Value& )>& change )
{
  const std::vector<uint8> bytes = ReadFixture( "triangle.gltf" );
  Json::Value json;
  Json::Reader().parse( std::string( bytes.begin(), bytes.end() ), json );
  change( json );
  return Parse( Json::writeString( Json::StreamWriterBuilder(), json ) );
}

Json::Value& Primitive( Json::Value& json ) { return json["meshes"][0]["primitives"][0]; }

void AppendWord( std::vector<uint8>& bytes, std::size_t value )
{
  for ( int shift = 0; shift < 32; shift += 8 )
    bytes.push_back( static_cast<uint8>( value >> shift ) );
}

/// A .glb made from the embedded fixture, with its buffer moved into the binary chunk.
std::vector<uint8> BinaryTriangle()
{
  const std::vector<uint8> bytes = ReadFixture( "triangle_embedded.gltf" );
  Json::Value json;
  Json::Reader().parse( std::string( bytes.begin(), bytes.end() ), json );
  const std::string uri = json["buffers"][0]["uri"].asString();
  json["buffers"][0].removeMember( "uri" );

  std::vector<uint8> binary;
  uint32 bits = 0;
  int bitCount = 0;
  const std::string alphabet = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
  for ( std::size_t i = uri.find( ',' ) + 1; i < uri.size() && uri[i] != '='; ++i )
  {
    bits = ( bits << 6 ) | static_cast<uint32>( alphabet.find( uri[i] ) );
    if ( ( bitCount += 6 ) >= 8 )
      binary.push_back( static_cast<uint8>( bits >> ( bitCount -= 8 ) ) );
  }
  binary.resize( ( binary.size() + 3 ) / 4 * 4 );

  std::string text = Json::writeString( Json::StreamWriterBuilder(), json );
  text.resize( ( text.size() + 3 ) / 4 * 4, ' ' );

  std::vector<uint8> glb{ 'g', 'l', 'T', 'F' };
  AppendWord( glb, 2 );
  AppendWord( glb, 12 + 8 + text.size() + 8 + binary.size() );
  AppendWord( glb, text.size() );
  AppendWord( glb, 0x4E4F534A );
  glb.insert( glb.end(), text.begin(), text.end() );
  AppendWord( glb, binary.size() );
  AppendWord( glb, 0x004E4942 );
  glb.insert( glb.end(), binary.begin(), binary.end() );
  return glb;
}

void ExpectTriangle( const std::optional<GltfModel>& model )
{
  ASSERT_TRUE( model );
  ASSERT_EQ( 1u, model->primitives.size() );
  const GltfPrimitive& primitive = model->primitives[0];
  ASSERT_EQ( 3u, primitive.vertices.size() );
  EXPECT_EQ( ( std::vector<uint16>{ 0, 1, 2 } ), primitive.indices );

  // The parent moves by (1, 2, 3) and the child scales by two.
  EXPECT_FLOAT_EQ( 3.0f, primitive.vertices[1].position[0] );
  EXPECT_FLOAT_EQ( 2.0f, primitive.vertices[1].position[1] );
  EXPECT_FLOAT_EQ( 3.0f, primitive.vertices[1].position[2] );
  EXPECT_FLOAT_EQ( 1.0f, primitive.vertices[1].normal[2] );
  // v is turned over.
  EXPECT_FLOAT_EQ( 0.0f, primitive.vertices[2].texcoord[1] );
  EXPECT_FLOAT_EQ( 1.0f, primitive.vertices[0].texcoord[1] );

  ASSERT_EQ( 3u, primitive.joints.size() );
  EXPECT_EQ( 1, primitive.joints[0][1] );
  ASSERT_EQ( 3u, primitive.weights.size() );
  EXPECT_FLOAT_EQ( 0.25f, primitive.weights[0][1] );

  ASSERT_LT( primitive.material, model->materials.size() );
  EXPECT_FLOAT_EQ( 0.25f, model->materials[primitive.material].baseColor[1] );
  EXPECT_FALSE( model->materials[primitive.material].baseColorPng.empty() );
}

TEST( GltfTest, LoadsAnExternalBuffer )
{
  const std::vector<uint8> file = ReadFixture( "triangle.gltf" );
  ExpectTriangle( ParseGltf( file, ReadResource ) );
}

TEST( GltfTest, LoadsAnEmbeddedBuffer ) { ExpectTriangle( ParseGltf( ReadFixture( "triangle_embedded.gltf" ), {} ) ); }

TEST( GltfTest, LoadsABinaryContainer ) { ExpectTriangle( ParseGltf( BinaryTriangle(), {} ) ); }

TEST( GltfTest, LoadsThroughTheFileSystem )
{
  FileSystem fileSystem;
  fileSystem.Mount( "disk", new ManifestDiskFileDevice( "" ) );
  ExpectTriangle( LoadGltf( fileSystem, "../Assets/gltf/triangle.gltf" ) );
  EXPECT_FALSE( LoadGltf( fileSystem, "../Assets/gltf/nothing.gltf" ) );
}

TEST( GltfTest, GivesADefaultMaterialAndZeroCoordinatesWhenTheyAreLeftOut )
{
  const auto model = ParseChanged(
    []( Json::Value& json )
    {
      Primitive( json ).removeMember( "material" );
      Primitive( json )["attributes"].removeMember( "TEXCOORD_0" );
    } );
  ASSERT_TRUE( model );
  const GltfPrimitive& primitive = model->primitives[0];
  EXPECT_FLOAT_EQ( 0.0f, primitive.vertices[1].texcoord[0] );
  EXPECT_FLOAT_EQ( 1.0f, model->materials.at( primitive.material ).baseColor[1] );
}

TEST( GltfTest, TurnsTrianglesOverForAMirroredNode )
{
  const auto model = ParseChanged( []( Json::Value& json ) { json["nodes"][1]["scale"][0] = -2.0; } );
  ASSERT_TRUE( model );
  EXPECT_EQ( ( std::vector<uint16>{ 0, 2, 1 } ), model->primitives[0].indices );
  EXPECT_FLOAT_EQ( 1.0f, model->primitives[0].vertices[0].normal[2] );
}

struct BrokenCase
{
  const char* name;
  std::function<void( Json::Value& )> change;
};

TEST( GltfTest, RefusesFilesOutsideTheSubset )
{
  const auto accessor = []( Json::Value& json, const char* attribute ) -> Json::Value&
  { return json["accessors"][Primitive( json )["attributes"][attribute].asUInt()]; };

  const std::vector<BrokenCase> cases{
    { "no buffers", []( Json::Value& j ) { j.removeMember( "buffers" ); } },
    { "missing buffer file", []( Json::Value& j ) { j["buffers"][0]["uri"] = "nothing.bin"; } },
    { "file outside the directory", []( Json::Value& j ) { j["buffers"][0]["uri"] = "../gltf/triangle_indices.bin"; } },
    { "bad base64", []( Json::Value& j ) { j["buffers"][0]["uri"] = "data:;base64,****"; } },
    { "short buffer", []( Json::Value& j ) { j["buffers"][0]["byteLength"] = 100000; } },
    { "view past its buffer", []( Json::Value& j ) { j["bufferViews"][0]["byteLength"] = 100000; } },
    { "accessor past its view", [&]( Json::Value& j ) { accessor( j, "POSITION" )["count"] = 4; } },
    { "huge accessor count", [&]( Json::Value& j ) { accessor( j, "POSITION" )["count"] = Json::UInt64( 1 ) << 62; } },
    { "huge offset", [&]( Json::Value& j ) { accessor( j, "POSITION" )["byteOffset"] = Json::UInt64( ~0ull ); } },
    { "negative count", [&]( Json::Value& j ) { accessor( j, "POSITION" )["count"] = -1; } },
    { "missing accessor", []( Json::Value& j ) { Primitive( j )["attributes"]["POSITION"] = 99; } },
    { "no normals", []( Json::Value& j ) { Primitive( j )["attributes"].removeMember( "NORMAL" ); } },
    { "no indices", []( Json::Value& j ) { Primitive( j ).removeMember( "indices" ); } },
    { "32 bit indices",
      []( Json::Value& j ) { j["accessors"][Primitive( j )["indices"].asUInt()]["componentType"] = 5125; } },
    { "double positions", [&]( Json::Value& j ) { accessor( j, "POSITION" )["componentType"] = 5130; } },
    { "wrong element type", [&]( Json::Value& j ) { accessor( j, "POSITION" )["type"] = "VEC2"; } },
    { "sparse accessor", [&]( Json::Value& j ) { accessor( j, "POSITION" )["sparse"] = Json::objectValue; } },
    { "lines", []( Json::Value& j ) { Primitive( j )["mode"] = 1; } },
    { "joints without weights", []( Json::Value& j ) { Primitive( j )["attributes"].removeMember( "WEIGHTS_0" ); } },
    { "missing material", []( Json::Value& j ) { Primitive( j )["material"] = 7; } },
    { "missing texture", []( Json::Value& j ) { j.removeMember( "textures" ); } },
    { "image that is not a PNG", []( Json::Value& j ) { j["images"][0]["uri"] = "data:;base64,AAAA"; } },
    { "node cycle", []( Json::Value& j ) { j["nodes"][1]["children"][0] = 0; } },
    { "missing node", []( Json::Value& j ) { j["scenes"][0]["nodes"][0] = 9; } },
    { "bad transform", []( Json::Value& j ) { j["nodes"][0]["translation"] = "up"; } },
    { "required extension", []( Json::Value& j ) { j["extensionsRequired"][0] = "KHR_draco_mesh_compression"; } },
    { "glTF 1", []( Json::Value& j ) { j["asset"]["version"] = "1.0"; } },
    { "wrong types",
      []( Json::Value& j )
      {
        j["meshes"] = 5;
        j["materials"] = Json::arrayValue;
      } },
  };
  // Without a change the fixture loads, so each refusal below is due to its change.
  ASSERT_TRUE( ParseChanged( []( Json::Value& ) {} ) );
  for ( const BrokenCase& broken : cases )
  {
    EXPECT_FALSE( ParseChanged( broken.change ) ) << broken.name;
  }
}

TEST( GltfTest, RefusesMoreVerticesThanSixteenBitIndicesReach )
{
  // 65537 positions from one zero-filled buffer.
  const auto model = ParseChanged(
    []( Json::Value& json )
    {
      const std::size_t bytes = 65537 * 12;
      const Json::ArrayIndex buffer = json["buffers"].size();
      json["buffers"][buffer]["byteLength"] = Json::UInt64( bytes );
      json["buffers"][buffer]["uri"] = "data:;base64," + std::string( bytes / 3 * 4, 'A' );
      const Json::ArrayIndex view = json["bufferViews"].size();
      json["bufferViews"][view]["buffer"] = buffer;
      json["bufferViews"][view]["byteLength"] = Json::UInt64( bytes );
      for ( const char* name : { "POSITION", "NORMAL" } )
      {
        Json::Value& accessor = json["accessors"][Primitive( json )["attributes"][name].asUInt()];
        accessor["bufferView"] = view;
        accessor["count"] = 65537;
      }
    } );
  EXPECT_FALSE( model );
}

TEST( GltfTest, RefusesTextThatIsNotJson )
{
  EXPECT_FALSE( Parse( "" ) );
  EXPECT_FALSE( Parse( "{" ) );
  EXPECT_FALSE( Parse( "[1, 2]" ) );
  EXPECT_FALSE( Parse( "{ \"asset\": { \"version\": \"2.0\" } } extra" ) );
  EXPECT_FALSE( Parse( std::string( 100000, '[' ) ) );
  EXPECT_FALSE( Parse( "glTF" ) );
}

TEST( GltfTest, SurvivesEveryTruncationOfABinaryFile )
{
  const std::vector<uint8> whole = BinaryTriangle();
  ASSERT_FALSE( whole.empty() );
  for ( std::size_t length = 0; length < whole.size(); ++length )
  {
    EXPECT_FALSE( ParseGltf( std::span( whole ).first( length ), {} ) ) << length;
  }
}

} // namespace
