#ifndef NEBULAE_RENDERSYSTEMS_GL_HARDWAREBUFFERIMPL_OGL_H_
#define NEBULAE_RENDERSYSTEMS_GL_HARDWAREBUFFERIMPL_OGL_H_

#include <config.h>

#include <Nebulae/Alpha/Buffer/HardwareBufferImpl.h>


namespace Nebulae
{

class GLContext;

/** HardwareBufferImpl_OGL.
 */
class HardwareBufferImpl_OGL : public HardwareBufferImpl
{
protected:
  GLuint m_iHandle;
  GLenum m_iOpenGlBindFlags;
  GLenum m_iOpenGlUsage;

public:
  HardwareBufferImpl_OGL( const Flags<HardwareBufferUsage>& usage, std::size_t sizeInBytes,
                          HardwareBufferBinding bindFlags, void* sysMem );
  virtual ~HardwareBufferImpl_OGL();

  void Bind();
  virtual bool Load() override;
  virtual void WriteData( std::size_t offset, std::size_t length, const void* pSource,
                          bool discardWholeBuffer ) override;
  virtual void* Lock( std::size_t offset, size_t length, LockOptions options ) override;
  virtual void Unlock() override;

  GLuint GetHandle() const { return m_iHandle; }

  static void initiateFunctions( const GLContext& context );
};

} // namespace Nebulae

#endif // NEBULAE_RENDERSYSTEMS_GL_HARDWAREBUFFERIMPL_OGL_H_