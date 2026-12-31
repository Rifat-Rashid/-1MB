//! corners
#include "common/whole.glsl"

//! colours
uniform highp sampler2D uA;
uniform float uWiden;
out vec4 o;
void main() {
  ivec2 c = ivec2(gl_FragCoord.xy);
  float a = 65535., b = 0.;
  if (uWiden < .5) for (int i = 0; i < 64; i++) {
    float z = texelFetch(uA, c * 8 + ivec2(i & 7, i >> 3), 0).r * 65535.;
    a = min(a, floor(z));
    b = max(b, ceil(z));
  } else for (int i = 0; i < 9; i++) {
    vec4 m = floor(texelFetch(uA, clamp(c + ivec2(i % 3, i / 3) - 1, ivec2(0), ivec2(255)), 0) * 255. + .5);
    a = min(a, m.r * 256. + m.g);
    b = max(b, m.b * 256. + m.a);
  }
  b = min(b, 65535.);
  o = vec4(floor(a / 256.), mod(a, 256.), floor(b / 256.), mod(b, 256.)) / 255.;
}
