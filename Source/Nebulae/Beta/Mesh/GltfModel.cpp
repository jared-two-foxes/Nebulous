#include "GltfModel.h"

#include <Nebulae/Common/FileSystem/FileSystem.h>

#include <json/json.h>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <memory>

// jsoncpp throws when a member is read from the wrong type of value, so every value is checked before it is read.

using namespace Nebulae;

namespace
{

constexpr int MaxJsonDepth = 64;
constexpr int MaxNodeDepth = 64;
constexpr std::size_t MaxFileBytes = 256u * 1024u * 1024u;
constexpr std::size_t MaxPrimitives = 4096;
constexpr std::size_t MaxTotalVertices = 4u * 1024u * 1024u;
constexpr std::size_t MaxSkins = 64;
constexpr std::size_t MaxJoints = 1024;
constexpr std::size_t MaxAnimations = 256;
constexpr std::size_t MaxTotalKeys = 4u * 1024u * 1024u;

constexpr uint32 UnsignedByte = 5121;
constexpr uint32 UnsignedShort = 5123;
constexpr uint32 Float = 5126;

bool Fail( const char* reason )
{
  NE_LOG_WARN( "Gltf", "%s", reason );
  return false;
}

/// The member, or nullptr if object is not an object or does not have it.
const Json::Value* Member( const Json::Value& object, const char* name )
{
  if ( !object.isObject() || !object.isMember( name ) )
  {
    return nullptr;
  }
  return &object[name];
}

/// The indexed element of the array member, or nullptr.
const Json::Value* Element( const Json::Value& object, const char* name, uint64 index )
{
  const Json::Value* array = Member( object, name );
  if ( !array || !array->isArray() || index >= array->size() )
  {
    return nullptr;
  }
  return &( *array )[static_cast<Json::ArrayIndex>( index )];
}

std::optional<uint64> AsIndex( const Json::Value* value )
{
  if ( !value || !value->isUInt64() )
  {
    return std::nullopt;
  }
  return value->asUInt64();
}

/// A member that may be left out, in which case it is fallback. Nothing if it is there and not a whole number.
std::optional<uint64> Unsigned( const Json::Value& object, const char* name, uint64 fallback )
{
  const Json::Value* value = Member( object, name );
  return value ? AsIndex( value ) : std::optional<uint64>( fallback );
}

std::string String( const Json::Value& object, const char* name )
{
  const Json::Value* value = Member( object, name );
  return value && value->isString() ? value->asString() : std::string();
}

/// Fills out from the array member, which may be left out. False if it has the wrong shape.
bool Numbers( const Json::Value& object, const char* name, std::span<float> out )
{
  const Json::Value* value = Member( object, name );
  if ( !value )
  {
    return true;
  }
  if ( !value->isArray() || value->size() != out.size() )
  {
    return false;
  }
  for ( Json::ArrayIndex i = 0; i < value->size(); ++i )
  {
    if ( !( *value )[i].isNumeric() )
    {
      return false;
    }
    out[i] = static_cast<float>( ( *value )[i].asDouble() );
    if ( !std::isfinite( out[i] ) )
    {
      return false;
    }
  }
  return true;
}

/// The parser recurses, so the nesting is limited before it sees the text.
bool IsShallow( std::span<const uint8> text )
{
  int depth = 0;
  bool inString = false;
  for ( std::size_t i = 0; i < text.size(); ++i )
  {
    const char c = static_cast<char>( text[i] );
    if ( inString )
    {
      if ( c == '\\' )
      {
        ++i;
      }
      else if ( c == '"' )
      {
        inString = false;
      }
    }
    else if ( c == '"' )
    {
      inString = true;
    }
    else if ( c == '/' )
    {
      return false; // Comments are not JSON, and would hide brackets from this count.
    }
    else if ( c == '[' || c == '{' )
    {
      if ( ++depth > MaxJsonDepth )
      {
        return false;
      }
    }
    else if ( c == ']' || c == '}' )
    {
      --depth;
    }
  }
  return true;
}

std::optional<std::vector<uint8>> DecodeBase64( const std::string& text, std::size_t start )
{
  std::vector<uint8> bytes;
  uint32 bits = 0;
  int bitCount = 0;
  std::size_t i = start;
  for ( ; i < text.size() && text[i] != '='; ++i )
  {
    const char c = text[i];
    int value = 0;
    if ( c >= 'A' && c <= 'Z' )
      value = c - 'A';
    else if ( c >= 'a' && c <= 'z' )
      value = c - 'a' + 26;
    else if ( c >= '0' && c <= '9' )
      value = c - '0' + 52;
    else if ( c == '+' )
      value = 62;
    else if ( c == '/' )
      value = 63;
    else
      return std::nullopt;

    bits = ( bits << 6 ) | static_cast<uint32>( value );
    bitCount += 6;
    if ( bitCount >= 8 )
    {
      bitCount -= 8;
      bytes.push_back( static_cast<uint8>( bits >> bitCount ) );
    }
  }
  for ( ; i < text.size(); ++i )
  {
    if ( text[i] != '=' )
    {
      return std::nullopt;
    }
  }
  return bytes;
}

/// The bytes behind a data URI or a file beside the model.
std::optional<std::vector<uint8>> ReadUri( const std::string& uri, const GltfResourceReader& readResource )
{
  if ( uri.starts_with( "data:" ) )
  {
    const std::size_t marker = uri.find( ";base64," );
    return marker == std::string::npos ? std::nullopt : DecodeBase64( uri, marker + 8 );
  }
  // Only files at or below the model's directory may be named.
  if ( uri.empty() || uri.front() == '/' || uri.find( ':' ) != std::string::npos ||
       uri.find( '\\' ) != std::string::npos || uri.find( ".." ) != std::string::npos || !readResource )
  {
    return std::nullopt;
  }
  return readResource( uri );
}

/// A column-major affine transform, as glTF writes them.
using Transform = std::array<float, 16>;

constexpr Transform Identity{ 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1 };

Transform Multiply( const Transform& a, const Transform& b )
{
  Transform result{};
  for ( int column = 0; column < 4; ++column )
    for ( int row = 0; row < 4; ++row )
      for ( int k = 0; k < 4; ++k )
        result[column * 4 + row] += a[k * 4 + row] * b[column * 4 + k];
  return result;
}

std::optional<Transform> NodeTransform( const Json::Value& node )
{
  if ( Member( node, "matrix" ) )
  {
    Transform matrix = Identity;
    return Numbers( node, "matrix", matrix ) ? std::optional<Transform>( matrix ) : std::nullopt;
  }

  std::array<float, 3> t{ 0, 0, 0 }, s{ 1, 1, 1 };
  std::array<float, 4> q{ 0, 0, 0, 1 };
  if ( !Numbers( node, "translation", t ) || !Numbers( node, "rotation", q ) || !Numbers( node, "scale", s ) )
  {
    return std::nullopt;
  }
  const float x = q[0], y = q[1], z = q[2], w = q[3];
  return Transform{ ( 1 - 2 * ( y * y + z * z ) ) * s[0],
                    2 * ( x * y + z * w ) * s[0],
                    2 * ( x * z - y * w ) * s[0],
                    0,
                    2 * ( x * y - z * w ) * s[1],
                    ( 1 - 2 * ( x * x + z * z ) ) * s[1],
                    2 * ( y * z + x * w ) * s[1],
                    0,
                    2 * ( x * z + y * w ) * s[2],
                    2 * ( y * z - x * w ) * s[2],
                    ( 1 - 2 * ( x * x + y * y ) ) * s[2],
                    0,
                    t[0],
                    t[1],
                    t[2],
                    1 };
}

/// Places a primitive in model space. Normals use the cofactor matrix so that uneven scales keep them perpendicular.
void Apply( const Transform& m, GltfPrimitive& primitive )
{
  const float* a = &m[0];
  const float* b = &m[4];
  const float* c = &m[8];
  const auto cross = []( const float* u, const float* v )
  { return std::array<float, 3>{ u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0] }; };
  const std::array<std::array<float, 3>, 3> cofactor{ cross( b, c ), cross( c, a ), cross( a, b ) };
  const bool mirrored = a[0] * cofactor[0][0] + a[1] * cofactor[0][1] + a[2] * cofactor[0][2] < 0.0f;

