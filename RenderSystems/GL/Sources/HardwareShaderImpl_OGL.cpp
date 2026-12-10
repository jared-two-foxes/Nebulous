#include "Includes/HardwareShaderImpl_OGL.h"
#include <Includes/GLContext.h>

#include <Nebulae/Alpha/Texture/Texture.h>
#include <Nebulae/Common/FileSystem/FileSystem.h>


PFNGLCOMPILESHADERPROC glCompileShaderProc = NULL;
PFNGLCREATESHADERPROC glCreateShaderProc = NULL;
PFNGLDELETESHADERPROC glDeleteShaderProc = NULL;
PFNGLGETSHADERIVPROC glGetShaderivProc = NULL;
PFNGLGETSHADERINFOLOGPROC glGetShaderInfoLogProc = NULL;
PFNGLSHADERSOURCEPROC glShaderSourceProc = NULL;

using namespace Nebulae;


// A boring utility function which opens a file and extracts the contents.
char* file_contents( File& file, GLint* iLength )
{
  char* szBuffer;

  file.SeekToEnd();
  ( *iLength ) = (GLint)file.Tell();
  file.Seek( 0 );

  szBuffer = new char[*iLength + 1];
  file.Read( szBuffer, *iLength );
  szBuffer[*iLength] = '\0';

  return szBuffer;
}


void HardwareShaderImpl_OGL::initiateFunctions( const GLContext& context )
{
  glCompileShaderProc = context.LoadProc<PFNGLCOMPILESHADERPROC>( "glCompileShader" );
  glCreateShaderProc = context.LoadProc<PFNGLCREATESHADERPROC>( "glCreateShader" );
  glDeleteShaderProc = context.LoadProc<PFNGLDELETESHADERPROC>( "glDeleteShader" );
  glGetShaderivProc = context.LoadProc<PFNGLGETSHADERIVPROC>( "glGetShaderiv" );
  glGetShaderInfoLogProc = context.LoadProc<PFNGLGETSHADERINFOLOGPROC>( "glGetShaderInfoLog" );
  glShaderSourceProc = context.LoadProc<PFNGLSHADERSOURCEPROC>( "glShaderSource" );
}

HardwareShaderImpl_OGL::HardwareShaderImpl_OGL( const std::string& strFileName, HardwareShaderType eType )
  : HardwareShaderImpl( strFileName, eType ), m_iHandle( 0 )
{
}


HardwareShaderImpl_OGL::~HardwareShaderImpl_OGL() {}


bool HardwareShaderImpl_OGL::Load( File& is )
///
/// @todo [jared.watt 13.02.2014]
///   This will only cater for Vertex and Fragment shaders at this point.
///
{
  //
  // Initial Setup.
  //
  GLenum type = m_type == PIXEL_SHADER ? GL_FRAGMENT_SHADER : GL_VERTEX_SHADER;

  m_iHandle = glCreateShaderProc( type );
  CheckForGLError();

  //
  // Apply the Shader source.
  //
  GLint iFileLen;
  char* szFileContents = file_contents( is, &iFileLen );
  glShaderSourceProc( m_iHandle, 1, (const GLchar**)&szFileContents, NULL );
  CheckForGLError();

  delete[] szFileContents;


  //
  // Compile the shader source.
  //
  glCompileShaderProc( m_iHandle );
  CheckForGLError();

  GLint iStatus;
  glGetShaderivProc( m_iHandle, GL_COMPILE_STATUS, &iStatus );
  if ( iStatus == GL_FALSE )
  {
    std::string msg = "Failed to compile shader '" + m_fileName + "':\n";

    GLint iLen;
    glGetShaderivProc( m_iHandle, GL_INFO_LOG_LENGTH, &iLen );

    char* szLog = new char[iLen];
    glGetShaderInfoLogProc( m_iHandle, iLen, NULL, szLog );
    msg += szLog;
    delete[] szLog;

    NE_LOG_ERROR( "RenderSystem", "%s", msg.c_str() );

    glDeleteShaderProc( m_iHandle );

    return false;
  }

  return true;
}
