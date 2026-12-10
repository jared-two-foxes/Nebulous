#version 120
attribute vec4 a_vertex;
attribute vec4 a_diffuse;
attribute vec4 a_texcoord;
uniform mat4 projection;
varying vec4 color;
varying vec2 uv;

void main()
{
  gl_Position = projection * a_vertex;
  color = a_diffuse;
  uv = a_texcoord.xy;
}
