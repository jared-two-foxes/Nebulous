// Matrix array binding with stubbed GL entry points. Nothing is drawn: see tests/AlphaMatrixArrayGL_test.cpp for
// the real OpenGL run.

#include <gtest/gtest.h>

#include <Nebulae/Alpha/RenderStream/RenderStream.h>
#include <Nebulae/Alpha/Shaders/UniformBinder.h>

#include <Includes/ProgramObject.h>
#include <Includes/RenderSystem_OGL.h>

#include <cstdint>
#include <string>
#include <vector>

extern PFNGLUNIFORM2FVPROC glUniform2fvProc;
extern PFNGLUNIFORM4FVPROC glUniform4fvProc;
extern PFNGLUNIFORMMATRIX3FVPROC glUniformMatrix3fvProc;
extern PFNGLUNIFORMMATRIX4FVPROC glUniformMatrix4fvProc;

namespace
{

using namespace Nebulae;

struct Upload
{
  int location = -1;
  int count = 0;
  bool transpose = false;
  std::vector<float> values;
};

std::vector<Upload> g_uploads;

void Record( GLint location, GLsizei count, bool transpose, const GLfloat* values, std::size_t elements )
{
  g_uploads.push_back( { location, count, transpose, { values, values + elements * count } } );
}

void APIENTRY Capture2fv( GLint location, GLsizei count, const GLfloat* values )
{
  Record( location, count, false, values, 2 );
}
void APIENTRY Capture4fv( GLint location, GLsizei count, const GLfloat* values )
{
  Record( location, count, false, values, 4 );
}
void APIENTRY CaptureMatrix3( GLint location, GLsizei count, GLboolean transpose, const GLfloat* values )
{
  Record( location, count, transpose == GL_TRUE, values, 9 );
}
void APIENTRY CaptureMatrix4( GLint location, GLsizei count, GLboolean transpose, const GLfloat* values )
{
  Record( location, count, transpose == GL_TRUE, values, 16 );
}

class ReflectedProgram : public ProgramObject
{
public:
  ReflectedProgram() : ProgramObject( nullptr, nullptr ) {}

  void Add( const std::string& name, UniformType type, std::size_t location, std::size_t arraySize )
  {
    UniformDefinitionBase definition;
    definition.type = type;
    definition.logicalIndex = location;
    definition.arraySize = arraySize;
    m_uniformDefinitions[name] = definition;
  }
};

Matrix4 Numbered4( float base )
{
  return Matrix4( base + 0, base + 1, base + 2, base + 3, base + 4, base + 5, base + 6, base + 7, base + 8, base + 9,
                  base + 10, base + 11, base + 12, base + 13, base + 14, base + 15 );
}

Matrix3 Numbered3( float base )
{
  return Matrix3( base + 0, base + 1, base + 2, base + 3, base + 4, base + 5, base + 6, base + 7, base + 8 );
}

std::vector<float> Sequence( float first, int count )
{
  std::vector<float> values;
  for ( int i = 0; i < count; ++i )
  {
    values.push_back( first + static_cast<float>( i ) );
  }
  return values;
}

void Append( RenderStream& stream, std::int32_t location, const UniformBinding& binding, std::size_t payloadBytes )
{
  PacketSetUniform packet{};
  packet.header.type = PT_SetUniform;
  packet.write = { location, binding.type, binding.arraySize, static_cast<std::uint16_t>( payloadBytes ) };
  stream.WritePayload( packet, binding.payload.data(), payloadBytes );
}

class MatrixArrayBinding : public ::testing::Test
{
protected:
  void SetUp() override
  {
    m_old2fv = glUniform2fvProc;
    m_old4fv = glUniform4fvProc;
    m_oldMatrix3 = glUniformMatrix3fvProc;
    m_oldMatrix4 = glUniformMatrix4fvProc;
    glUniform2fvProc = &Capture2fv;
    glUniform4fvProc = &Capture4fv;
    glUniformMatrix3fvProc = &CaptureMatrix3;
    glUniformMatrix4fvProc = &CaptureMatrix4;
    g_uploads.clear();

    UniformDefinitionBase bones;
    bones.type = UT_MATRIX_4X4;
    bones.logicalIndex = 3;
    bones.arraySize = 2;
    m_schema["u_bones[0]"] = bones;

    UniformDefinitionBase normals;
    normals.type = UT_MATRIX_3X3;
    normals.logicalIndex = 11;
    normals.arraySize = 2;
    m_schema["u_normals[0]"] = normals;

    m_binder.SetSchema( &m_schema );
  }

  void TearDown() override
  {
    glUniform2fvProc = m_old2fv;
    glUniform4fvProc = m_old4fv;
    glUniformMatrix3fvProc = m_oldMatrix3;
    glUniformMatrix4fvProc = m_oldMatrix4;
  }