  for ( MeshVertex& vertex : primitive.vertices )
  {
    const float p[3] = { vertex.position[0], vertex.position[1], vertex.position[2] };
    const float n[3] = { vertex.normal[0], vertex.normal[1], vertex.normal[2] };
    float normal[3] = {};
    for ( int row = 0; row < 3; ++row )
    {
      vertex.position[row] = m[row] * p[0] + m[4 + row] * p[1] + m[8 + row] * p[2] + m[12 + row];
      normal[row] = cofactor[0][row] * n[0] + cofactor[1][row] * n[1] + cofactor[2][row] * n[2];
    }
    const float length = std::sqrt( normal[0] * normal[0] + normal[1] * normal[1] + normal[2] * normal[2] );
    const float scale = length > 0.0f ? ( mirrored ? -1.0f : 1.0f ) / length : 0.0f;
    for ( int row = 0; row < 3; ++row )
    {
      vertex.normal[row] = normal[row] * scale;
    }
  }

  // A mirrored placement turns the triangles inside out.
  if ( mirrored )
  {
    for ( std::size_t i = 0; i + 2 < primitive.indices.size(); i += 3 )
    {
      std::swap( primitive.indices[i + 1], primitive.indices[i + 2] );
    }
  }
}

struct Document
{
  Json::Value json;
  std::vector<std::vector<uint8>> buffers;
};

/// The bytes of a buffer view, checked to be inside its buffer.
std::optional<std::span<const uint8>> View( const Document& document, uint64 index, uint64* stride = nullptr )
{
  const Json::Value* view = Element( document.json, "bufferViews", index );
  if ( !view )
  {
    return std::nullopt;
  }
  const auto buffer = AsIndex( Member( *view, "buffer" ) );
  const auto offset = Unsigned( *view, "byteOffset", 0 );
  const auto length = AsIndex( Member( *view, "byteLength" ) );
  const auto byteStride = Unsigned( *view, "byteStride", 0 );
  if ( !buffer || *buffer >= document.buffers.size() || !offset || !length || !byteStride || *byteStride > 252 )
  {
    return std::nullopt;
  }
  const std::vector<uint8>& bytes = document.buffers[*buffer];
  if ( *offset > bytes.size() || *length > bytes.size() - *offset )
  {
    return std::nullopt;
  }
  if ( stride )
  {
    *stride = *byteStride;
  }
  return std::span<const uint8>( bytes.data() + *offset, *length );
}

