#version 120

uniform mat4 view;
uniform mat4 projection;
uniform mat4 world;

attribute vec3 a_vertex;
attribute vec3 a_normal;
attribute vec2 a_texcoord;

varying vec3 vNormal;
varying vec2 vTexcoord;

void main()
{
  // The cofactor matrix keeps normals at right angles to the surface under uneven scales.
  mat3 normalMatrix = mat3(cross(world[1].xyz, world[2].xyz), cross(world[2].xyz, world[0].xyz),
                           cross(world[0].xyz, world[1].xyz));
  vNormal = normalMatrix * a_normal;
  vTexcoord = a_texcoord;
  gl_Position = projection * view * world * vec4(a_vertex, 1.0);
}
