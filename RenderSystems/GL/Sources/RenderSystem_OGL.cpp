
#include "Includes/RenderSystem_OGL.h"

#include <Nebulae/Common/Window/Window.h>
#include <Includes/GLContext.h>
#include <algorithm>
#include <fstream>
#include <iomanip>
#include <iostream>

#include <Nebulae/Alpha/Shaders/UniformDefinition.h>
#include <Nebulae/Alpha/Shaders/UniformTypeHelpers.h>

#include <Includes/HardwareBufferImpl_OGL.h>
#include <Includes/HardwareShaderImpl_OGL.h>
#include <Includes/InputLayoutImpl_OGL.h>
#include <Includes/ProgramObject.h>
#include <Includes/SamplerImpl_OGL.h>
#include <Includes/TextureImpl_OGL.h>


PFNGLUNIFORM1FPROC glUniform1fProc = NULL;
PFNGLUNIFORM2FPROC glUniform2fProc = NULL;
PFNGLUNIFORM3FPROC glUniform3fProc = NULL;
PFNGLUNIFORM4FPROC glUniform4fProc = NULL;
PFNGLUNIFORM1IPROC glUniform1iProc = NULL;
PFNGLUNIFORM2IPROC glUniform2iProc = NULL;
PFNGLUNIFORM3IPROC glUniform3iProc = NULL;
PFNGLUNIFORM4IPROC glUniform4iProc = NULL;
PFNGLUNIFORM1FVPROC glUniform1fvProc = NULL;
PFNGLUNIFORM2FVPROC glUniform2fvProc = NULL;
PFNGLUNIFORM3FVPROC glUniform3fvProc = NULL;
PFNGLUNIFORM4FVPROC glUniform4fvProc = NULL;
PFNGLUNIFORM1IVPROC glUniform1ivProc = NULL;
PFNGLUNIFORM2IVPROC glUniform2ivProc = NULL;
PFNGLUNIFORM3IVPROC glUniform3ivProc = NULL;
PFNGLUNIFORM4IVPROC glUniform4ivProc = NULL;
PFNGLUNIFORMMATRIX2FVPROC glUniformMatrix2fvProc = NULL;
PFNGLUNIFORMMATRIX3FVPROC glUniformMatrix3fvProc = NULL;
PFNGLUNIFORMMATRIX4FVPROC glUniformMatrix4fvProc = NULL;
PFNGLACTIVETEXTUREPROC glActiveTextureProc = NULL;
PFNGLDRAWELEMENTSBASEVERTEXPROC glDrawElementsBaseVertexProc = NULL;

// GL 1.1 entry points are linked directly; keep stream calls replaceable for dispatch tests.
using GLBindTextureFunction = void( APIENTRY* )( GLenum, GLuint );
using GLDrawElementsFunction = void( APIENTRY* )( GLenum, GLsizei, GLenum, const void* );
GLBindTextureFunction glBindTextureForStream = &::glBindTexture;
GLDrawElementsFunction glDrawElementsForStream = &::glDrawElements;


#define BUFFER_OFFSET( x ) ( (char*)NULL + ( x ) )


using namespace Nebulae;


bool CheckForGLError()
{
  GLuint error = glGetError();

  NE_ASSERT( error == GL_NO_ERROR, "OpenGL error 0x%x (%u) detected", error, error );

  return error == GL_NO_ERROR;
}

RenderSystem_OGL::RenderSystem_OGL( FileSystemPtr fileSystem, WindowPtr window )
  : RenderSystem( fileSystem, window ),
    m_name( "gl3" ),
    m_OperationMode( 0 ),
    m_boundProgram( NULL )
{
}


RenderSystem_OGL::~RenderSystem_OGL()
{
  // GL resources must be destroyed before the context member is released.
  for ( auto* program : m_programObjects )
  {
    delete program;
  }
  DestroyResources();
}


const std::string& RenderSystem_OGL::GetName() const { return m_name; }


