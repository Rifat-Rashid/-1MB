//! corners
#include "common/whole.glsl"

//! colours
uniform sampler2D uA;
out vec4 o;
void main() {
  ivec2 p = ivec2(gl_FragCoord.xy) * 8, z = textureSize(uA, 0) - 1;
  float n = 0.;
  for (int j = 0; j < 8; j += 2) for (int i = 0; i < 8; i += 2) n =
      max(n, -texelFetch(uA, min(p + ivec2(i + (j >> 1 & 1), j), z), 0).a);
  o = vec4(n, 0, 0, 1);
}
