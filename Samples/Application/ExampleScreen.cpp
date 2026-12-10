
#include "ExampleScreen.h"

#include <Nebulae/Common/Common.h>
#include <fstream>
#include <Nebulae/Common/Platform/Platform.h>
#include <Nebulae/Common/Window/Window.h>

#include <Nebulae/Alpha/Buffer/HardwareBuffer.h>
#include <Nebulae/Alpha/InputLayout/InputLayout.h>
#include <Nebulae/Alpha/InputLayout/VertexDeceleration.h>
#include <Nebulae/Alpha/RenderSystem/RenderSystem.h>
#include <Nebulae/Alpha/Shaders/UniformDefinition.h>

#include <Nebulae/Beta/Application/Application.h>
#include <Nebulae/Beta/Camera/Camera.h>
#include <Nebulae/Beta/Material/Material.h>
#include <Nebulae/Beta/StateStack/StateStack.h>


using namespace Nebulae;

Real gCubeVertexData_v2[216] = {
  // Data layout for each line below is:
  // positionX, positionY, positionZ,     normalX, normalY, normalZ,
  0.5f,  -0.5f, -0.5f, 1.0f,  0.0f,  0.0f,  0.5f,  0.5f,  -0.5f, 1.0f,  0.0f,  0.0f,
  0.5f,  -0.5f, 0.5f,  1.0f,  0.0f,  0.0f,  0.5f,  -0.5f, 0.5f,  1.0f,  0.0f,  0.0f,
  0.5f,  0.5f,  -0.5f, 1.0f,  0.0f,  0.0f,  0.5f,  0.5f,  0.5f,  1.0f,  0.0f,  0.0f,

  0.5f,  0.5f,  -0.5f, 0.0f,  1.0f,  0.0f,  -0.5f, 0.5f,  -0.5f, 0.0f,  1.0f,  0.0f,
  0.5f,  0.5f,  0.5f,  0.0f,  1.0f,  0.0f,  0.5f,  0.5f,  0.5f,  0.0f,  1.0f,  0.0f,
  -0.5f, 0.5f,  -0.5f, 0.0f,  1.0f,  0.0f,  -0.5f, 0.5f,  0.5f,  0.0f,  1.0f,  0.0f,

  -0.5f, 0.5f,  -0.5f, -1.0f, 0.0f,  0.0f,  -0.5f, -0.5f, -0.5f, -1.0f, 0.0f,  0.0f,
  -0.5f, 0.5f,  0.5f,  -1.0f, 0.0f,  0.0f,  -0.5f, 0.5f,  0.5f,  -1.0f, 0.0f,  0.0f,
  -0.5f, -0.5f, -0.5f, -1.0f, 0.0f,  0.0f,  -0.5f, -0.5f, 0.5f,  -1.0f, 0.0f,  0.0f,

  -0.5f, -0.5f, -0.5f, 0.0f,  -1.0f, 0.0f,  0.5f,  -0.5f, -0.5f, 0.0f,  -1.0f, 0.0f,
  -0.5f, -0.5f, 0.5f,  0.0f,  -1.0f, 0.0f,  -0.5f, -0.5f, 0.5f,  0.0f,  -1.0f, 0.0f,
  0.5f,  -0.5f, -0.5f, 0.0f,  -1.0f, 0.0f,  0.5f,  -0.5f, 0.5f,  0.0f,  -1.0f, 0.0f,

  0.5f,  0.5f,  0.5f,  0.0f,  0.0f,  1.0f,  -0.5f, 0.5f,  0.5f,  0.0f,  0.0f,  1.0f,
  0.5f,  -0.5f, 0.5f,  0.0f,  0.0f,  1.0f,  0.5f,  -0.5f, 0.5f,  0.0f,  0.0f,  1.0f,
  -0.5f, 0.5f,  0.5f,  0.0f,  0.0f,  1.0f,  -0.5f, -0.5f, 0.5f,  0.0f,  0.0f,  1.0f,

  0.5f,  -0.5f, -0.5f, 0.0f,  0.0f,  -1.0f, -0.5f, -0.5f, -0.5f, 0.0f,  0.0f,  -1.0f,
  0.5f,  0.5f,  -0.5f, 0.0f,  0.0f,  -1.0f, 0.5f,  0.5f,  -0.5f, 0.0f,  0.0f,  -1.0f,
  -0.5f, -0.5f, -0.5f, 0.0f,  0.0f,  -1.0f, -0.5f, 0.5f,  -0.5f, 0.0f,  0.0f,  -1.0f };

const Real Pi = 3.1415926536f;
const Real gDegreesToRadians = 0.0174532925f;  // PI/180.0f
const Real gRadiansToDegrees = 57.2957795128f; // 180.0f/PI

ExampleScreen::ExampleScreen( const std::string& name, RenderSystemPtr renderSystem )
  : State( name ), m_renderSystem( renderSystem ), m_rotation( 0.0f )
{
}


ExampleScreen::~ExampleScreen() {}


