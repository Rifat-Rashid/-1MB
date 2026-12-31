//! corners
#include "common/whole.glsl"

//! colours
uniform sampler2D uGround, uPlace, uKinds, uLevels;
uniform vec4 uPool[3], uGrid;
uniform float uLevel[3], uCell, uSkim, uIce, uRing;
out vec4 o;
void main() {
  ivec2 i = ivec2(gl_FragCoord.xy);
  vec4 g = texelFetch(uGround, i, 0), p = texelFetch(uPlace, i, 0), k =
      textureLod(uKinds, (p.gr * 15. + .5) / 16., 0.);
  vec2 q = uGrid.xy + vec2(mod(float(i.x) - uRing, uGrid.z), i.y) * uCell;  // y: from the middle of the way
  float m = k.r * p.b * 1.4, hard = min(m, g.b), s = (m - .62 * hard) * k.a, wet = k.g, deep = -.02, lies =
      0.;
  int id = int(p.a * 255. + .5);
  if (id > 0) {
    float l = texelFetch(uLevels, ivec2(id, 0), 0).r;
    if (l > -8.) deep = max(l - g.r, -.02);
  }
  for (int n = 0; n < 3; n++) {
    vec4 b = uPool[n];
    if (q.x > b.x && q.x < b.y && q.y > b.z && q.y < b.w) {
      float d = uLevel[n] - g.r;
      s *= max(smoothstep(.001, -.002, d), smoothstep(.4, .9, uIce));
      wet = max(wet, smoothstep(-.022, -.002, d));
      lies = max(lies, smoothstep(0., .004, d));
    }
  }  // snow drowns in a puddle until it stands above it; on a frozen one it lies
  float d = max(deep, 0.), r = mix(max(d, s), d + max(0., s - .003 * smoothstep(0., .002, d)),
      smoothstep(.3, 1., uSkim));
  o = vec4(r, max(wet, smoothstep(-.006, 0., deep)) + lies * (1. - smoothstep(.4, .9, uIce)),
      clamp(hard * .38 * k.a / .0015, 0., 1.) * (1. - smoothstep(.001, .013, m - hard)), deep);
}
