//! corners
uniform mat4 uVP;
uniform vec4 uRect;
uniform float uY;
out vec3 vP;
void main() {
  vec2 q = vec2(gl_VertexID & 1, gl_VertexID >> 1);
  vP = vec3(mix(uRect.x, uRect.y, q.x), uY, mix(uRect.z, uRect.w, q.y));
  gl_Position = uVP * vec4(vP, 1.);
}

//! colours
#include "common/sky.glsl"
#include "common/light.glsl"
#include "common/grid.glsl"
#include "common/nooks.glsl"
#include "common/mirror.glsl"
in vec3 vP;
uniform sampler2D uWave;
uniform vec4 uWaveAt, uBed;
uniform vec4 uKind_;
out vec4 o;
// uBed: as World.flow has it. uKind_: the middle of the part, how murky, how deep a bed is cut, how far
// across the grid's own water reaches
vec2 bed_(vec2 q) {
  vec2 b = vec2(uBed.x, abs(uBed.y));
  q.y *= sign(uBed.y);
  float t = clamp(dot(q, b) / dot(b, b), -1., 1.);
  if (q.y < 0.) return vec2(distance(q, b * t), length(vec2(-q.x - b.x, min(-q.y - b.y, 0.))));
  return vec2(distance(q, b * t), length(vec2(q.x - b.x, min(q.y - b.y, 0.))));
}  // how far from its middle: where it crosses, and where it comes and goes
void main() {
  vec2 q = vP.xz;
  vec4 g = ground(q);
  float deep = vP.y - g.r, off = q.y - middle(q.x), runs = step(.01, uBed.z), away = abs(off);
  vec2 on = vec2(9), run = vec2(0);
  float mid = 9.;
  if (runs > .5) {
    on = bed_(vec2(q.x - uKind_.x, off));
    mid = min(on.x, on.y);
    if (away > 1.5) {
      deep = uKind_.z * (1. - mid * mid / (uBed.z * uBed.z));
      if (away > 9.) discard;
    }
  }
  if (deep < 0. || (runs < .5 && away > uKind_.w)) discard;
  vec2 s = vec2(0);
  vec2 u = (q - uWaveAt.xy) / uWaveAt.zw;
  vec4 n1 = texture(uNoise, q * 1.3), n2 = texture(uNoise, q * 5.);
  if (all(greaterThan(u, vec2(.01))) && all(lessThan(u, vec2(.99)))) {
    vec2 e = vec2(1. / 128., 0);
    s = vec2(texture(uWave, u + e.xy).r - texture(uWave, u - e.xy).r, texture(uWave, u + e.yx).r -
        texture(uWave, u - e.yx).r) / (2. / 128. * uWaveAt.zw);
  }
  float white = 0.;
  if (runs > .5) {
    // it runs: ripples are carried along and made anew twice in turn, and behind every stone that stands
    // out of it there is foam
    vec2 f = normalize(mix(normalize(-uBed.xy), vec2(0, -sign(uBed.y)), smoothstep(-.12, .12, on.x -
        on.y)));
    float v = smoothstep(uBed.z * 1.05, uBed.z * .35, mid) * (1. - smoothstep(.3, .8, uIce)), t = uTime *
        1.1, p = fract(t), p2 = fract(t + .5), m = abs(1. - 2. * p);
    vec2 w = f * uBed.w * 1.1;
    run = f;
    vec4 a = mix(texture(uNoise, (q - w * p) * 3.1), texture(uNoise, (q - w * p2) * 3.1 + .37), m), b =
        mix(texture(uNoise, (q - w * p) * 8.3 + .2), texture(uNoise, (q - w * p2) * 8.3 + .61), m);
    s += ((a.rg - .5) * .20 + (b.rg - .5) * .11) * (.25 + .75 * v);
    float wake = 0.;
    if (away < 1.5) for (int i = 0; i < 5; i++) {
      float l = float(i) * .022;
      wake = max(wake, smoothstep(-.010, .003, solid(q - f * l + vec2(-f.y, f.x) * (b.b - .5) * .02) -
          vP.y) * (1. - l * 8.));
    }
    white = v * clamp(wake * smoothstep(.36, .70, b.r * .5 + a.g * .6) * 1.1 +
        smoothstep(.012, .003, deep) * smoothstep(.50, .80, a.r * .9 + b.g * .15) * .3, 0., 1.);
  }
  float ice = smoothstep(0., .25, uIce * 1.35 - clamp(deep / .05, 0., 1.) * .62 - n1.g * .40);
  // from the bank outward, and back again
  vec2 w = vec2(texture(uNoise, q * 1.1 + uTime * .010).r - texture(uNoise, q * 1.1 + uTime * .010 +
      .01).r, texture(uNoise, q * 1.1 - uTime * .008 + .4).r - texture(uNoise, q * 1.1 - uTime * .008 +
      .41).r) * (.15 + uWind) * .5;
  s = (s + rings(q, uTime) * uRain * .26 + w) * (1. - ice);
  vec3 N = normalize(vec3(-s.x, 1., -s.y)), V = normalize(uEye - vP);
  float nv = max(dot(N, V), .02), F = .04 + .96 * pow(1. - nv, 3.6);
  vec3 R = reflect(-V, N);
  R.y = abs(R.y);
  float fine = min(.45, length(fwidth(s)) * 1.6), rough = max(mix(.02, .22, ice), fine);
  vec3 mir = mirrored(vP, N, ice, env(R, rough));
  float murk = 1. - exp(-deep * uKind_.y), sh = shade(vP, vec3(0, 1, 0)) * dapple(vP);
  vec3 body = mix(vec3(.075, .080, .058), mix(vec3(.105, .074, .045), vec3(.060, .040, .022),
      smoothstep(45., 70., uKind_.y)), smoothstep(12., 34., uKind_.y)) * (uSkyLow * .55 + uSunCol * .5 *
      sh) * mix(1., .75, under(vP));
  float a = clamp(murk * .93 + .05, 0., 1.);
  vec3 c = body;
  float foam = smoothstep(.10, .30, length(s)) * .25;
  c += foam * uSkyLow * .3;
  {
    vec3 w_ = vec3(.62, .64, .62) * (uSkyLow * .5 + uSunCol * .4 * sh) + lamps(vP, vec3(0, 1, 0), V,
        vec3(.5), .8, vec3(0));
    c = mix(c, w_, white * .8);
    a = mix(a, .85, white * .8);
    F *= 1. - white * .7;
  }
  if (ice > .01) {
    float crack = smoothstep(.53, .50, abs(n1.r - .5) + .5) * .5;
    vec3 ic = mix(vec3(.30, .38, .42), vec3(.62, .70, .76), n2.r * .5 + crack * .6) *
        (uSkyLow * .7 + uSkyTop * .3 + uSunCol * .5 * sh);
    c = mix(c, ic, ice * .72);
    a = mix(a, .93, ice);
    float lo = .0004 + (n2.g * .5 + n1.r * .5) * .0050, sn = smoothstep(lo - .0007, lo + .0012, uIceSnow);
    {
      vec4 f = texture(uNoise, q * 13. + .5);
      sn = max(sn, smoothstep(f.a - .04, f.a + .04, uIceSnow / .0016) * smoothstep(.42, .26, f.b) * .92) *
          step(.00002, uIceSnow);
    }
    sn *= ice;
    if (sn > .003) {
      vec3 sc = light(vP, vec3(0, 1, 0), V, mix(vec3(.82, .86, .92), vec3(.58, .62, .66), uSlush * .8),
          mix(.7, .4, uSlush), 0., under(vP), 0.);
      c = mix(c, sc, sn);
      a = mix(a, 1., sn);
      F *= 1. - sn;
    }
  }
  c = c * a * (1. - F) + mir * F + uSunCol * sh * glare(N, V, uSun, max(rough, .09), vec3(.02)) +
      lamps(vP, N, V, vec3(0), max(rough, .16), vec3(.03));
  a = a * (1. - F) + F;
  c = c / max(a, .001);
  c = haze(c, vP) * a;
  float shore = smoothstep(0., .0025, deep) * smoothstep(9., 7., away);
  o = vec4(c, a) * shore;
}
