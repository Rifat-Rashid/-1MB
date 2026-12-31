//! corners
#include "common/whole.glsl"

//! colours
in vec2 vT;
uniform float uTime;
out vec4 o;
vec2 h2(vec2 p) {
  return fract(sin(vec2(dot(p, vec2(127.1, 311.7)), dot(p, vec2(269.5, 183.3)))) * 43758.5453);
}
void main() {
  vec2 s[2];
  for (int k = 0; k < 2; k++) {
    s[k] = vec2(0);
    vec2 q = vT * 16., c = floor(q);
    for (int i = -1; i <= 1; i++) for (int j = -1; j <= 1; j++) {
      vec2 e = c + vec2(i, j), n = mod(e, 16.) + float(k) * 41.;
      vec2 r = h2(n);
      float a = uTime * 1.5 + r.x * 9.1, l = floor(a), f = a - l;
      vec2 o = h2(n + l * 3.1), d = q - e - .2 - o * .6;
      float m = length(d), w = m - f * 1.1;
      s[k] += step(.42, fract((o.x + o.y) * 7.3)) * d / (m + .02) * sin(w * 26.) * exp(-w * w * 60.) *
          (1. - f) * (1. - f);
    }
  }
  o = vec4(s[0], s[1]);
}