struct Accessor
{
  const uint8* data = nullptr;
  uint64 count = 0;
  uint64 stride = 0;
  uint32 componentType = 0;

  const uint8* At( uint64 index ) const { return data + index * stride; }
};

std::optional<Accessor> ReadAccessor( const Document& document, const Json::Value* index, const char* type,
                                      int components, std::initializer_list<uint32> componentTypes )
{
  const auto which = AsIndex( index );
  const Json::Value* json = which ? Element( document.json, "accessors", *which ) : nullptr;
  if ( !json )
  {
    Fail( "An accessor is missing" );
    return std::nullopt;
  }
  const auto componentType = AsIndex( Member( *json, "componentType" ) );
  if ( !componentType || std::ranges::find( componentTypes, *componentType ) == componentTypes.end() )
  {
    Fail( "An accessor has an unsupported component type" );
    return std::nullopt;
  }
  if ( String( *json, "type" ) != type || Member( *json, "sparse" ) )
  {
    Fail( "An accessor has an unsupported type or is sparse" );
    return std::nullopt;
  }

  Accessor accessor;
  accessor.componentType = static_cast<uint32>( *componentType );
  const uint64 componentBytes = *componentType == UnsignedByte ? 1 : ( *componentType == UnsignedShort ? 2 : 4 );
  const uint64 elementBytes = componentBytes * static_cast<uint64>( components );

  const auto viewIndex = AsIndex( Member( *json, "bufferView" ) );
  uint64 stride = 0;
  const auto view = viewIndex ? View( document, *viewIndex, &stride ) : std::nullopt;
  const auto offset = Unsigned( *json, "byteOffset", 0 );
  const auto count = AsIndex( Member( *json, "count" ) );
  accessor.stride = stride == 0 ? elementBytes : stride;
  if ( !view || !offset || !count || *count == 0 || accessor.stride < elementBytes || *offset > view->size() ||
       elementBytes > view->size() - *offset ||
       *count - 1 > ( view->size() - *offset - elementBytes ) / accessor.stride )
  {
    Fail( "An accessor is outside its buffer" );
    return std::nullopt;
  }
  accessor.data = view->data() + *offset;
  accessor.count = *count;
  return accessor;
}

/// Reads count vectors of finite floats, handing each to store.
template <int N, typename Store> bool ReadFloats( const Accessor& accessor, Store store )
{
  for ( uint64 i = 0; i < accessor.count; ++i )
  {
    float values[N];
    std::memcpy( values, accessor.At( i ), sizeof( values ) );
    if ( !std::ranges::all_of( values, []( float value ) { return std::isfinite( value ); } ) )
    {
      return Fail( "A vertex attribute is not finite" );
    }
    store( i, values );
  }
  return true;
}

uint32 ReadComponent( const Accessor& accessor, uint64 element, int component )
{
  if ( accessor.componentType == UnsignedByte )
  {
    return accessor.At( element )[component];
  }
  uint16 value = 0;
  std::memcpy( &value, accessor.At( element ) + component * 2, sizeof( value ) );
  return value;
}

bool ReadSkin( const Document& document, const Json::Value& attributes, GltfPrimitive& primitive )
{
  const Json::Value* joints = Member( attributes, "JOINTS_0" );
  const Json::Value* weights = Member( attributes, "WEIGHTS_0" );
  if ( !joints && !weights )
  {
    return true;
  }
  const auto j = ReadAccessor( document, joints, "VEC4", 4, { UnsignedByte, UnsignedShort } );
  const auto w = ReadAccessor( document, weights, "VEC4", 4, { Float, UnsignedByte, UnsignedShort } );
  if ( !j || !w || j->count != primitive.vertices.size() || w->count != primitive.vertices.size() )
  {
    return Fail( "Joints and weights have to be given together, one of each per vertex" );
  }

  primitive.joints.resize( primitive.vertices.size() );
  primitive.weights.resize( primitive.vertices.size() );
  for ( uint64 i = 0; i < j->count; ++i )
  {
    for ( int c = 0; c < 4; ++c )
    {
      primitive.joints[i][c] = static_cast<uint16>( ReadComponent( *j, i, c ) );
    }
  }
  if ( w->componentType == Float )
  {
    return ReadFloats<4>( *w, [&]( uint64 i, const float* v ) { std::copy_n( v, 4, primitive.weights[i].begin() ); } );
  }
  const float scale = w->componentType == UnsignedByte ? 1.0f / 255.0f : 1.0f / 65535.0f;
  for ( uint64 i = 0; i < w->count; ++i )
  {
    for ( int c = 0; c < 4; ++c )
    {
      primitive.weights[i][c] = static_cast<float>( ReadComponent( *w, i, c ) ) * scale;
    }
  }
  return true;
}