bool RenderSystem_OGL::Initiate()
{
  NE_LOG_TRACE( "RenderSystem", "Initiate() entered" );
  if ( IsInitialized() )
  {
    return true;
  }
  if ( !m_window )
  {
    return false;
  }
  auto context = CreateGLContext( *m_window );
  if ( !context || !context->MakeCurrent() )
  {
    NE_LOG_ERROR( "RenderSystem", "Cannot initialize the OpenGL context" );
    return false;
  }

  // Setup some basic OpenGl state calls
  SetClearColour( 0.0f, 0.0f, 0.0f, 0.0f );
  glClearDepth( 1.0f );
  CheckForGLError();
  glShadeModel( GL_SMOOTH );
  CheckForGLError();
  glEnable( GL_DEPTH_TEST );
  CheckForGLError();
  glDepthFunc( GL_LESS );
  CheckForGLError();
  glHint( GL_PERSPECTIVE_CORRECTION_HINT, GL_NICEST );
  CheckForGLError();
  glEnable( GL_CULL_FACE );
  CheckForGLError();

  int iHeight = m_window->GetHeight(), iWidth = m_window->GetWidth();
  if ( iHeight == 0 )
  {
    iHeight = 1;
  }

  glViewport( 0, 0, iWidth, iHeight );
  CheckForGLError();

  // Initialize the required opengl functions.
  HardwareBufferImpl_OGL::initiateFunctions( *context );
  HardwareShaderImpl_OGL::initiateFunctions( *context );
  InputLayoutImpl_OGL::initiateFunctions( *context );
  ProgramObject::initiateFunctions( *context );

  // Initialize the functions required by this class.
  glUniform1fProc = context->LoadProc<PFNGLUNIFORM1FPROC>( "glUniform1f" );
  glUniform2fProc = context->LoadProc<PFNGLUNIFORM2FPROC>( "glUniform2f" );
  glUniform3fProc = context->LoadProc<PFNGLUNIFORM3FPROC>( "glUniform3f" );
  glUniform4fProc = context->LoadProc<PFNGLUNIFORM4FPROC>( "glUniform4f" );
  glUniform1iProc = context->LoadProc<PFNGLUNIFORM1IPROC>( "glUniform1i" );
  glUniform2iProc = context->LoadProc<PFNGLUNIFORM2IPROC>( "glUniform2i" );
  glUniform3iProc = context->LoadProc<PFNGLUNIFORM3IPROC>( "glUniform3i" );
  glUniform4iProc = context->LoadProc<PFNGLUNIFORM4IPROC>( "glUniform4i" );
  glUniform1fvProc = context->LoadProc<PFNGLUNIFORM1FVPROC>( "glUniform1fv" );
  glUniform2fvProc = context->LoadProc<PFNGLUNIFORM2FVPROC>( "glUniform2fv" );
  glUniform3fvProc = context->LoadProc<PFNGLUNIFORM3FVPROC>( "glUniform3fv" );
  glUniform4fvProc = context->LoadProc<PFNGLUNIFORM4FVPROC>( "glUniform4fv" );
  glUniform1ivProc = context->LoadProc<PFNGLUNIFORM1IVPROC>( "glUniform1iv" );
  glUniform2ivProc = context->LoadProc<PFNGLUNIFORM2IVPROC>( "glUniform2iv" );
  glUniform3ivProc = context->LoadProc<PFNGLUNIFORM3IVPROC>( "glUniform3iv" );
  glUniform4ivProc = context->LoadProc<PFNGLUNIFORM4IVPROC>( "glUniform4iv" );
  glUniformMatrix2fvProc = context->LoadProc<PFNGLUNIFORMMATRIX2FVPROC>( "glUniformMatrix2fv" );
  glUniformMatrix3fvProc = context->LoadProc<PFNGLUNIFORMMATRIX3FVPROC>( "glUniformMatrix3fv" );
  glUniformMatrix4fvProc = context->LoadProc<PFNGLUNIFORMMATRIX4FVPROC>( "glUniformMatrix4fv" );
  glActiveTextureProc = context->LoadProc<PFNGLACTIVETEXTUREPROC>( "glActiveTexture" );
  glDrawElementsBaseVertexProc = context->LoadProc<PFNGLDRAWELEMENTSBASEVERTEXPROC>( "glDrawElementsBaseVertex" );


  m_context = std::move( context );
  return RenderSystem::Initiate();
}


