#ifndef NEBULAE_ALPHA_RENDERSYSTEM_RENDERSYSTEM_H_
#define NEBULAE_ALPHA_RENDERSYSTEM_RENDERSYSTEM_H_

#include <Nebulae/Alpha/Alpha.h>

#include <Nebulae/Alpha/Buffer/HardwareBuffer.h>
#include <Nebulae/Alpha/InputLayout/InputLayout.h>
#include <Nebulae/Alpha/RenderSystem/OperationType.h>
#include <Nebulae/Alpha/RenderTexture/RenderTexture.h>
#include <Nebulae/Alpha/Resource/ResourceFactory.h>
#include <Nebulae/Alpha/Sampler/Sampler.h>
#include <Nebulae/Alpha/Shaders/HardwareShader.h>
#include <Nebulae/Alpha/Shaders/UniformDefinition.h>
#include <Nebulae/Alpha/Shaders/UniformType.h>
#include <Nebulae/Alpha/Texture/Texture.h>

#include <Nebulae/Alpha/RenderStream/RenderStream.h>


namespace Nebulae
{

class FileSystem;
class ProgramObject;
class Window;

/** RenderSystem.
 */
class RenderSystem
{
public:
  typedef std::shared_ptr<FileSystem> FileSystemPtr;
  typedef std::shared_ptr<Window> WindowPtr;

private:
  typedef ResourceFactory<HardwareBuffer> BufferFactory;
  typedef ResourceFactory<InputLayout> LayoutFactory;
  typedef ResourceFactory<RenderTexture> RenderTextureFactory;
  typedef ResourceFactory<Sampler> SamplerFactory;
  typedef ResourceFactory<HardwareShader> ShaderFactory;
  typedef ResourceFactory<Texture> TextureFactory;

protected:
  RenderSystemType m_type;
  FileSystemPtr m_fileSystem;
  WindowPtr m_window;
  BufferFactory* m_bufferFactory{ nullptr };
  LayoutFactory* m_layoutFactory{ nullptr };
  RenderTextureFactory* m_renderTextureFactory{ nullptr };
  SamplerFactory* m_samplerFactory{ nullptr };
  ShaderFactory* m_shaderFactory{ nullptr };
  TextureFactory* m_textureFactory{ nullptr };

  void DestroyResources();

public:
  RenderSystem( FileSystemPtr fileSystem, WindowPtr window );
  virtual ~RenderSystem();

  virtual const std::string& GetName() const = 0;
  const WindowPtr GetWindow() const;

  // functions.
  virtual bool Initiate();
  bool IsInitialized() const;
  virtual void Clear() = 0;
  virtual void SetClearColour( float r, float g, float b, float a );
  virtual void SwapBuffers();
  virtual void SetBlendingState( bool enable );
  virtual void SetDepthTest( bool enable );
  virtual void SetDepthWrite( bool enable );
  virtual void BeginScissorClipping( Point ul, Point lr );
  virtual void EndScissorClipping();
  virtual void BeginStencilClipping( Point inner_ul, Point inner_lr, Point outer_ul, Point outer_lr );
  virtual void EndStencilClipping();


  // factory functions.
  HardwareBuffer* CreateBuffer( const std::string& identifier, const Flags<HardwareBufferUsage>& usage,
                                std::size_t sizeInBytes, HardwareBufferBinding bindFlags, void* sysMem,
                                bool shouldLoad = true );
  InputLayout* CreateInputLayout( const std::string& identifier, const VertexDeceleration* pVertexDecl,
                                  const HardwareShader* pVertexShader, bool shouldLoad = true );
  RenderTexture* CreateRenderTexture( const std::string& identifier, int32 width = -1, int32 height = -1,
                                      bool shouldLoad = true );
  HardwareShader* CreateShader( const std::string& identifier, HardwareShaderType type, bool shouldLoad = true );
  Sampler* CreateSampler( const std::string& identifier, bool shouldLoad = true );
  Texture* CreateTexture( const std::string& identifier, bool shouldLoad = true );

  /** Destroys a buffer made by CreateBuffer.  Null is ignored.  Streams that refer to it must not run afterwards. */
  void DestroyBuffer( HardwareBuffer* buffer );

  // accessors functions.
  HardwareBuffer* FindBufferByName( const std::string& identifier ) const;
  InputLayout* FindInputLayoutByName( const std::string& identifier ) const;
  InputLayout* FindInputLayoutByUsage( VertexDeceleration* decleration, HardwareShader* vertexShader ) const;
  RenderTexture* FindRenderTextureByName( const std::string& identifier ) const;
  HardwareShader* FindShaderByName( const std::string& identifier ) const;
  Sampler* FindSamplerByName( const std::string& identifier ) const;
  Texture* FindTextureByName( const std::string& identifier ) const;
  Texture* FindTextureByIdentifier( int32 identifier ) const;