std::optional<GltfPrimitive> ReadPrimitive( const Document& document, const Json::Value& json )
{
  const auto mode = Unsigned( json, "mode", 4 );
  if ( !mode || *mode != 4 )
  {
    Fail( "Only triangle lists are supported" );
    return std::nullopt;
  }
  const Json::Value* attributes = Member( json, "attributes" );
  if ( !attributes )
  {
    Fail( "A primitive has no attributes" );
    return std::nullopt;
  }

  const auto positions = ReadAccessor( document, Member( *attributes, "POSITION" ), "VEC3", 3, { Float } );
  const auto normals = ReadAccessor( document, Member( *attributes, "NORMAL" ), "VEC3", 3, { Float } );
  const auto indices =
    ReadAccessor( document, Member( json, "indices" ), "SCALAR", 1, { UnsignedByte, UnsignedShort } );
  if ( !positions || !normals || !indices )
  {
    return std::nullopt;
  }
  if ( positions->count > Mesh::MaxVertexCount )
  {
    Fail( "A submesh has more than 65536 vertices" );
    return std::nullopt;
  }
  if ( normals->count != positions->count || indices->count % 3 != 0 || indices->count > MaxTotalVertices * 3 )
  {
    Fail( "A primitive's attributes or indices have the wrong count" );
    return std::nullopt;
  }

  GltfPrimitive primitive;
  primitive.vertices.resize( positions->count, MeshVertex{} );
  if ( !ReadFloats<3>( *positions,
                       [&]( uint64 i, const float* v ) { std::copy_n( v, 3, primitive.vertices[i].position ); } ) ||
       !ReadFloats<3>( *normals,
                       [&]( uint64 i, const float* v ) { std::copy_n( v, 3, primitive.vertices[i].normal ); } ) )
  {
    return std::nullopt;
  }
  if ( const Json::Value* texcoord = Member( *attributes, "TEXCOORD_0" ) )
  {
    const auto uvs = ReadAccessor( document, texcoord, "VEC2", 2, { Float } );
    // glTF measures v down from the top of the image; the engine loads images with v running up from the bottom.
    const auto store = [&]( uint64 i, const float* v )
    {
      primitive.vertices[i].texcoord[0] = v[0];
      primitive.vertices[i].texcoord[1] = 1.0f - v[1];
    };
    if ( !uvs || uvs->count != positions->count || !ReadFloats<2>( *uvs, store ) )
    {
      Fail( "A primitive's texture coordinates are unusable" );
      return std::nullopt;
    }
  }

  primitive.indices.reserve( indices->count );
  for ( uint64 i = 0; i < indices->count; ++i )
  {
    const uint32 index = ReadComponent( *indices, i, 0 );
    if ( index >= positions->count )
    {
      Fail( "A vertex index is out of range" );
      return std::nullopt;
    }
    primitive.indices.push_back( static_cast<uint16>( index ) );
  }

  if ( !ReadSkin( document, *attributes, primitive ) )
  {
    return std::nullopt;
  }
  return primitive;
}

bool ReadMaterials( const Document& document, const GltfResourceReader& readResource, GltfModel& model )
{
  const Json::Value* materials = Member( document.json, "materials" );
  if ( !materials )
  {
    return true;
  }
  if ( !materials->isArray() || materials->size() > MaxPrimitives )
  {
    return Fail( "The materials are unusable" );
  }

  std::size_t imageBytes = 0;
  for ( const Json::Value& json : *materials )
  {
    GltfMaterial material;
    const Json::Value* pbr = Member( json, "pbrMetallicRoughness" );
    if ( pbr && !Numbers( *pbr, "baseColorFactor", material.baseColor ) )
    {
      return Fail( "A base colour factor is unusable" );
    }
    if ( const Json::Value* reference = pbr ? Member( *pbr, "baseColorTexture" ) : nullptr )
    {
      const auto textureIndex = AsIndex( Member( *reference, "index" ) );
      const auto texcoord = Unsigned( *reference, "texCoord", 0 );
      const Json::Value* texture = textureIndex ? Element( document.json, "textures", *textureIndex ) : nullptr;
      const auto source = texture ? AsIndex( Member( *texture, "source" ) ) : std::nullopt;
      const Json::Value* image = source ? Element( document.json, "images", *source ) : nullptr;
      if ( !image || !texcoord || *texcoord != 0 )
      {
        return Fail( "A base colour texture is missing or uses a second set of coordinates" );
      }

      if ( const auto view = AsIndex( Member( *image, "bufferView" ) ) )
      {
        if ( const auto bytes = View( document, *view ) )
        {
          material.baseColorPng.assign( bytes->begin(), bytes->end() );
        }
      }
      else if ( auto bytes = ReadUri( String( *image, "uri" ), readResource ) )
      {
        material.baseColorPng = std::move( *bytes );
      }

      static constexpr uint8 PngSignature[8] = { 0x89, 'P', 'N', 'G', '\r', '\n', 0x1a, '\n' };
      if ( material.baseColorPng.size() < sizeof( PngSignature ) ||
           std::memcmp( material.baseColorPng.data(), PngSignature, sizeof( PngSignature ) ) != 0 )
      {
        return Fail( "A texture image is missing or is not a PNG" );
      }
      imageBytes += material.baseColorPng.size();
      if ( imageBytes > MaxFileBytes )
      {
        return Fail( "The texture images are too large" );
      }
    }
    model.materials.push_back( std::move( material ) );
  }
  return true;
}

