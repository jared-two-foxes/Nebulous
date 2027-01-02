#version 120

varying vec3 vNormal;
varying vec2 vTexcoord;

void main()
{
  // One directional light from above and behind the camera.
  float diffuse = max(dot(normalize(vNormal), normalize(vec3(0.3, 0.5, 1.0))), 0.0);

  // A checker drawn from the texture coordinates.
  float check = mod(floor(vTexcoord.x * 24.0) + floor(vTexcoord.y * 8.0), 2.0);
  vec3 colour = mix(vec3(0.9, 0.55, 0.2), vec3(0.95, 0.85, 0.6), check);

  gl_FragColor = vec4(colour * (0.15 + 0.85 * diffuse), 1.0);
}
