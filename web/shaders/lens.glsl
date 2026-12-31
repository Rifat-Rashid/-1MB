//! corners
#include "common/whole.glsl"

//! colours
float ign(vec2 p) {
    return fract(52.9829189 * fract(dot(p, vec2(.06711056, .00583715))));
  }
  in vec2 vT;
  uniform sampler2D uA, uB;
  uniform vec2 uSize;
  out vec4 o;  // colour, and how much of it is smeared over from things before the truck
  void main() {
    ivec2 p = ivec2(gl_FragCoord.xy);
    vec4 v = texelFetch(uA, p, 0);
    float c = abs(v.a), R = max(c, texelFetch(uB, p / 8, 0).r);
    if (R < .4) {
      o = vec4(v.rgb, 0.);
      return;
    }
    R += .4;
    float n = R < 5. ? 14. : 30., turn = ign(gl_FragCoord.xy) * 6.2832;
    vec2 e = 1. / uSize;
    vec4 back = vec4(v.rgb, 1.) * (v.a < -.5 ? .0002 : .6 / max(c * c, 1.)), front = vec4(0);
    for (float i = 0.; i < n; i++) {
      float r = sqrt((i + .5) / n) * R, a = i * 2.39996 + turn;
      vec4 s = textureLod(uA, vT + vec2(cos(a), sin(a)) * r * e, 0.);
      float q = abs(s.a), on;
      if (s.a < -.5) {
        on = smoothstep(r - .8, r + .8, q) / max(q * q, 1.);
        front += vec4(s.rgb, 1.) * on;
        if (v.a < -.5) continue;
        q = 0.;
      } else {
        if (s.a > v.a) q = min(q, max(c * 1.4, .2));
        on = smoothstep(r - .8, r + .8, q) / max(q * q, 1.);
        back += vec4(s.rgb, 1.) * on;
      }
    }
    front *= R * R / n;
    float k = clamp(front.a, 0., 1.);
    vec3 b = back.rgb / back.a;
    o = vec4(front.a > .001 ? mix(b, front.rgb / front.a, k) : b, k);
  }
