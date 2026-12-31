//! corners
#include "common/whole.glsl"

//! colours
in vec2 vT;
uniform sampler2D uA, uZ, uB;
uniform vec2 uClip;
uniform vec3 uShaft, uHalo;
out vec4 o;
#include "common/lens.glsl"
void main() {
  ivec2 p = ivec2(gl_FragCoord.xy) * 2, z = textureSize(uZ, 0) - 1;
  vec4 v[4];
  float most = 0.;
  for (int i = 0; i < 4; i++) {
    ivec2 q = min(p + ivec2(i & 1, i >> 1), z);
    float d = uClip.x * uClip.y / (uClip.y - texelFetch(uZ, q, 0).r * (uClip.y - uClip.x));
    v[i] = vec4(texelFetch(uA, q, 0).rgb, smear(d));
    if (abs(v[i].a) >= abs(most)) most = v[i].a;
  }
  vec4 m = vec4(0);
  for (int i = 0; i < 4; i++) {
    float w = .03 + smoothstep(.4, .9, abs(v[i].a) / max(abs(most), .01));
    w /= 1. + max(v[i].r, max(v[i].g, v[i].b)) * .06;
    m += vec4(v[i].rgb, 1.) * w;
  }
  vec4 x = textureLod(uB, vT, 0.);
  o = vec4(min(m.rgb / m.a * mix(1., x.r, .85) + uShaft * x.g + uHalo * x.b, vec3(18)), most);
}
