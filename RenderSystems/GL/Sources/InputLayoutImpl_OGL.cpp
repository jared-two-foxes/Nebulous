
#include "Includes/InputLayoutImpl_OGL.h"
#include <Includes/GLContext.h>
#include "Includes/ProgramObject.h"

#include <Nebulae/Alpha/InputLayout/VertexDeceleration.h>


#define BUFFER_OFFSET( i ) ( (void*)( i ) )


PFNGLDISABLEVERTEXATTRIBARRAYPROC glDisableVertexAttribArrayProc = NULL;
PFNGLENABLEVERTEXATTRIBARRAYPROC glEnableVertexAttribArrayProc = NULL;
PFNGLGETATTRIBLOCATIONPROC glGetAttribLocationProc = NULL;
PFNGLVERTEXATTRIBPOINTERPROC glVertexAttribPointerProc = NULL;

using namespace Nebulae;

void InputLayoutImpl_OGL::initiateFunctions( const GLContext& context )
{
  glDisableVertexAttribArrayProc = context.LoadProc<PFNGLDISABLEVERTEXATTRIBARRAYPROC>( "glDisableVertexAttribArray" );
  glEnableVertexAttribArrayProc = context.LoadProc<PFNGLENABLEVERTEXATTRIBARRAYPROC>( "glEnableVertexAttribArray" );
  glGetAttribLocationProc = context.LoadProc<PFNGLGETATTRIBLOCATIONPROC>( "glGetAttribLocation" );
  glVertexAttribPointerProc = context.LoadProc<PFNGLVERTEXATTRIBPOINTERPROC>( "glVertexAttribPointer" );
}

// constructor
InputLayoutImpl_OGL::InputLayoutImpl_OGL( const VertexDeceleration* vertexDecl, const HardwareShader* pVertexShader )
  : InputLayoutImpl( vertexDecl, pVertexShader )
{
}

// destructor
InputLayoutImpl_OGL::~InputLayoutImpl_OGL() {}


bool InputLayoutImpl_OGL::Load() { return true; }


void InputLayoutImpl_OGL::Bind( ProgramObject* programObject )
{
  GLuint iHandle = programObject->GetHandle();
  std::size_t iStride = m_vertexDecl->GetVertexSize();

  // @note [jared.watt] Vertex Array should already be bound at this point so just
  // setup the input layout.
  GLint iSize = 4;
  GLenum iFormat = GL_FLOAT;
  for ( int i = 0, n = m_vertexDecl->GetElementCount(); i < n; ++i )
  {
    VertexElement* pElement = m_vertexDecl->GetVertexElement( i );

    switch ( pElement->Format )
    {
    case VET_FLOAT1:
      iFormat = GL_FLOAT;
      iSize = 1;
      break;
    case VET_FLOAT2:
      iFormat = GL_FLOAT;
      iSize = 2;
      break;
    case VET_FLOAT3:
      iFormat = GL_FLOAT;
      iSize = 3;
      break;
    case VET_FLOAT4:
      iFormat = GL_FLOAT;
      iSize = 4;
      break;
    case VET_SHORT1:
      iFormat = GL_SHORT;
      iSize = 1;
      break;
    case VET_SHORT2:
      iFormat = GL_SHORT;
      iSize = 2;
      break;
    case VET_SHORT3:
      iFormat = GL_SHORT;
      iSize = 3;
      break;
    case VET_SHORT4:
      iFormat = GL_SHORT;
      iSize = 4;
      break;
    case VET_UBYTE4:
      iFormat = GL_BYTE;
      iSize = 4;
      break;
    }

    if ( pElement->Semantic == VES_POSITION )
    {
      int iPositionLocation = glGetAttribLocationProc( iHandle, "a_vertex" );
      if ( -1 != iPositionLocation )
      {
        glVertexAttribPointerProc( iPositionLocation, iSize, iFormat, GL_FALSE, (GLsizei)iStride,
                               BUFFER_OFFSET( pElement->AlignedByteOffset ) );
        glEnableVertexAttribArrayProc( iPositionLocation );
      }
    }
    else if ( pElement->Semantic == VES_NORMAL )
    {
      int iNormalLocation = glGetAttribLocationProc( iHandle, "a_normal" );
      if ( -1 != iNormalLocation )
      {
        glVertexAttribPointerProc( iNormalLocation, iSize, iFormat, GL_FALSE, (GLsizei)iStride,
                               BUFFER_OFFSET( pElement->AlignedByteOffset ) );
        glEnableVertexAttribArrayProc( iNormalLocation );
      }
    }
    else if ( pElement->Semantic == VES_TEXTURE_COORDINATES )
    {
      int iTexCoordLocation = glGetAttribLocationProc( iHandle, "a_texcoord" );
      if ( -1 != iTexCoordLocation )
      {
        glVertexAttribPointerProc( iTexCoordLocation, iSize, iFormat, GL_FALSE, (GLsizei)iStride,
                               BUFFER_OFFSET( pElement->AlignedByteOffset ) );
        glEnableVertexAttribArrayProc( iTexCoordLocation );
      }
    }
    else if ( pElement->Semantic == VES_BLEND_INDICES || pElement->Semantic == VES_BLEND_WEIGHTS )
    {
      const char* name = pElement->Semantic == VES_BLEND_INDICES ? "a_blendindices" : "a_blendweights";
      const int location = glGetAttribLocationProc( iHandle, name );
      if ( -1 != location )
      {
        glVertexAttribPointerProc( location, iSize, iFormat, GL_FALSE, (GLsizei)iStride,
                                   BUFFER_OFFSET( pElement->AlignedByteOffset ) );
        glEnableVertexAttribArrayProc( location );
      }
    }
    else if ( pElement->Semantic == VES_DIFFUSE )
    {
      int iDiffuseLocation = glGetAttribLocationProc( iHandle, "a_diffuse" );
      if ( -1 != iDiffuseLocation )
      {
        glVertexAttribPointerProc( iDiffuseLocation, iSize, iFormat, GL_FALSE, (GLsizei)iStride,
                               BUFFER_OFFSET( pElement->AlignedByteOffset ) );
        glEnableVertexAttribArrayProc( iDiffuseLocation );
      }
    }

    CheckForGLError();
  }
}