void RenderSystem_OGL::Clear()
{
  glClear( GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT );
  CheckForGLError();
}


void RenderSystem_OGL::SetClearColour( float r, float g, float b, float a )
{
  glClearColor( r, g, b, a );
  CheckForGLError();
}


void RenderSystem_OGL::SwapBuffers()
{
  //@todo [jared.watt] Implement vsync functionality
  if ( m_context )
  {
    m_context->SwapBuffers();
  }
}


void RenderSystem_OGL::SetBlendingState( bool enable )
{
  if ( enable )
  {
    glEnable( GL_BLEND );
  }
  else
  {
    glDisable( GL_BLEND );
  }
  CheckForGLError();

  glBlendFunc( GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA );
  CheckForGLError();
}


void RenderSystem_OGL::SetDepthTest( bool enable )
{
  if ( enable )
  {
    glEnable( GL_DEPTH_TEST );
  }
  else
  {
    glDisable( GL_DEPTH_TEST );
  }
  CheckForGLError();

  glDepthFunc( GL_LESS );
  CheckForGLError();
}


void RenderSystem_OGL::SetDepthWrite( bool enable )
{
  glDepthMask( enable ? GL_TRUE : GL_FALSE );
  CheckForGLError();
}


HardwareBufferImpl* RenderSystem_OGL::CreateBufferImpl( const Flags<HardwareBufferUsage>& usage, size_t sizeInBytes,
                                                        HardwareBufferBinding bindFlags, void* sysMem )
{
  return new HardwareBufferImpl_OGL( usage, sizeInBytes, bindFlags, sysMem );
}


HardwareShaderImpl* RenderSystem_OGL::CreateShaderImpl( const std::string& strFileName, HardwareShaderType eType )
{
  return new HardwareShaderImpl_OGL( strFileName, eType );
}


InputLayoutImpl* RenderSystem_OGL::CreateInputLayoutImpl( const VertexDeceleration* pVertexDecl,
                                                          const HardwareShader* vertexShader )
{
  return new InputLayoutImpl_OGL( pVertexDecl, vertexShader );
}


Sampler::Impl* RenderSystem_OGL::CreateSamplerImpl() { return new SamplerImpl_OGL(); }


TextureImpl* RenderSystem_OGL::CreateTextureImpl( const std::string& strName )
{
  return new TextureImpl_OGL( strName );
}


void RenderSystem_OGL::SetVertexBuffers( int /*iSlot*/, HardwareBuffer* pBufferImpl, size_t /*iStride*/,
                                         size_t /*iOffset*/ )
{
  // @note [jared.watt] Should check that this is actually a vertex buffer.
  static_cast<HardwareBufferImpl_OGL*>( pBufferImpl->GetImpl() )->Bind();
}


void RenderSystem_OGL::SetInputLayout( InputLayout* inputLayout )
{
  NE_ASSERT( m_boundProgram != NULL, "Cannot set InputLayout before setting shaders" );
  static_cast<InputLayoutImpl_OGL*>( inputLayout->GetImpl() )->Bind( m_boundProgram );
}


void RenderSystem_OGL::SetIndexBuffer( HardwareBuffer* pBufferImpl, size_t /*iOffset*/ )
{
  // @note [jared.watt] Should check that this is actually a vertex buffer.
  static_cast<HardwareBufferImpl_OGL*>( pBufferImpl->GetImpl() )->Bind();
}