void ExampleScreen::Enter( StateStack* caller )
{
  m_platform = caller->GetPlatform().get();
  caller->AddInputListener( this );

  //
  // Setup camera.
  //
  Vector4 vCameraEye( 3.0f, 3.0f, 3.0f );
  Vector4 vLookAt( 0.0f, 0.0f, 0.0f );
  Vector4 vUp( 0.0f, 1.0f, 0.0f );

  m_camera = std::make_shared<Camera>();
  m_camera->LookAt( vCameraEye, vLookAt, vUp );
  // m_camera->SetOrtho( 2.0f, 3.0f, 0.1f, 100.0f );
  Real aspect = fabsf( 800.f / 600.f );
  m_camera->SetPerspective( gDegreesToRadians * 90.0f, aspect, 0.1f, 1000.0f );

  HardwareBuffer* buffer = m_renderSystem->FindBufferByName( "CubeBuffer" );
  if ( NULL == buffer )
  {
    // Unable to find an existing buffer, create a new one.
    buffer = m_renderSystem->CreateBuffer( "CubeBuffer", HBU_STATIC, sizeof( gCubeVertexData_v2 ),
                                           HardwareBufferBinding::HBB_VERTEX, (void*)&gCubeVertexData_v2[0] );
  }

  //
  // Setup the material for rendering.
  //
  HardwareShader* vertexShader = m_renderSystem->CreateShader( "Shader.vsh", VERTEX_SHADER );
  HardwareShader* pixelShader = m_renderSystem->CreateShader( "Shader.fsh", PIXEL_SHADER );


  // Attempt to grab the input layout
  InputLayout* inputLayout = m_renderSystem->FindInputLayoutByName( "CubeLayout" );
  if ( NULL == inputLayout )
  {
    // @todo [jared.watt 25.05.2013] Leaks. Needs to be deleted somewhere.
    VertexDeceleration* vertexDecl = new VertexDeceleration( 2 );
    vertexDecl->AddElement( VET_FLOAT3, VES_POSITION, 0 );
    vertexDecl->AddElement( VET_FLOAT3, VES_NORMAL, 0 );

    // Create the layout based upon the materials first pass.
    inputLayout = m_renderSystem->CreateInputLayout( "CubeLayout", vertexDecl, vertexShader );

    //@todo Delete the vertex deceleration objects.
  }
}


void ExampleScreen::Exit( StateStack* caller )
{
  caller->RemoveInputListener( this );
  m_platform = nullptr;
}

void ExampleScreen::KeyPressed( KeyCode key, uint32, Flags<ModKey> )
{
  if ( key == VKC_ESCAPE && m_platform )
    m_platform->Exit( 1 );
}


void ExampleScreen::Update( float fDeltaTimeStep, StateStack* /*pCaller*/ )
{
  m_rotation += fDeltaTimeStep * 45.0f;
  if ( m_rotation > 360.0f )
  {
    m_rotation -= 360.0f;
  }
}


void ExampleScreen::Render() const
{
  // Calculate the camera transforms.
  Matrix4 view = m_camera->GetViewMatrix();
  Matrix4 proj = m_camera->GetProjectionMatrix();

  {
    const Real angle = m_rotation * gDegreesToRadians;
    const Real c = std::cos( angle );
    const Real s = std::sin( angle );
    Matrix4 model( c, 0, s, 0, 0, 1, 0, 0, -s, 0, c, 0, 0, 0, 0, 1 );

    Vector4 diffuse( 1.0f, 0.4f, 0.4f, 1.0f );

    DrawCube( model, view, proj, diffuse );
  }
}

void ExampleScreen::DrawCube( Matrix4& model, Matrix4& view, Matrix4& projection, Vector4& diffuseColour ) const
//
// Setup the render pass and push vertices.
//
{
  Matrix4 mv = view * model;
  Matrix4 mvp = projection * view * model;

  // Set the operation type
  m_renderSystem->SetOperationType( OT_TRIANGLES );

  // Set the pass to the render system.
  HardwareShader* vertexShader = m_renderSystem->FindShaderByName( "Shader.vsh" );
  HardwareShader* pixelShader = m_renderSystem->FindShaderByName( "Shader.fsh" );
  m_renderSystem->SetShaders( vertexShader, pixelShader );

  // Set the Vertex Buffer
  std::size_t offset = 0;
  std::size_t stride = 6 * sizeof( Real );
  HardwareBuffer* buffer = m_renderSystem->FindBufferByName( "CubeBuffer" );
  if ( buffer )
  {
    m_renderSystem->SetVertexBuffers( 0, buffer, stride, offset );
  }

  // Set the Vertex input layout
  InputLayout* inputLayout = m_renderSystem->FindInputLayoutByName( "CubeLayout" );
  if ( inputLayout )
  {
    m_renderSystem->SetInputLayout( inputLayout );
  }

  // Create projection variable from desc.
  auto worldVarDef = m_renderSystem->GetUniformByName<Matrix4>( "modelViewProjectionMatrix" );
  auto modelViewVarDef = m_renderSystem->GetUniformByName<Matrix4>( "modelViewMatrix" );
  auto normalVarDef = m_renderSystem->GetUniformByName<Matrix3>( "normalMatrix" );
  auto diffuseVarDef = m_renderSystem->GetUniformByName<Vector4>( "diffuseColor" );

  // Compute the normal matrix as the inverse-transpose of the upper-left 3x3 of the model-view matrix.
  Matrix3 normalMatrix3( mv.ptr()[0], mv.ptr()[1], mv.ptr()[2], mv.ptr()[4], mv.ptr()[5], mv.ptr()[6], mv.ptr()[8],
                         mv.ptr()[9], mv.ptr()[10] );
  normalMatrix3 = normalMatrix3.inverse().transpose();

  m_renderSystem->SetUniformBinding( worldVarDef, mvp );
  m_renderSystem->SetUniformBinding( modelViewVarDef, mv );
  m_renderSystem->SetUniformBinding( normalVarDef, normalMatrix3 );
  m_renderSystem->SetUniformBinding( diffuseVarDef, diffuseColour );

  // Draw.
  m_renderSystem->Draw( 36, 0 );
}