class SceneReader
{
public:
  SceneReader( const Document& document, GltfModel& model ) : m_document( document ), m_model( model )
  {
    const Json::Value* nodes = Member( document.json, "nodes" );
    m_visited.resize( nodes && nodes->isArray() ? nodes->size() : 0 );
  }

  /// Reads what the default scene shows, or every mesh if the file has no scenes.
  bool Read()
  {
    if ( !Member( m_document.json, "scenes" ) )
    {
      const Json::Value* meshes = Member( m_document.json, "meshes" );
      for ( uint64 i = 0; meshes && meshes->isArray() && i < meshes->size(); ++i )
      {
        if ( !AddMesh( i, nullptr, std::nullopt ) )
        {
          return false;
        }
      }
      return true;
    }

    const auto index = Unsigned( m_document.json, "scene", 0 );
    const Json::Value* scene = index ? Element( m_document.json, "scenes", *index ) : nullptr;
    const Json::Value* roots = scene ? Member( *scene, "nodes" ) : nullptr;
    if ( !roots || !roots->isArray() )
    {
      return Fail( "The scene is missing or empty" );
    }
    for ( const Json::Value& root : *roots )
    {
      if ( !Visit( AsIndex( &root ), Identity, 0 ) )
      {
        return false;
      }
    }
    return true;
  }

private:
  bool Visit( std::optional<uint64> index, const Transform& parent, int depth )
  {
    const Json::Value* node = index ? Element( m_document.json, "nodes", *index ) : nullptr;
    if ( !node || depth > MaxNodeDepth || m_visited[*index] )
    {
      return Fail( "The nodes are missing, too deep or not a tree" );
    }
    m_visited[*index] = true;

    const auto local = NodeTransform( *node );
    if ( !local )
    {
      return Fail( "A node transform is unusable" );
    }
    const Transform world = Multiply( parent, *local );

    if ( const Json::Value* mesh = Member( *node, "mesh" ) )
    {
      const auto which = AsIndex( mesh );
      std::optional<std::size_t> skin;
      if ( const Json::Value* reference = Member( *node, "skin" ) )
      {
        const auto index = AsIndex( reference );
        if ( !index || *index >= m_model.skins.size() )
        {
          return Fail( "A node's skin is missing" );
        }
        skin = *index;
      }
      // A skinned mesh is placed by its joints, so its node's transform does not apply.
      if ( !which || !AddMesh( *which, skin ? nullptr : &world, skin ) )
      {
        return Fail( "A node's mesh is unusable" );
      }
    }
    if ( const Json::Value* children = Member( *node, "children" ) )
    {
      if ( !children->isArray() )
      {
        return Fail( "A node's children are unusable" );
      }
      for ( const Json::Value& child : *children )
      {
        if ( !Visit( AsIndex( &child ), world, depth + 1 ) )
        {
          return false;
        }
      }
    }
    return true;
  }

  bool AddMesh( uint64 index, const Transform* placement, std::optional<std::size_t> skin )
  {
    const Json::Value* mesh = Element( m_document.json, "meshes", index );
    const Json::Value* primitives = mesh ? Member( *mesh, "primitives" ) : nullptr;
    if ( !primitives || !primitives->isArray() || primitives->empty() )
    {
      return Fail( "A mesh is missing or has no primitives" );
    }
    for ( const Json::Value& json : *primitives )
    {
      auto primitive = ReadPrimitive( m_document, json );
      if ( !primitive )
      {
        return false;
      }
      m_totalVertices += primitive->vertices.size() + primitive->indices.size() / 3;
      if ( m_model.primitives.size() >= MaxPrimitives || m_totalVertices > MaxTotalVertices )
      {
        return Fail( "The model is too large" );
      }

      if ( const Json::Value* material = Member( json, "material" ) )
      {
        const auto which = AsIndex( material );
        if ( !which || *which >= m_materialCount )
        {
          return Fail( "A primitive's material is missing" );
        }
        primitive->material = *which;
      }
      else
      {
        // The default material is shared by every primitive without one.
        if ( m_model.materials.size() == m_materialCount )
        {
          m_model.materials.emplace_back();
        }
        primitive->material = m_materialCount;
      }
      if ( skin )
      {
        const std::size_t jointCount = m_model.skins[*skin].skeleton.GetJointCount();
        if ( jointCount > MaxSkinningJoints )
        {
          return Fail( "A skinned mesh has more joints than can be skinned" );
        }
        if ( primitive->joints.empty() )
        {
          return Fail( "A skinned primitive has no joints and weights" );
        }
        for ( std::size_t i = 0; i < primitive->joints.size(); ++i )
        {
          for ( int c = 0; c < 4; ++c )
          {
            if ( primitive->weights[i][c] != 0.0f && primitive->joints[i][c] >= jointCount )
            {
              return Fail( "A vertex refers to a joint that its skin does not have" );
            }
          }
        }
        primitive->skin = skin;
      }
      if ( placement )
      {
        Apply( *placement, *primitive );
      }
      m_model.primitives.push_back( std::move( *primitive ) );
    }
    return true;
  }

  const Document& m_document;
  GltfModel& m_model;
  std::vector<bool> m_visited;
  std::size_t m_materialCount = m_model.materials.size();
  std::size_t m_totalVertices = 0;
};

