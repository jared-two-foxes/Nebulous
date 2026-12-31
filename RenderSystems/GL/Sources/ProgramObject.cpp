
#include "Includes/ProgramObject.h"
#include <Includes/GLContext.h>
#include "Includes/HardwareShaderImpl_OGL.h"
#include <Nebulae/Alpha/Shaders/UniformLookup.h>

PFNGLATTACHSHADERPROC glAttachShaderProc = NULL;
PFNGLCREATEPROGRAMPROC glCreateProgramProc = NULL;
PFNGLDELETEPROGRAMPROC glDeleteProgramProc = NULL;
PFNGLDETACHSHADERPROC glDetachShaderProc = NULL;
PFNGLGETPROGRAMIVPROC glGetProgramivProc = NULL;
PFNGLGETPROGRAMINFOLOGPROC glGetProgramInfoLogProc = NULL;
PFNGLLINKPROGRAMPROC glLinkProgramProc = NULL;
PFNGLUSEPROGRAMPROC glUseProgramProc = NULL;
PFNGLGETACTIVEUNIFORMPROC glGetActiveUniformProc = NULL;
PFNGLGETUNIFORMLOCATIONPROC glGetUniformLocationProc = NULL;

using namespace Nebulae;


void ProgramObject::initiateFunctions( const GLContext& context )
{
  glAttachShaderProc = context.LoadProc<PFNGLATTACHSHADERPROC>( "glAttachShader" );
  glCreateProgramProc = context.LoadProc<PFNGLCREATEPROGRAMPROC>( "glCreateProgram" );
  glDeleteProgramProc = context.LoadProc<PFNGLDELETEPROGRAMPROC>( "glDeleteProgram" );
  glDetachShaderProc = context.LoadProc<PFNGLDETACHSHADERPROC>( "glDetachShader" );
  glLinkProgramProc = context.LoadProc<PFNGLLINKPROGRAMPROC>( "glLinkProgram" );
  glGetProgramivProc = context.LoadProc<PFNGLGETPROGRAMIVPROC>( "glGetProgramiv" );
  glGetProgramInfoLogProc = context.LoadProc<PFNGLGETPROGRAMINFOLOGPROC>( "glGetProgramInfoLog" );
  glUseProgramProc = context.LoadProc<PFNGLUSEPROGRAMPROC>( "glUseProgram" );
  glGetActiveUniformProc = context.LoadProc<PFNGLGETACTIVEUNIFORMPROC>( "glGetActiveUniform" );
  glGetUniformLocationProc = context.LoadProc<PFNGLGETUNIFORMLOCATIONPROC>( "glGetUniformLocation" );
}


UniformType ConvertGLUnformTypeToNebulaeType( GLenum type )
{
  switch ( type )
  {
  case GL_FLOAT:
    return UT_FLOAT1;
  case GL_FLOAT_VEC2:
    return UT_FLOAT2;
  case GL_FLOAT_VEC3:
    return UT_FLOAT3;
  case GL_FLOAT_VEC4:
    return UT_FLOAT4;
  case GL_INT:
    return UT_INT1;
  case GL_INT_VEC2:
    return UT_INT2;
  case GL_INT_VEC3:
    return UT_INT3;
  case GL_INT_VEC4:
    return UT_INT4;
  case GL_BOOL:
    return UT_INT1;
  case GL_BOOL_VEC2:
    return UT_INT2;
  case GL_BOOL_VEC3:
    return UT_INT3;
  case GL_BOOL_VEC4:
    return UT_INT4;
  case GL_FLOAT_MAT2:
    return UT_MATRIX_2X2;
  case GL_FLOAT_MAT3:
    return UT_MATRIX_3X3;
  case GL_FLOAT_MAT4:
    return UT_MATRIX_4X4;
  case GL_SAMPLER_2D:
    return UT_SAMPLER2D;
  case GL_SAMPLER_CUBE:
    return UT_SAMPLERCUBE;
  }

  return UT_UNKNOWN;
}