  // pipeline functions.
  virtual void SetVertexBuffers( int iSlot, HardwareBuffer* pBuffers, std::size_t iStride, std::size_t iOffset );
  virtual void SetInputLayout( InputLayout* pInputLayout );
  virtual void SetIndexBuffer( HardwareBuffer* pBuffer, size_t iOffset );
  virtual void SetRenderTexture( RenderTexture* pRenderTexture );
  virtual void SetShaders( HardwareShader* vertexShader, HardwareShader* fragmentShader );
  virtual void SetOperationType( OperationType eType );
  virtual void Draw( std::size_t iVertexCount, std::size_t iStartVertexLocation );
  virtual void DrawIndexed( std::size_t iIndexCount, std::size_t iStartIndexLocation, std::size_t iBaseVertexLocation );

  // stream API functions.
  virtual bool ReflectProgram( ProgramObject& program, UniformDefinitionMap& out ) = 0;
  virtual bool ReflectProgramShaders( HardwareShader* vs, HardwareShader* ps, UniformDefinitionMap& out ) = 0;
  virtual void ExecuteStream( const RenderStream& stream ) = 0;

  // shader binding functions.
  template <typename T> UniformDefinition<T> GetUniformByName( const char* name ) const
  {
    auto base = GetUniformImpl( name );

    if ( !base.IsValid() )
    {
      return UniformDefinition<T>(); // Invalid Definition
    }

    if ( base.type != UniformTypeTraits<T>::value )
    {
      NE_LOG_WARN( "RenderSystem", "Type mismatch for uniform '%s': expected %s, but found %s", name,
                   GetUniformTypeName( UniformTypeTraits<T>::value ), GetUniformTypeName( base.type ) );
      return UniformDefinition<T>();
    }

    return UniformDefinition<T>( base );
  }

  virtual void SetBufferBinding( uint32 iTarget, uint32 iCount, HardwareBuffer* pBuffer );
  virtual void SetSamplerBinding( uint32 iTarget, uint32 iIndex, Sampler* pImpl );
  // virtual void SetTextureBinding( uint32 iTarget, uint32 iIndex, Texture* pImpl );

  template <typename T, typename U> void SetUniformBinding( UniformDefinition<T>& def, U&& value )
  {
    if ( !def.IsValid() )
    {
      NE_LOG_WARN( "RenderSystem", "Attempting to set invalid uniform" );
      return;
    }

    using DecayedU = std::decay_t<U>;

    // Accept if U converts to T, OR if both are pointers and differ only by const on pointee
    static_assert(
      std::is_convertible_v<DecayedU, T> || (std::is_pointer_v<T> && std::is_pointer_v<DecayedU> &&
                                             std::is_same_v<std::remove_const_t<std::remove_pointer_t<T>>,
                                                            std::remove_const_t<std::remove_pointer_t<DecayedU>>>),
      "Type mismatch for uniform binding" );

    if constexpr ( std::is_pointer_v<T> && !std::is_convertible_v<DecayedU, T> )
    {
      SetUniformImpl( def, const_cast<T>( value ) );
    }
    else
    {
      SetUniformImpl( def, std::forward<U>( value ) );
    }
  }

protected:
  virtual HardwareBufferImpl* CreateBufferImpl( const Flags<HardwareBufferUsage>& usage, size_t sizeInBytes,
                                                HardwareBufferBinding bindFlags, void* sysMem );
  virtual HardwareShaderImpl* CreateShaderImpl( const std::string& strFileName, HardwareShaderType eType );
  virtual InputLayoutImpl* CreateInputLayoutImpl( const VertexDeceleration* pVertexDecl,
                                                  const HardwareShader* pVertexShader );
  virtual RenderTextureImpl* CreateRenderTextureImpl( int32 width, int height );
  virtual Sampler::Impl* CreateSamplerImpl();
  virtual TextureImpl* CreateTextureImpl( const std::string& strFileName );

  virtual UniformDefinitionBase GetUniformImpl( const char* name ) const = 0;

  virtual void SetUniformImpl( const UniformDefinition<float>& def, const float& value ) = 0;
  virtual void SetUniformImpl( const UniformDefinition<int32>& def, const int32& value ) = 0;
  virtual void SetUniformImpl( const UniformDefinition<Vector2>& def, const Vector2& value ) = 0;
  virtual void SetUniformImpl( const UniformDefinition<Vector4>& def, const Vector4& value ) = 0;
  virtual void SetUniformImpl( const UniformDefinition<Matrix3>& def, const Matrix3& value ) = 0;
  virtual void SetUniformImpl( const UniformDefinition<Matrix4>& def, const Matrix4& value ) = 0;
  virtual void SetUniformImpl( const UniformDefinition<Texture*>& def, const Texture* value ) = 0;

}; // RenderSystem

} // namespace Nebulae

#endif // NEBULAE_ALPHA_RENDERSYSTEM_RENDERSYSTEM_H_