/// Reads skins and the animations that move them.
class SkinReader
{
public:
  explicit SkinReader( const Document& document ) : m_document( document ) {}

  bool Read( GltfModel& model )
  {
    const Json::Value* skins = Member( m_document.json, "skins" );
    if ( !skins )
    {
      return true; // Animations only move skinned meshes here, so there is nothing to read.
    }
    if ( !skins->isArray() || skins->size() > MaxSkins || !FindParents() )
    {
      return Fail( "The skins or nodes are unusable" );
    }
    for ( const Json::Value& skin : *skins )
    {
      std::vector<uint64> nodes;
      auto skeleton = ReadSkeleton( skin, nodes );
      if ( !skeleton )
      {
        return false;
      }
      std::vector<AnimationClip> clips;
      if ( !ReadClips( nodes, clips ) )
      {
        return false;
      }
      model.skins.push_back( { std::move( *skeleton ), std::move( clips ) } );
    }
    return true;
  }

private:
  bool FindParents()
  {
    const Json::Value* nodes = Member( m_document.json, "nodes" );
    if ( !nodes || !nodes->isArray() )
    {
      return false;
    }
    m_parents.assign( nodes->size(), std::nullopt );
    for ( Json::ArrayIndex i = 0; i < nodes->size(); ++i )
    {
      const Json::Value* children = Member( ( *nodes )[i], "children" );
      if ( !children )
      {
        continue;
      }
      if ( !children->isArray() )
      {
        return false;
      }
      for ( const Json::Value& child : *children )
      {
        const auto index = AsIndex( &child );
        if ( !index || *index >= m_parents.size() || m_parents[*index] )
        {
          return false;
        }
        m_parents[*index] = i;
      }
    }
    return true;
  }

  /// Also fills nodes with the node of each joint.
  std::optional<Skeleton> ReadSkeleton( const Json::Value& skin, std::vector<uint64>& nodes )
  {
    const Json::Value* joints = Member( skin, "joints" );
    if ( !joints || !joints->isArray() || joints->empty() || joints->size() > MaxJoints )
    {
      Fail( "A skin has no joints or too many" );
      return std::nullopt;
    }
    std::vector<int> jointOfNode( m_parents.size(), -1 );
    for ( const Json::Value& value : *joints )
    {
      const auto node = AsIndex( &value );
      if ( !node || *node >= m_parents.size() || jointOfNode[*node] != -1 )
      {
        Fail( "A skin's joint is missing or repeated" );
        return std::nullopt;
      }
      jointOfNode[*node] = static_cast<int>( nodes.size() );
      nodes.push_back( *node );
    }

    std::optional<Accessor> binds;
    if ( const Json::Value* reference = Member( skin, "inverseBindMatrices" ) )
    {
      binds = ReadAccessor( m_document, reference, "MAT4", 16, { Float } );
      if ( !binds || binds->count < nodes.size() )
      {
        Fail( "A skin's inverse bind matrices are unusable" );
        return std::nullopt;
      }
    }

    std::vector<Joint> result( nodes.size() );
    for ( std::size_t i = 0; i < nodes.size(); ++i )
    {
      Joint& joint = result[i];
      const Json::Value& node = *Element( m_document.json, "nodes", nodes[i] );
      joint.name = String( node, "name" );

      if ( binds )
      {
        float values[16];
        std::memcpy( values, binds->At( i ), sizeof( values ) );
        if ( !std::ranges::all_of( values, []( float value ) { return std::isfinite( value ); } ) )
        {
          Fail( "An inverse bind matrix is not finite" );
          return std::nullopt;
        }
        joint.inverseBind = ToMatrix4( values );
      }

      // Nodes between this joint and its parent joint do not move, so they become a fixed offset.
      Transform offset = Identity;
      std::optional<uint64> above = m_parents[nodes[i]];
      std::size_t steps = 0;
      for ( ; above && jointOfNode[*above] == -1; above = m_parents[*above] )
      {
        const auto local = NodeTransform( *Element( m_document.json, "nodes", *above ) );
        if ( !local || ++steps > MaxNodeDepth )
        {
          Fail( "A joint's ancestors are unusable" );
          return std::nullopt;
        }
        offset = Multiply( *local, offset );
      }
      joint.parent = above ? jointOfNode[*above] : -1;

      // A node given as a matrix cannot be animated, so all of it is offset.
      if ( Member( node, "matrix" ) )
      {
        const auto local = NodeTransform( node );
        if ( !local )
        {
          Fail( "A joint's transform is unusable" );
          return std::nullopt;
        }
        offset = Multiply( offset, *local );
      }
      else if ( !ReadPose( node, joint.referencePose ) )
      {
        Fail( "A joint's transform is unusable" );
        return std::nullopt;
      }
      joint.offset = ToMatrix4( offset.data() );
    }

    auto skeleton = Skeleton::Create( std::move( result ) );
    if ( !skeleton )
    {
      Fail( "A skin's joints do not form a hierarchy" );
    }
    return skeleton;
  }