// constructor
ProgramObject::ProgramObject( HardwareShader* vertexShader, HardwareShader* fragmentShader )
  : m_handle( 0 ), m_vertexShader( vertexShader ), m_fragmentShader( fragmentShader )
{
}

// destructor
ProgramObject::~ProgramObject()
{
  if ( m_handle != NULL )
  {
    glDeleteProgramProc( m_handle );
    CheckForGLError();
  }
  m_handle = 0;
}


GLuint ProgramObject::GetHandle() const { return m_handle; }


HardwareShader* ProgramObject::GetVertexShader() const { return m_vertexShader; }


HardwareShader* ProgramObject::GetFragmentShader() const { return m_fragmentShader; }


const UniformDefinitionBase ProgramObject::FindUniformByName( const char* name ) const
{
  // GL reflects an array by its first element ("bones[0]"), so accept the base name as well.
  const auto it = FindUniformDefinition( m_uniformDefinitions, name );
  if ( it == m_uniformDefinitions.end() )
  {
    return UniformDefinitionBase();
  }

  return it->second;
}


bool ProgramObject::Load()
{
  m_handle = glCreateProgramProc();
  CheckForGLError();

  // Attach the vertex shader.
  HardwareShaderImpl_OGL* shaderImpl = static_cast<HardwareShaderImpl_OGL*>( m_vertexShader->GetImpl() );
  NE_ASSERT( shaderImpl != NULL, "VertexShader has no Implementation object" );
  glAttachShaderProc( m_handle, shaderImpl->GetHandle() );
  CheckForGLError();

  // Attach the pixel shader.
  shaderImpl = static_cast<HardwareShaderImpl_OGL*>( m_fragmentShader->GetImpl() );
  NE_ASSERT( shaderImpl != NULL, "PixelShader has no Implementation object" );
  glAttachShaderProc( m_handle, shaderImpl->GetHandle() );
  CheckForGLError();

  // Attempt to link the program.
  glLinkProgramProc( m_handle );
  CheckForGLError();

  // Check if link was successful.
  GLint iStatus;
  glGetProgramivProc( m_handle, GL_LINK_STATUS, &iStatus );
  if ( iStatus == GL_FALSE )
  {
    std::string msg = "Failed to link program:\n";

    GLint iLen;
    glGetProgramivProc( m_handle, GL_INFO_LOG_LENGTH, &iLen );

    char* szLog = new char[iLen];
    glGetProgramInfoLogProc( m_handle, iLen, NULL, szLog );
    msg += szLog;
    delete[] szLog;

    NE_LOG_ERROR( "RenderSystem", "%s", msg.c_str() );

    return false;
  }

  // Since OpenGL isnt guarenteed to finalise the generation of the shader program until its 'bound' we will fake bind
  // it now.
  glUseProgramProc( m_handle );
  CheckForGLError();

  //
  // Populate the uniform definition map with active uniforms.
  //
  int totalActiveUniforms = -1;
  glGetProgramivProc( m_handle, GL_ACTIVE_UNIFORMS, &totalActiveUniforms );
  for ( int i = 0; i < totalActiveUniforms; ++i )
  {
    GLenum type = GL_ZERO;
    GLint nameLen = -1, num = -1;
    char name[100];

    glGetActiveUniformProc( m_handle, GLuint( i ), sizeof( name ) - 1, &nameLen, &num, &type, name );

    name[nameLen] = 0;

    GLuint location = glGetUniformLocationProc( m_handle, name );
    if ( location == static_cast<GLuint>( -1 ) )
    {
      continue; // build-in uniform, skip
    }

    UniformDefinitionBase definition;
    definition.type = ConvertGLUnformTypeToNebulaeType( type );
    definition.logicalIndex = location;
    definition.elementSize = UniformDefinitionBase::GetElementSize( definition.type, false );
    definition.arraySize = num;

    m_uniformDefinitions.insert( std::pair<std::string, UniformDefinitionBase>( name, definition ) );
  }

  return true;
}


void ProgramObject::UseProgram()
{
  NE_ASSERT( m_handle != 0, "Attempting to set a ProgramObject which is not intialized" );
  glUseProgramProc( m_handle );
  CheckForGLError();
}