  UniformDefinitionMap m_schema;
  UniformBinder m_binder;

private:
  PFNGLUNIFORM2FVPROC m_old2fv = nullptr;
  PFNGLUNIFORM4FVPROC m_old4fv = nullptr;
  PFNGLUNIFORMMATRIX3FVPROC m_oldMatrix3 = nullptr;
  PFNGLUNIFORMMATRIX4FVPROC m_oldMatrix4 = nullptr;
};

TEST_F( MatrixArrayBinding, ProgramLookupAcceptsBaseNameAndFirstElement )
{
  ReflectedProgram program;
  program.Add( "u_bones[0]", UT_MATRIX_4X4, 3, 2 );
  program.Add( "u_tint", UT_FLOAT4, 9, 1 );

  for ( const char* name : { "u_bones", "u_bones[0]" } )
  {
    const UniformDefinitionBase found = program.FindUniformByName( name );
    ASSERT_TRUE( found.IsValid() ) << name;
    EXPECT_EQ( 3u, found.logicalIndex );
    EXPECT_EQ( 2u, found.arraySize );
  }
  EXPECT_EQ( 9u, program.FindUniformByName( "u_tint" ).logicalIndex );
  EXPECT_FALSE( program.FindUniformByName( "u_bones[1]" ).IsValid() );
  EXPECT_FALSE( program.FindUniformByName( "u_missing" ).IsValid() );
}

TEST_F( MatrixArrayBinding, SetArrayReachesGLWithCountTransposeAndRowMajorPayload )
{
  const Matrix4 bones[2] = { Numbered4( 100 ), Numbered4( 200 ) };
  const Matrix3 normals[2] = { Numbered3( 300 ), Numbered3( 400 ) };
  ASSERT_TRUE( m_binder.SetArray( "u_bones", bones, 2 ) );
  ASSERT_TRUE( m_binder.SetArray( "u_normals", normals, 2 ) );

  RenderStream stream;
  Append( stream, 3, m_binder.GetBindings()[0], m_binder.GetBindings()[0].payload.size() );
  Append( stream, 11, m_binder.GetBindings()[1], m_binder.GetBindings()[1].payload.size() );
  RenderSystem_OGL renderer( nullptr, nullptr );
  renderer.ExecuteStream( stream );

  ASSERT_EQ( 2u, g_uploads.size() );
  std::vector<float> expected4 = Sequence( 100, 16 );
  const std::vector<float> second4 = Sequence( 200, 16 );
  expected4.insert( expected4.end(), second4.begin(), second4.end() );
  EXPECT_EQ( 3, g_uploads[0].location );
  EXPECT_EQ( 2, g_uploads[0].count );
  EXPECT_TRUE( g_uploads[0].transpose );
  EXPECT_EQ( expected4, g_uploads[0].values );

  std::vector<float> expected3 = Sequence( 300, 9 );
  const std::vector<float> second3 = Sequence( 400, 9 );
  expected3.insert( expected3.end(), second3.begin(), second3.end() );
  EXPECT_EQ( 11, g_uploads[1].location );
  EXPECT_EQ( 2, g_uploads[1].count );
  EXPECT_TRUE( g_uploads[1].transpose );
  EXPECT_EQ( expected3, g_uploads[1].values );
}

TEST_F( MatrixArrayBinding, InvalidLengthsAndDefinitionsLeaveTheBindingUnchanged )
{
  const Matrix4 bones[2] = { Numbered4( 100 ), Numbered4( 200 ) };
  const Matrix3 normals[2] = { Numbered3( 300 ), Numbered3( 400 ) };
  ASSERT_TRUE( m_binder.SetArray( "u_bones", bones, 2 ) );
  const std::vector<std::uint8_t> accepted = m_binder.GetBindings()[0].payload;

  EXPECT_FALSE( m_binder.SetArray( "u_bones", bones, 0 ) );
  EXPECT_FALSE( m_binder.SetArray<Matrix4>( "u_bones", nullptr, 2 ) );
  EXPECT_FALSE( m_binder.SetArray( "u_bones", normals, 2 ) ); // mismatched type
  EXPECT_FALSE( m_binder.SetArray( "u_missing", bones, 2 ) );

  ASSERT_EQ( 1u, m_binder.GetBindings().size() );
  EXPECT_EQ( 2, m_binder.GetBindings()[0].arraySize );
  EXPECT_EQ( accepted, m_binder.GetBindings()[0].payload );
}

TEST_F( MatrixArrayBinding, MalformedPacketsAreSkippedAndLaterUploadsStillRun )
{
  const Matrix4 bones[2] = { Numbered4( 100 ), Numbered4( 200 ) };
  ASSERT_TRUE( m_binder.SetArray( "u_bones", bones, 2 ) );
  const UniformBinding& valid = m_binder.GetBindings()[0];

  RenderStream stream;
  Append( stream, 3, valid, sizeof( Matrix4 ) ); // one matrix of payload for a count of two
  UniformBinding tooFew = valid;
  tooFew.arraySize = 1; // two matrices of payload for a count of one
  Append( stream, 3, tooFew, valid.payload.size() );
  Append( stream, 3, valid, valid.payload.size() );
  RenderSystem_OGL renderer( nullptr, nullptr );
  renderer.ExecuteStream( stream );

  ASSERT_EQ( 1u, g_uploads.size() );
  EXPECT_EQ( 2, g_uploads[0].count );
}

TEST_F( MatrixArrayBinding, ImmediateSettersUploadOneValueForAnArrayDefinition )
{
  RenderSystem_OGL renderer( nullptr, nullptr );
  const auto array = []( auto definition )
  {
    definition.logicalIndex = 5;
    definition.arraySize = 4;
    return definition;
  };

  auto vector2 = array( UniformDefinition<Vector2>() );
  auto vector4 = array( UniformDefinition<Vector4>() );
  auto matrix3 = array( UniformDefinition<Matrix3>() );
  auto matrix4 = array( UniformDefinition<Matrix4>() );
  renderer.SetUniformBinding( vector2, Vector2( 1, 2 ) );
  renderer.SetUniformBinding( vector4, Vector4( 1, 2, 3, 4 ) );
  renderer.SetUniformBinding( matrix3, Numbered3( 0 ) );
  renderer.SetUniformBinding( matrix4, Numbered4( 0 ) );

  ASSERT_EQ( 4u, g_uploads.size() );
  for ( const Upload& upload : g_uploads )
  {
    EXPECT_EQ( 1, upload.count );
  }
}

} // namespace
