#version 120
attribute vec2 a_vertex;
uniform mat4 world;
uniform mat4 view;
uniform mat4 projection;
uniform vec2 size;
uniform vec2 offset;
uniform vec2 min_uv;
uniform vec2 max_uv;
varying vec2 uv;

void main()
{
  vec2 position = (a_vertex - vec2(0.5)) * size + offset;
  gl_Position = projection * view * world * vec4(position, 0.0, 1.0);
  uv = mix(min_uv, max_uv, a_vertex);
}
