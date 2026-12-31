//! corners
#include "common/whole.glsl"

//! colours
uniform sampler2D uA, uB, uC;
out vec4 o;
void main() {
  ivec2 p = ivec2(gl_FragCoord.xy), z = textureSize(uA, 0) - 1;
  vec4 v = texelFetch(uA, p, 0);
  float c = texelFetch(uB, p, 0).a, R = max(abs(c), texelFetch(uC, p / 8, 0).r);
  if (R < .4) {
    o = v;
    return;
  }
  vec4 s = v * 1.4;
  float w = 1.4;
  for (int j = -1; j <= 1; j++) for (int i = -1; i <= 1; i++) {
    if (i == 0 && j == 0) continue;
    ivec2 q = clamp(p + ivec2(i, j), ivec2(0), z);
    float d = texelFetch(uB, q, 0).a, k = (abs(i) + abs(j) == 1 ? 1. : .7) /
        (1. + 4. * max(0., abs(d - c) - .8));
    s += texelFetch(uA, q, 0) * k;
    w += k;
  }
  o = s / w;
}
