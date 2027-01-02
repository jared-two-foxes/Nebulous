#version 120

uniform mat4 view;
uniform mat4 projection;
uniform mat4 world;
// MaxSkinningJoints in Beta/Mesh/JointPalette.h.
uniform mat4 joints[60];

attribute vec3 a_vertex;
attribute vec3 a_normal;
attribute vec2 a_texcoord;
attribute vec4 a_blendindices;
attribute vec4 a_blendweights;

varying vec3 vNormal;
varying vec2 vTexcoord;

void main()
{
  mat4 skin = a_blendweights.x * joints[int(a_blendindices.x)] + a_blendweights.y * joints[int(a_blendindices.y)] +
              a_blendweights.z * joints[int(a_blendindices.z)] + a_blendweights.w * joints[int(a_blendindices.w)];
  mat4 model = world * skin;

  // The cofactor matrix keeps normals at right angles to the surface under uneven scales.
  mat3 normalMatrix = mat3(cross(model[1].xyz, model[2].xyz), cross(model[2].xyz, model[0].xyz),
                           cross(model[0].xyz, model[1].xyz));
  vNormal = normalMatrix * a_normal;
  vTexcoord = a_texcoord;
  gl_Position = projection * view * model * vec4(a_vertex, 1.0);
}
