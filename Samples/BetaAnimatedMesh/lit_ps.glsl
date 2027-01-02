#version 120

uniform vec4 baseColor;
uniform float textured;
uniform sampler2D baseTexture;

varying vec3 vNormal;
varying vec2 vTexcoord;

void main()
{
  // One directional light from above and behind the camera.
  float diffuse = max(dot(normalize(vNormal), normalize(vec3(0.3, 0.5, 1.0))), 0.0);

  vec3 colour = baseColor.rgb;
  if (textured > 0.5)
  {
    colour *= texture2D(baseTexture, vTexcoord).rgb;
  }

  gl_FragColor = vec4(colour * (0.15 + 0.85 * diffuse), 1.0);
}
