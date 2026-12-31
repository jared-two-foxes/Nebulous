#version 120

// Each quadrant shows three elements of one matrix as red, green and blue. GLSL indexes m[column][row].
uniform mat4 u_bones[2];
uniform mat3 u_normals[2];

varying vec2 v_uv;

vec3 bone(mat4 m)
{
  return vec3(m[3][0], m[3][1], m[0][3]); // (row 0, col 3), (row 1, col 3), (row 3, col 0)
}

vec3 normal(mat3 m)
{
  return vec3(m[2][0], m[2][1], m[0][2]); // (row 0, col 2), (row 1, col 2), (row 2, col 0)
}

void main()
{
  vec3 colour;
  if (v_uv.y < 0.5)
  {
    colour = v_uv.x < 0.5 ? bone(u_bones[0]) : bone(u_bones[1]);
  }
  else
  {
    colour = v_uv.x < 0.5 ? normal(u_normals[0]) : normal(u_normals[1]);
  }
  gl_FragColor = vec4(colour, 1.0);
}
