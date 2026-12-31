#version 120

attribute vec4 a_vertex;
attribute vec2 a_texcoord;

varying vec2 v_uv;

void main()
{
  v_uv = a_texcoord;
  gl_Position = a_vertex;
}