void RenderSystem_OGL::SetShaders( HardwareShader* vertexShader, HardwareShader* fragmentShader )
{
  NE_ASSERT( vertexShader->GetImpl()->GetType() == VERTEX_SHADER, "Shader in VertexShader slot is not a VertexShader" );
  NE_ASSERT( fragmentShader->GetImpl()->GetType() == PIXEL_SHADER, "Shader in PixelShader slot is not a PixelShader" );

  m_vertexShader = vertexShader;
  m_fragmentShader = fragmentShader;
  m_boundProgram = NULL;

  //@todo.  Figure out how we are going to handle the "binding" of the program object.
  ProgramObjectList::const_iterator programItr = m_programObjects.begin();
  for ( ; programItr != m_programObjects.end(); ++programItr )
  {
    if ( ( *programItr )->GetVertexShader() == vertexShader && ( *programItr )->GetFragmentShader() == fragmentShader )
    {
      m_boundProgram = ( *programItr );
      break;
    }
  }

  // Check if found and if not create a new ProgramObject
  if ( NULL == m_boundProgram )
  {
    m_boundProgram = new ProgramObject( m_vertexShader, m_fragmentShader );
    m_programObjects.push_back( m_boundProgram );
    m_boundProgram->Load();
  }

  m_boundProgram->UseProgram();
}

void RenderSystem_OGL::SetOperationType( OperationType eType )
{
  // @todo [jared.watt] Implement other topologies
  switch ( eType )
  {
  case OT_POINTS:
    m_OperationMode = GL_POINTS;
    break;
  case OT_LINES:
    m_OperationMode = GL_LINES;
    break;
  case OT_LINE_STRIP:
    m_OperationMode = GL_LINE_STRIP;
    break;
  case OT_TRIANGLES:
    m_OperationMode = GL_TRIANGLES;
    break;
  case OT_TRIANGLE_STRIP:
    m_OperationMode = GL_TRIANGLE_STRIP;
    break;
  case OT_TRIANGLEFAN:
    m_OperationMode = GL_TRIANGLE_FAN;
    break;

  case OT_UNKNOWN:
  default:
    NE_BREAKPOINT;
    break;
  }
}


void RenderSystem_OGL::Draw( std::size_t iVertexCount, std::size_t iStartVertexLocation )
{
  glDrawArrays( m_OperationMode, (int)iStartVertexLocation, (int)iVertexCount );
  CheckForGLError();
}


void RenderSystem_OGL::DrawIndexed( std::size_t iIndexCount, std::size_t iStartIndexLocation,
                                    std::size_t iBaseVertexLocation )
{
  const void* indexOffset = BUFFER_OFFSET( iStartIndexLocation * sizeof( std::uint16_t ) );
  if ( iBaseVertexLocation != 0 )
  {
    if ( glDrawElementsBaseVertexProc == nullptr )
    {
      NE_LOG_ERROR( "RenderSystem", "Indexed draw requires glDrawElementsBaseVertex for a nonzero base vertex" );
      return;
    }
    glDrawElementsBaseVertexProc( m_OperationMode, (GLsizei)iIndexCount, GL_UNSIGNED_SHORT, indexOffset,
                              (GLint)iBaseVertexLocation );
  }
  else
  {
    glDrawElementsForStream( m_OperationMode, (GLsizei)iIndexCount, GL_UNSIGNED_SHORT, indexOffset );
  }
  CheckForGLError();
}


void RenderSystem_OGL::SetBufferBinding( uint32 /*iTarget*/, uint32 /*iIndex*/, HardwareBuffer* /*pImpl*/ )
{
  NE_LOG_ERROR( "RenderSystem", "SetBufferBinding() not yet implemented" );
  NE_BREAKPOINT;
}


UniformDefinitionBase RenderSystem_OGL::GetUniformImpl( const char* name ) const
{
  NE_ASSERT( m_boundProgram != NULL, "Attempting to find a uniform before any shaders are bound" );
  if ( nullptr == m_boundProgram )
  {
    return UniformDefinitionBase();
  }

  return m_boundProgram->FindUniformByName( name );
}


void RenderSystem_OGL::SetSamplerBinding( uint32 /*iTarget*/, uint32 /*iIndex*/, Sampler* /*pImpl*/ )
{
  NE_LOG_ERROR( "RenderSystem", "SetSamplerBinding() not yet implemented" );
}


