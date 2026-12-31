//! corners
#include "common/whole.glsl"

//! colours
uniform sampler2D uA;
out vec4 o;
void main() {
  ivec2 p = ivec2(gl_FragCoord.xy), z = textureSize(uA, 0) - 1;
  float n = 0.;
  for (int j = -2; j <= 2; j++) for (int i = -2; i <= 2; i++) n =
      max(n, texelFetch(uA, clamp(p + ivec2(i, j), ivec2(0), z), 0).r);
  o = vec4(n, 0, 0, 1);
}