  bool ReadClips( const std::vector<uint64>& nodes, std::vector<AnimationClip>& clips )
  {
    const Json::Value* animations = Member( m_document.json, "animations" );
    if ( !animations )
    {
      return true;
    }
    if ( !animations->isArray() || animations->size() > MaxAnimations )
    {
      return Fail( "The animations are unusable" );
    }
    for ( const Json::Value& animation : *animations )
    {
      const Json::Value* channels = Member( animation, "channels" );
      if ( !channels || !channels->isArray() )
      {
        return Fail( "An animation has no channels" );
      }
      std::vector<JointTracks> tracks( nodes.size() );
      float duration = 0.0f;
      for ( const Json::Value& channel : *channels )
      {
        if ( !ReadChannel( animation, channel, nodes, tracks, duration ) )
        {
          return false;
        }
      }
      auto clip = AnimationClip::Create( String( animation, "name" ), duration, std::move( tracks ) );
      if ( !clip )
      {
        return Fail( "An animation's keys are unusable" );
      }
      clips.push_back( std::move( *clip ) );
    }
    return true;
  }

  bool ReadChannel( const Json::Value& animation, const Json::Value& channel, const std::vector<uint64>& nodes,
                    std::vector<JointTracks>& tracks, float& duration )
  {
    const Json::Value* target = Member( channel, "target" );
    const auto samplerIndex = AsIndex( Member( channel, "sampler" ) );
    const Json::Value* sampler = samplerIndex ? Element( animation, "samplers", *samplerIndex ) : nullptr;
    if ( !target || !sampler )
    {
      return Fail( "An animation channel has no target or sampler" );
    }
    const std::string interpolation =
      Member( *sampler, "interpolation" ) ? String( *sampler, "interpolation" ) : "LINEAR";
    if ( interpolation != "LINEAR" && interpolation != "STEP" )
    {
      return Fail( "Only linear and step interpolation are supported, not cubic spline" );
    }

    const auto times = ReadAccessor( m_document, Member( *sampler, "input" ), "SCALAR", 1, { Float } );
    if ( !times )
    {
      return false;
    }
    m_totalKeys += times->count;
    if ( m_totalKeys > MaxTotalKeys )
    {
      return Fail( "The animations are too large" );
    }
    std::vector<float> keys( times->count );
    for ( uint64 i = 0; i < times->count; ++i )
    {
      std::memcpy( &keys[i], times->At( i ), sizeof( float ) );
      if ( !std::isfinite( keys[i] ) )
      {
        return Fail( "An animation time is not finite" );
      }
      duration = ( std::max )( duration, keys[i] );
    }

    // Channels for morph weights, or for nodes that are not joints of this skin, move nothing here.
    const std::string path = String( *target, "path" );
    const auto node = AsIndex( Member( *target, "node" ) );
    const auto found = node ? std::ranges::find( nodes, *node ) : nodes.end();
    if ( found == nodes.end() || ( path != "translation" && path != "rotation" && path != "scale" ) )
    {
      return true;
    }
    JointTracks& joint = tracks[static_cast<std::size_t>( found - nodes.begin() )];

    const bool rotation = path == "rotation";
    const auto values =
      ReadAccessor( m_document, Member( *sampler, "output" ), rotation ? "VEC4" : "VEC3", rotation ? 4 : 3, { Float } );
    if ( !values || values->count != times->count )
    {
      return Fail( "An animation channel's values are unusable" );
    }

    const auto fill = [&]( auto& track, auto make )
    {
      if ( !track.times.empty() )
      {
        return Fail( "An animation moves a joint twice" );
      }
      track.times = keys;
      track.interpolation = interpolation == "STEP" ? Interpolation::Step : Interpolation::Linear;
      for ( uint64 i = 0; i < values->count; ++i )
      {
        float v[4] = {};
        std::memcpy( v, values->At( i ), ( rotation ? 4 : 3 ) * sizeof( float ) );
        track.values.push_back( make( v ) );
      }
      return true;
    };
    const auto vector = []( const float* v ) { return Vector4( v[0], v[1], v[2] ); };
    if ( rotation )
    {
      return fill( joint.rotation, []( const float* v ) { return Quaternion( v[0], v[1], v[2], v[3] ); } );
    }
    return fill( path == "scale" ? joint.scale : joint.translation, vector );
  }

  static bool ReadPose( const Json::Value& node, JointPose& pose )
  {
    std::array<float, 3> t{ 0, 0, 0 }, s{ 1, 1, 1 };
    std::array<float, 4> q{ 0, 0, 0, 1 };
    if ( !Numbers( node, "translation", t ) || !Numbers( node, "rotation", q ) || !Numbers( node, "scale", s ) )
    {
      return false;
    }
    pose.translation = Vector4( t[0], t[1], t[2] );
    pose.rotation = Quaternion( q[0], q[1], q[2], q[3] );
    pose.scale = Vector4( s[0], s[1], s[2] );
    return true;
  }

  /// glTF lists a matrix by columns.
  static Matrix4 ToMatrix4( const float* m )
  {
    return Matrix4( m[0], m[4], m[8], m[12], m[1], m[5], m[9], m[13], m[2], m[6], m[10], m[14], m[3], m[7], m[11],
                    m[15] );
  }

  const Document& m_document;
  std::vector<std::optional<uint64>> m_parents;
  std::size_t m_totalKeys = 0;
};