void RenderSystem_OGL::SetUniformImpl( const UniformDefinition<float>& def, const float& value )
{
  if ( !def.IsValid() )
  {
    return;
  }
  const GLfloat* buffer = static_cast<const GLfloat*>( &value );
  glUniform1fvProc( def.logicalIndex, 1, buffer );
  CheckForGLError();
}

void RenderSystem_OGL::SetUniformImpl( const UniformDefinition<Vector2>& def, const Vector2& value )
{
  if ( !def.IsValid() )
  {
    return;
  }
  // Each typed setter holds one value. Uploading def.arraySize elements would read past it.
  glUniform2fvProc( def.logicalIndex, 1, value.ptr() );
  CheckForGLError();
}

void RenderSystem_OGL::SetUniformImpl( const UniformDefinition<Vector4>& def, const Vector4& value )
{
  if ( !def.IsValid() )
  {
    return;
  }
  glUniform4fvProc( def.logicalIndex, 1, value.ptr() );
  CheckForGLError();
}

void RenderSystem_OGL::SetUniformImpl( const UniformDefinition<int32>& def, const int32& value )
{
  if ( !def.IsValid() )
  {
    return;
  }
  const GLint* buffer = static_cast<const GLint*>( &value );
  glUniform1ivProc( def.logicalIndex, 1, buffer );
  CheckForGLError();
}

void RenderSystem_OGL::SetUniformImpl( const UniformDefinition<Matrix3>& def, const Matrix3& value )
{
  if ( !def.IsValid() )
  {
    return;
  }
  glUniformMatrix3fvProc( def.logicalIndex, 1, GL_TRUE, value.ptr() );
  CheckForGLError();
}

void RenderSystem_OGL::SetUniformImpl( const UniformDefinition<Matrix4>& def, const Matrix4& value )
{
  if ( !def.IsValid() )
  {
    return;
  }
  glUniformMatrix4fvProc( def.logicalIndex, 1, GL_TRUE, value.ptr() );
  CheckForGLError();
}

// void RenderSystem_OGL::SetUniformImpl( const UniformDefinition<Sampler>& def, const Sampler& value )
//{
//   if ( !def.IsValid() ) { return; }
//   int32 identifier = sampler.texture();
//   Texture* texture = FindTextureByIdentifier( identifier );
//   TextureImpl_OGL* impl = static_cast<TextureImpl_OGL*>( texture->GetImpl() );
//   GLuint handle = impl->GetHandle();
//   glBindTexture( GL_TEXTURE_2D, handle );
//   glUniform1iProc( location, 0 );
//}

void RenderSystem_OGL::SetUniformImpl( const UniformDefinition<Texture*>& def, const Texture* value )
{
  if ( !def.IsValid() || value == nullptr )
  {
    return;
  }
  TextureImpl_OGL* impl = static_cast<TextureImpl_OGL*>( value->GetImpl() );
  GLuint handle = impl->GetHandle();
  glBindTexture( GL_TEXTURE_2D, handle );
  glUniform1iProc( def.logicalIndex, 0 );
  CheckForGLError();
}


bool RenderSystem_OGL::ReflectProgram( ProgramObject& prog, UniformDefinitionMap& out )
{
  out = prog.GetUniformDefinitions();
  return true;
}

bool RenderSystem_OGL::ReflectProgramShaders( HardwareShader* vs, HardwareShader* ps, UniformDefinitionMap& out )
{
  for ( auto* prog : m_programObjects )
  {
    if ( vs == prog->GetVertexShader() && ps == prog->GetFragmentShader() )
    {
      out = prog->GetUniformDefinitions();
      return true;
    }
  }

  return false;
}

void RenderSystem_OGL::BeginScissorClipping( Point ul, Point lr )
{
  if ( m_clipRects.empty() )
  {
    glEnable( GL_SCISSOR_TEST );
  }
  else
  {
    const auto& [outerUpperLeft, outerLowerRight] = m_clipRects.back();
    ul = Point( std::max( ul.x, outerUpperLeft.x ), std::max( ul.y, outerUpperLeft.y ) );
    lr = Point( std::min( lr.x, outerLowerRight.x ), std::min( lr.y, outerLowerRight.y ) );
  }

  // Rectangles that do not meet leave nothing to draw in.
  lr = Point( std::max( lr.x, ul.x ), std::max( lr.y, ul.y ) );

  m_clipRects.emplace_back( ul, lr );
  ApplyScissor();
}

