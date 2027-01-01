uniform mat4  world;
uniform mat4  view;
uniform mat4  projection;

attribute vec3 a_vertex;        // vertex position
attribute vec4 a_diffuse;       // vertex colour

varying vec4 v_diffuse;

void main(void)
{
  // Make it a 4 value vector.
  vec4 vert = vec4( a_vertex, 1.0 );

  // The matrices are for column vectors, so they apply from the right: world first.
  gl_Position = projection * view * world * vert;

  v_diffuse = a_diffuse;
}