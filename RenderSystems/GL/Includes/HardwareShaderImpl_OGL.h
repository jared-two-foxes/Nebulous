#ifndef NEBULAE_RENDERSYSTEMS_GL_HARDWARESHADERIMPL_OGL_H_
#define NEBULAE_RENDERSYSTEMS_GL_HARDWARESHADERIMPL_OGL_H_

#include <config.h>

#include <Nebulae/Alpha/Shaders/HardwareShaderImpl.h>

namespace Nebulae
{

class GLContext;
/** HardwareShaderImpl_OGL.
 */
class HardwareShaderImpl_OGL : public HardwareShaderImpl
{
protected:
  GLuint m_iHandle;

public:
  HardwareShaderImpl_OGL( const std::string& strName, HardwareShaderType eType );
  virtual ~HardwareShaderImpl_OGL();

  // getters
  GLuint GetHandle() const { return m_iHandle; }

  // functions
  virtual bool Load( File& is ) override;

  static void initiateFunctions( const GLContext& context );
};

} // namespace Nebulae

#endif // NEBULAE_RENDERSYSTEMS_GL_HARDWARESHADERIMPL_OGL_H_