void RenderSystem_OGL::EndScissorClipping()
{
  NE_ASSERT( !m_clipRects.empty(), "EndScissorClipping without a matching BeginScissorClipping" );
  if ( m_clipRects.empty() )
  {
    return;
  }

  m_clipRects.pop_back();
  if ( m_clipRects.empty() )
  {
    glDisable( GL_SCISSOR_TEST );
  }
  else
  {
    ApplyScissor();
  }
}

void RenderSystem_OGL::ApplyScissor() const
{
  const auto& [ul, lr] = m_clipRects.back();

  // OpenGL measures window pixels from the bottom left.
  glScissor( ul.x, m_window->GetHeight() - lr.y, lr.x - ul.x, lr.y - ul.y );
}

void RenderSystem_OGL::ExecuteStream( const RenderStream& stream )
{
  const std::uint8_t* data = stream.Data();
  std::size_t size = stream.Size();

  // Empty stream = no-op
  if ( size == 0 )
  {
    return;
  }

  std::size_t offset = 0;
  while ( offset < size )
  {
    // Check if there's enough data for the header
    if ( offset + sizeof( PacketHeader ) > size )
    {
      NE_LOG_WARN( "RenderSystem", "insufficient data for packet header at offset %zu", offset );
      break;
    }

    const PacketHeader* header = reinterpret_cast<const PacketHeader*>( data + offset );

    // Check if the packet fits in the stream
    if ( header->size < sizeof( PacketHeader ) || ( header->size & 3u ) != 0 || header->size > size - offset )
    {
      NE_LOG_WARN( "RenderSystem", "invalid packet size at offset %zu (header.size=%u)", offset, header->size );
      break;
    }

    const auto hasPacketSize = [&]( std::size_t minimum )
    {
      if ( header->size >= minimum ) return true;
      NE_LOG_WARN( "RenderSystem", "packet at offset %zu is too small (header.size=%u)", offset, header->size );
      return false;
    };

    switch ( header->type )
    {
    case PT_SetProgram:
    {
      if ( !hasPacketSize( sizeof( PacketSetProgram ) ) ) break;
      const PacketSetProgram* packet = reinterpret_cast<const PacketSetProgram*>( data + offset );
      SetShaders( packet->vertexShader, packet->fragmentShader );
    }
    break;

    case PT_SetGeometry:
    {
      if ( !hasPacketSize( sizeof( PacketSetGeometry ) ) ) break;
      const PacketSetGeometry* packet = reinterpret_cast<const PacketSetGeometry*>( data + offset );
      SetVertexBuffers( 0, packet->vertexBuffer, packet->stride, packet->offset );
      if ( packet->indexBuffer != NULL )
      {
        SetIndexBuffer( packet->indexBuffer, 0 );
      }
      SetInputLayout( packet->inputLayout );
      SetOperationType( packet->topology );
    }
    break;

    case PT_SetRenderState:
    {
      if ( !hasPacketSize( sizeof( PacketSetRenderState ) ) ) break;
      const PacketSetRenderState* packet = reinterpret_cast<const PacketSetRenderState*>( data + offset );
      SetBlendingState( packet->blendingEnabled );
      SetDepthTest( packet->depthTestEnabled );
      SetDepthWrite( !packet->depthWriteDisabled );
      if ( packet->applyClearColour )
      {
        SetClearColour( packet->clearColourR, packet->clearColourG, packet->clearColourB, packet->clearColourA );
      }
    }
    break;

    case PT_SetUniform:
    {
      if ( !hasPacketSize( sizeof( PacketSetUniform ) ) ) break;
      const PacketSetUniform* packet = reinterpret_cast<const PacketSetUniform*>( data + offset );
      const UniformWrite& write = packet->write;
      if ( write.payloadBytes > header->size - sizeof( PacketSetUniform ) ||
           write.payloadBytes != GetUniformPayloadBytes( write.type, write.arraySize ) )
      {
        NE_LOG_WARN( "RenderSystem", "Invalid uniform payload at offset %zu", offset );
        break;
      }
      const std::uint8_t* payload = data + offset + sizeof( PacketSetUniform );

      switch ( write.type )
      {
      case UT_FLOAT1:
        glUniform1fvProc( write.gpuLocation, write.arraySize, reinterpret_cast<const GLfloat*>( payload ) );
        break;
      case UT_FLOAT2:
        glUniform2fvProc( write.gpuLocation, write.arraySize, reinterpret_cast<const GLfloat*>( payload ) );
        break;
      case UT_FLOAT3:
        glUniform3fvProc( write.gpuLocation, write.arraySize, reinterpret_cast<const GLfloat*>( payload ) );
        break;
      case UT_FLOAT4:
        glUniform4fvProc( write.gpuLocation, write.arraySize, reinterpret_cast<const GLfloat*>( payload ) );
        break;
      case UT_INT1:
        glUniform1ivProc( write.gpuLocation, write.arraySize, reinterpret_cast<const GLint*>( payload ) );
        break;
      case UT_INT2:
        glUniform2ivProc( write.gpuLocation, write.arraySize, reinterpret_cast<const GLint*>( payload ) );
        break;
      case UT_INT3:
        glUniform3ivProc( write.gpuLocation, write.arraySize, reinterpret_cast<const GLint*>( payload ) );
        break;
      case UT_INT4:
        glUniform4ivProc( write.gpuLocation, write.arraySize, reinterpret_cast<const GLint*>( payload ) );
        break;
      case UT_MATRIX_2X2:
        glUniformMatrix2fvProc( write.gpuLocation, write.arraySize, GL_TRUE, reinterpret_cast<const GLfloat*>( payload ) );
        break;
      case UT_MATRIX_3X3:
        glUniformMatrix3fvProc( write.gpuLocation, write.arraySize, GL_TRUE, reinterpret_cast<const GLfloat*>( payload ) );
        break;
      case UT_MATRIX_4X4:
        glUniformMatrix4fvProc( write.gpuLocation, write.arraySize, GL_TRUE, reinterpret_cast<const GLfloat*>( payload ) );
        break;
      default:
        NE_LOG_WARN( "RenderSystem", "Unknown uniform type %d in ExecuteStream", write.type );
        break;
      }
      CheckForGLError();
    }
    break;

    case PT_SetSampler:
    {
      if ( !hasPacketSize( sizeof( PacketSetSampler ) ) ) break;
      const PacketSetSampler* packet = reinterpret_cast<const PacketSetSampler*>( data + offset );
      const SamplerWrite& write = packet->write;

      if ( write.tex == nullptr )
      {
        NE_LOG_WARN( "RenderSystem", "Null texture in PT_SetSampler" );
        break;
      }

      const TextureImpl_OGL* impl = static_cast<const TextureImpl_OGL*>( write.tex->GetImpl() );
      GLuint handle = impl->GetHandle();

      glActiveTextureProc( GL_TEXTURE0 + write.unit );
      glBindTextureForStream( GL_TEXTURE_2D, handle );
      glUniform1iProc( write.gpuLocation, write.unit );
      CheckForGLError();
    }
    break;

    case PT_Draw:
    {
      if ( !hasPacketSize( sizeof( PacketDraw ) ) ) break;
      const PacketDraw* packet = reinterpret_cast<const PacketDraw*>( data + offset );
      if ( packet->indexed )
      {
        DrawIndexed( packet->indexCount, packet->startIndex, packet->baseVertex );
      }
      else
      {
        Draw( packet->vertexCount, packet->startVertex );
      }
    }
    break;

    default:
      NE_LOG_WARN( "RenderSystem", "Unknown packet type %d in ExecuteStream", header->type );
      break;
    }

    offset += header->size;
  }
}
