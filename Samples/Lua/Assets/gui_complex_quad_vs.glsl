
uniform mat4  projection;
uniform vec4  texcoord;
uniform vec4  left;  // lower left (xy) and upper left (zw) corners, in pixels from the bottom left
uniform vec4  right; // lower right (xy) and upper right (zw) corners

attribute vec2 a_vertex; // vertex position

varying vec2 v_texcoord;

void main(void)
{ 
  // Store the texture coordinates.
  v_texcoord  = texcoord.xy + a_vertex * (texcoord.zw - texcoord.xy);

  // Place the unit quad on the four corners.
  vec2 lower = mix( left.xy, right.xy, a_vertex.x );
  vec2 upper = mix( left.zw, right.zw, a_vertex.x );

  // Generate the vertex position
  gl_Position = projection * vec4( mix( lower, upper, a_vertex.y ), -10.0, 1.0 );
}