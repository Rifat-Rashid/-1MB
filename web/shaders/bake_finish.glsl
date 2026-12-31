//! corners
#include "common/whole.glsl"

//! colours
uniform sampler2D uC, uH;
uniform float uStep, uLow, uHigh;
uniform int uKind;
layout(location = 0) out vec4 oA;
layout(location = 1) out vec4 oB;
int S;
float at(ivec2 i) {
  return texelFetch(uH, (i + S) % S, 0).r;
}
void main() {
  S = textureSize(uH, 0).x;
  ivec2 p = ivec2(gl_FragCoord.xy);
  float h = at(p), a = at(p + ivec2(1, 0)) - h, b = h - at(p - ivec2(1, 0)), c = at(p + ivec2(0, 1)) - h,
      d = h - at(p - ivec2(0, 1));
  vec2 s = mix(vec2(a + b, c + d) * .5, vec2(abs(a) < abs(b) ? a : b, abs(c) < abs(d) ? c : d), .65) /
      uStep;
  float o = 0.;
  for (int i = 0; i < 40; i++) {
    float r = 1.5 + 30. * pow(float(i) / 40., 1.4), t = float(i) * 2.39996;
    float q = (at(p + ivec2(round(vec2(cos(t), sin(t)) * r))) - h) / (r * uStep);
    o += q > .10 ? q / sqrt(1. + q * q) - .08 : 0.;
  }
  o = clamp(1. - o / 40. * 1.55, 0., 1.);
  vec4 k = texelFetch(uC, p, 0);
  oA = vec4(k.rgb, clamp((h - uLow) / (uHigh - uLow), 0., 1.));
  oB = vec4(clamp(s * .25, -.5, .5) + .5, o, k.a);
}
