//! corners
#include "common/sky.glsl"
#include "common/grid.glsl"
#include "common/wild.glsl"
in vec3 aPos;
in vec4 iA, iB, iC;
uniform mat4 uVP;
uniform vec4 uBody;
out vec3 vP, vN;
out vec2 vT;
out vec4 vC;
flat out vec3 vK;
void main() {
  float k = iC.w, c = cos(iB.x), s = sin(iB.x), size = iA.w;
  vec3 p = aPos, n = vec3(0, 1, 0);
  vT = vec2((iB.w + clamp(aPos.x + .5, .01, .99)) / 6., clamp(aPos.z + .5, .01, .99));
  bool on = onGrid(iA.xz) && k < 2.5;
  vec4 g = on ? ground(iA.xz) : vec4(iA.y, 0, 0, 0), a = k > 2.5 ? vec4(0, uRain, 0, 1) : wild(iA.xyz);
  if (on) {
    vec4 b = skin(iA.xz);
    a.g = b.g;
    if (k < .5) {
      a.r = max(b.r - max(b.a, 0.), 0.) * 1.6;
      a.a = 1.;
    }
  }  // a: snow and wet right here
  if (k > 3.5) {
    p.y = .45 * (p.x * p.x * 1.6 + p.z * p.z * 2.2 - .15);
    n = normalize(vec3(-1.44 * p.x, 1., -1.98 * p.z));
    p *= size;
    float a = cos(iB.z), b = sin(iB.z), d = cos(iB.y), e = sin(iB.y);
    p.yz = vec2(p.y * a - p.z * b, p.y * b + p.z * a);
    n.yz = vec2(n.y * a - n.z * b, n.y * b + n.z * a);
    p.xy = vec2(p.x * d - p.y * e, p.x * e + p.y * d);
    n.xy = vec2(n.x * d - n.y * e, n.x * e + n.y * d);
  } else if (k < .5 || k > 2.5) {
    float curl = iB.z * (1. - .8 * g.a);
    p.y = curl * (p.x * p.x * 1.6 + p.z * p.z * 2.2 - .15) + iB.y * p.x * (1. - g.a);
    n = normalize(vec3(-curl * p.x * 3.2 - iB.y, 1., -curl * p.z * 4.4));
    p *= size;
  } else {
    float t = aPos.x + .5, sway = sin(uTime * (1.4 + iB.y) + iA.x * 5. + iA.z * 3.) * uWind * .10 +
        sin(uTime * 3.7 + iA.x * 11.) * uWind * .03, droop = iB.z + a.r * 14. + uRain * .10;
    droop += g.a * 1.2;
    float ang = iB.y * (1. - .92 * g.a) - droop * t * (1. - .8 * g.a);
    p = vec3(cos(ang) * t, sin(ang) * t + .02 * abs(aPos.z), aPos.z * (k > 1.5 ? .8 : k > 1.001 ? .62 :
        .42));
    p.z += sway * t * t;
    n = normalize(vec3(-sin(ang), cos(ang), aPos.z * .5));
    p *= size;
    if (k < 1.5 && k > 1.001) {
      float a = (fract(iA.x * 37. + iB.x * 5.3) - .5) * (iB.w < 4.5 ? 1.7 : .5), u = cos(a), v = sin(a);
      p.yz = vec2(p.y * u - p.z * v, p.y * v + p.z * u);
      n.yz = vec2(n.y * u - n.z * v, n.y * v + n.z * u);
    }
  }
  p = vec3(p.x * c + p.z * s, p.y, -p.x * s + p.z * c);
  n = vec3(n.x * c + n.z * s, n.y, -n.x * s + n.z * c);
  vec3 w = p + vec3(iA.x, 0, iA.z);
  float y = k > 2.5 ? iA.y : g.r;
  if (k < .5 && onGrid(w.xz)) y = max(ground(w.xz).r, g.r - .004) + max(skin(w.xz).a, 0.) + .0012;
  w.y = p.y + y;
  if (k > .5 && k < 2.5) {
    if (k < 1.5 && k > 1.001) w.y += (k - 1.) * 2.5;  // sprays grow from a stem: the fraction says how high
    vec2 d = w.xz - uBody.xy, f = normalize(uBody.zw), u = vec2(dot(d, f), dot(d, vec2(-f.y, f.x)));
    float t = min(1., length(p) / max(size, .001) + (k > 1.001 && k < 1.5 ? .5 : 0.)), in_ =
        max(0., .175 - abs(u.y)) * smoothstep(.40, .24, abs(u.x)) * smoothstep(.34, .20, w.y - y) * t;
    // the truck shoves them aside
    w.xz += vec2(-f.y, f.x) * (u.y < 0. ? -1. : 1.) * in_;
    w.y -= in_ * .55 * min(1., p.y / .06);
  }
  vP = w;
  vN = n;
  vC = vec4(iC.rgb * (1. - .45 * g.a * step(k, 2.5)), 0.);
  vK = vec3(k, a.r / .024, a.g);
  gl_Position = uVP * vec4(w, 1.);
}

//! colours
#include "common/sky.glsl"
#include "common/light.glsl"
#include "common/grid.glsl"
#include "common/scans.glsl"
#include "common/wild.glsl"
#include "common/nooks.glsl"
in vec3 vP, vN;
in vec2 vT;
in vec4 vC;
flat in vec3 vK;
uniform sampler2D uLeaf;
out vec4 o;  // vK: kind, snow, wet
void main() {
  vec4 t = texture(uLeaf, vT), n = texture(uNoise, vP.xz * 9.);
  float a = clamp((t.a - .42) / max(fwidth(t.a), .05) + .5, 0., 1.);
  if (a < .15) discard;
  vec3 N = normalize(vN), V = normalize(uEye - vP);
  if (dot(N, V) < 0.) N = -N;
  vec3 alb = t.rgb * vC.rgb;
  if (vK.x < .5 || vK.x > 2.5) {
    N = bump(N, vP, t.g * .0011);
    alb *= .72 + .50 * n.r;
  }
  float w = smoothstep(0., .30, vK.z * 1.3 - .10 - n.g * .75);
  alb *= mix(1., .62, w);
  float sn = whiten(vK.y, N.y * .8 + t.g * .35 - (vK.x > .5 ? .12 : 0.), n.r);
  alb = mix(alb, mix(vec3(.86, .89, .94), vec3(.64, .68, .72), uSlush * .8), sn * .88);
  float nl = dot(N, uSun), sh = shade(vP, nl > 0. ? N : -N) * dapple(vP);
  vec3 c = light(vP, N, V, alb, mix(vK.x > .5 && vK.x < 2.5 ? .88 : .62, .36, w * (1. - sn)), 0.,
      under(vP) * (vK.x > .5 ? .85 : .92) * (onGrid(vP.xz) ? open_(vP.xz) : .9), 0., sh);
  c += alb * t.rgb * 1.2 * uSunCol * max(.2 - nl * .8, 0.) * (1. - sn) * .6 * sh;
  o = vec4(haze(min(c, 2.2), vP), a);
}
