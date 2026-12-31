//! corners
#include "common/whole.glsl"

//! colours
#include "common/sky.glsl"
#include "common/light.glsl"
in vec2 vT;
uniform sampler2D uZ;
uniform mat4 uInvVP, uVP;
uniform vec2 uSize;
uniform float uBeams;
out vec4 o;
uniform vec2 uClip;
uniform vec3 uRay[3];
// uZ is half as fine as the picture: what lies near one dot also lies near it in memory
vec3 at(vec2 t) {
  return uEye + (uRay[0] + uRay[1] * t.x + uRay[2] * t.y) *
      (uClip.x * uClip.y / (uClip.y - textureLod(uZ, t, 0.).r * (uClip.y - uClip.x)));
}
void main() {
  vec3 P = at(vT);
  float d = distance(P, uEye), j = ign(gl_FragCoord.xy), ao = 0.;
  if (d < 6.) {
    vec2 e = 1. / uSize;
    vec3 a = at(vT + vec2(e.x, 0)) - P, a2 = P - at(vT - vec2(e.x, 0)), b = at(vT + vec2(0, e.y)) - P, b2 =
        P - at(vT - vec2(0, e.y));
    a = dot(a, a) < dot(a2, a2) ? a : a2;
    b = dot(b, b) < dot(b2, b2) ? b : b2;
    vec3 N = normalize(cross(a, b));
    float R = .045, asp = uSize.x / uSize.y;
    for (int i = 0; i < 8; i++) {
      float k = (float(i) + j) / 8., t = float(i) * 2.39996 + j * 6.2832, r = sqrt(k) * R / d * 1.9;
      vec3 v = at(vT + vec2(cos(t) / asp, sin(t)) * r) - P;
      float l = length(v);
      ao += max(dot(v / (l + 1e-5), N) - .12, 0.) * smoothstep(R * 1.6, R * .3, l);
    }
    ao = clamp(1. - ao / 8. * 1.9, 0., 1.);
  } else ao = 1.;
  float s = 0.;
  vec3 dir = (P - uEye) / d;
  float l = min(d, 5.) / 10.;
  if (dot(uSunCol, vec3(1)) > .15) for (int i = 0; i < 10; i++) {
    vec3 p = uEye + dir * l * (float(i) + j);
    vec4 q = uShadowM * vec4(p, 1.);
    float v = dapple(p);
    if (all(greaterThan(q.xyz, vec3(0))) && all(lessThan(q.xyz, vec3(1)))) v *=
        textureLod(uShadow, vec3(q.xy, q.z - .001), 0.);
    s += v * l;
  }
  float f = 0.;
  if (uBeams > .01) {
    vec3 m = uEye - (uLampA + uLampB) * .5 - uLampD * 1.25;
    float b = dot(m, dir), h = b * b - dot(m, m) + 1.69;
    if (h > 0.) {
      h = sqrt(h);
      float t0 = max(-b - h, 0.), t1 = min(-b + h, d), dt = (t1 - t0) / 18.;
      if (dt > 0.) for (int i = 0; i < 18; i++) {
        vec3 p = uEye + dir * (t0 + dt * (float(i) + j));
        float n = .35 + 1.3 * textureLod(uNoise, p.xz * .55 + p.y * .4 + uTime * vec2(.011, .007), 1.).r *
            textureLod(uNoise, p.xy * .8 - uTime * .013, 1.).g * 2.;
        for (int k = 0; k < 2; k++) {
          vec3 l = p - (k == 0 ? uLampA : uLampB);
          float d2 = dot(l, l), c = dot(l, uLampD) / sqrt(d2 + 1e-6);
          f += n * dt * smoothstep(.93, .995, c) / (.16 + d2 * 1.5) * exp(-d2 * .28);
        }
      }
    }
  }
  o = vec4(ao, s * (.35 + 1.9 * pow(max(dot(dir, uSun), 0.), 3.)), f * uBeams, 1);
}