/// Splits a .glb container into its JSON and binary chunks.
bool ReadGlb( std::span<const uint8> file, std::span<const uint8>& json, std::span<const uint8>& binary )
{
  const auto read = [&]( std::size_t offset )
  {
    uint32 value = 0;
    std::memcpy( &value, file.data() + offset, sizeof( value ) );
    return value;
  };
  constexpr uint32 JsonChunk = 0x4E4F534A;
  constexpr uint32 BinaryChunk = 0x004E4942;

  if ( file.size() < 20 || read( 4 ) != 2 || read( 8 ) > file.size() )
  {
    return false;
  }
  const std::size_t end = read( 8 );
  std::size_t offset = 12;
  while ( offset + 8 <= end )
  {
    const std::size_t length = read( offset );
    const uint32 type = read( offset + 4 );
    offset += 8;
    if ( length > end - offset )
    {
      return false;
    }
    if ( type == JsonChunk && json.empty() )
    {
      json = file.subspan( offset, length );
    }
    else if ( type == BinaryChunk && binary.empty() )
    {
      binary = file.subspan( offset, length );
    }
    offset += length;
  }
  return !json.empty();
}

bool ReadDocument( std::span<const uint8> file, const GltfResourceReader& readResource, Document& document )
{
  std::span<const uint8> text = file;
  std::span<const uint8> binary;
  if ( file.size() >= 4 && std::memcmp( file.data(), "glTF", 4 ) == 0 )
  {
    text = {};
    if ( !ReadGlb( file, text, binary ) )
    {
      return Fail( "The .glb container is malformed" );
    }
  }

  Json::CharReaderBuilder builder;
  builder["allowComments"] = false;
  builder["failIfExtra"] = true;
  const std::unique_ptr<Json::CharReader> reader( builder.newCharReader() );
  const char* first = reinterpret_cast<const char*>( text.data() );
  std::string errors;
  // JSON has no slash outside a string, so IsShallow can reject comments outright.
  if ( text.empty() || !IsShallow( text ) || !reader->parse( first, first + text.size(), &document.json, &errors ) )
  {
    return Fail( "The file is not JSON that can be read" );
  }

  const Json::Value* asset = Member( document.json, "asset" );
  if ( !asset || !String( *asset, "version" ).starts_with( "2." ) )
  {
    return Fail( "The file is not glTF 2" );
  }
  if ( const Json::Value* required = Member( document.json, "extensionsRequired" );
       required && ( !required->isArray() || !required->empty() ) )
  {
    return Fail( "The file requires an extension, and none are supported" );
  }

  const Json::Value* buffers = Member( document.json, "buffers" );
  if ( !buffers || !buffers->isArray() || buffers->empty() || buffers->size() > MaxPrimitives )
  {
    return Fail( "The file has no buffers" );
  }
  std::size_t total = 0;
  for ( Json::ArrayIndex i = 0; i < buffers->size(); ++i )
  {
    const Json::Value& json = ( *buffers )[i];
    const auto length = AsIndex( Member( json, "byteLength" ) );
    std::optional<std::vector<uint8>> bytes;
    if ( Member( json, "uri" ) )
    {
      bytes = ReadUri( String( json, "uri" ), readResource );
    }
    else if ( i == 0 && !binary.empty() )
    {
      bytes.emplace( binary.begin(), binary.end() );
    }
    if ( !length || !bytes || bytes->size() < *length )
    {
      return Fail( "A buffer is missing or shorter than it says" );
    }
    bytes->resize( *length );
    total += bytes->size();
    if ( total > MaxFileBytes )
    {
      return Fail( "The buffers are too large" );
    }
    document.buffers.push_back( std::move( *bytes ) );
  }
  return true;
}

std::optional<std::vector<uint8>> ReadWholeFile( FileSystem& fileSystem, const std::string& path )
{
  File* file = fileSystem.Open( NE_DEFAULT_ROOTDEVICE, path );
  if ( !file )
  {
    return std::nullopt;
  }
  file->SeekToEnd();
  const std::size_t length = file->Tell();
  file->Seek( 0 );

  std::optional<std::vector<uint8>> bytes;
  if ( length <= MaxFileBytes )
  {
    bytes.emplace( length );
    if ( length != 0 && file->Read( bytes->data(), length ) != length )
    {
      bytes.reset();
    }
  }
  fileSystem.Close( file );
  return bytes;
}

} // namespace

std::optional<GltfModel> Nebulae::ParseGltf( std::span<const uint8> file, const GltfResourceReader& readResource )
{
  Document document;
  GltfModel model;
  if ( !ReadDocument( file, readResource, document ) || !ReadMaterials( document, readResource, model ) ||
       !SkinReader( document ).Read( model ) || !SceneReader( document, model ).Read() )
  {
    return std::nullopt;
  }
  if ( model.primitives.empty() )
  {
    Fail( "The file has nothing to draw" );
    return std::nullopt;
  }
  return model;
}

std::optional<GltfModel> Nebulae::LoadGltf( FileSystem& fileSystem, const std::string& path )
{
  const auto file = ReadWholeFile( fileSystem, path );
  if ( !file )
  {
    NE_LOG_WARN( "Gltf", "Could not read '%s'", path.c_str() );
    return std::nullopt;
  }
  const std::string directory = path.substr( 0, path.find_last_of( '/' ) + 1 );
  return ParseGltf( *file, [&]( const std::string& uri ) { return ReadWholeFile( fileSystem, directory + uri ); } );
}
