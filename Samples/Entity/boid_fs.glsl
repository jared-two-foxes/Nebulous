#version 120
uniform sampler2D diffuseTexture;
varying vec2 uv;

void main()
{
  gl_FragColor = texture2D(diffuseTexture, uv);
}
