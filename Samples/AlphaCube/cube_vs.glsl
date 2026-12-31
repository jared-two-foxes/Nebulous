#version 120

uniform mat4 u_transform;
uniform vec4 u_tint;

attribute vec4 a_vertex;
attribute vec4 a_diffuse;

varying vec4 vColour;

void main()
{
  vColour = a_diffuse * u_tint;
  gl_Position = u_transform * a_vertex;
}
