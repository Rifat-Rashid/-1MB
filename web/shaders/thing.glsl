//! corners
#include "common/sky.glsl"
#include "common/grid.glsl"
#include "common/wild.glsl"
in vec3 aPos, aNrm, aCol;
in vec4 aMat;
#ifdef COPIES
in vec4 iA, iB, iC;
#endif
uniform mat4 uVP, uModel;
uniform float uSoft, uIceY, uWild, uTyre;
uniform vec3 uOut, uFwd, uAxle;
uniform highp sampler2D uBlocks;
out vec3 vP, vN, vC, vL;
out vec4 vM;
flat out float vTone;
float lies(vec3 p) {
  if (!onGrid(p.xz)) {
    vec4 w = wild(p);
    return w.r * w.a * .55;
  }
  vec4 k = skin(p.xz);
  return max(k.r - max(k.a, 0.), 0.) * .55;
}  // hard things carry a thinner layer, here and in World.top
void main() {
  vec3 p = aPos, n = aNrm;
  vC = aCol;
  vTone = 0.;
#ifdef COPIES
  float c = cos(iA.w), s = sin(iA.w);
  p *= iB.xyz;
  n /= iB.xyz;
  p = vec3(p.x * c + p.z * s, p.y, -p.x * s + p.z * c) + iA.xyz;
  n = normalize(vec3(n.x * c + n.z * s, n.y, -n.x * s + n.z * c));
  vC = iC.rgb;
  vTone = iB.w;
  vL = aPos * iB.xyz + iB.w * 9.;
  if (aMat.z < 8.5) p.y += lies(p) * smoothstep(.15, .75, n.y);
#else
  p = (uModel * vec4(p, 1.)).xyz;
  n = normalize(mat3(uModel) * n);
  vL = aPos;
  if (aCol.g > 1.5) {
    vC = aCol.rrr;
    if (uSoft > .5) {
      vec4 b = texelFetch(uBlocks, ivec2(int(aCol.g - 1.5), int(uTyre + .5)), 0);
      p -= (uFwd * b.g + uAxle * b.b) * aCol.b + (mat3(uModel) * vec3(normalize(aPos.xy), 0)) * b.r * .30 *
          aCol.b;
      vTone = b.a;
    }
  }  // each block of rubber as the physics has it
  if (uSoft > .5) {  // rubber gives way where the ground is, and swells beside it
    vec4 k = skin(p.xz);
    float s = max(k.r - max(k.a, 0.), 0.), h = max(max(ground(p.xz).r + s, solid(p.xz) + s * .55), uIceY) +
        .0004, in_ = h - p.y;
    if (in_ > 0.) {
      p.y += min(in_, .03);
      float r = length(aPos.xy);
      p += uOut * sign(aPos.z) * min(in_, .012) * .42 * smoothstep(.0545, .044, r);
    } else {
      float near = smoothstep(.02, 0., -in_);
      p += uOut * sign(aPos.z) * near * .0016 * smoothstep(.055, .045, length(aPos.xy));
    }
  } else if (uWild > .5 && aMat.z > 8.5 && aMat.z < 9.5) p.y += lies(p) * smoothstep(.15, .75, n.y);
#endif
  vP = p;
  vN = n;
  vM = aMat;
  gl_Position = uVP * vec4(p, 1.);
}

//! colours
#include "common/sky.glsl"
#include "common/light.glsl"
#include "common/grid.glsl"
#include "common/wild.glsl"
#include "common/nooks.glsl"
in vec3 vP, vN, vC, vL;
in vec4 vM;
flat in float vTone;
uniform vec4 uDirt, uBody;
uniform float uShell, uBrake, uBack, uBeam, uGlowI, uWild;
uniform sampler2D uRock, uRockB, uBark, uBarkB;
out vec4 o;  // beads of water: normal is pushed, x: how much of the place they take
vec3 beads(vec3 l, vec3 N, float much, out float on) {
  vec2 q = abs(N.y) > .6 ? l.xz : abs(N.z) > .5 ? l.xy : l.zy;
  on = 0.;
  vec2 s = vec2(0);
  for (int k = 0; k < 2; k++) {
    vec2 u = q * (k == 0 ? 190. : 340.);
    u.y += k == 0 ? 0. : 3.3;
    vec2 c = floor(u), r = h2(c + float(k) * 19.), d = fract(u) - .25 - r * .5;
    float R = .10 + .22 * r.x, m = length(d);
    if (r.y < much * .8 && m < R) {
      s += d / R * .9;
      on = 1.;
    }
  }
  return vec3(s, 0.);
}
void main() {
  int k = int(vM.z + .5);
  vec3 N = normalize(vN), V = normalize(uEye - vP), alb = vC;
  if (dot(N, V) < 0. && k == 7) N = -N;
  float rough = vM.x, metal = vM.y, ao = vM.w, coat = 0., turn = min(length(fwidth(vN)) * 6., 1.);
  vec3 a = abs(N);
  vec2 uv = a.y > a.x && a.y > a.z ? vL.xz : a.x > a.z ? vL.zy : vL.xy;
  float own = k == 3 ? 0. : vTone;
  vec4 n1 = texture(uNoise, uv * 3.1 + own), n2 = texture(uNoise, uv * 11. + own);
  vec3 glow = vec3(0);
  if (k == 1) {
    coat = 1.;
    float w = smoothstep(.70, .78, n2.r * .6 + n1.g * .5);
    alb = mix(alb * (.93 + .14 * n1.r), vec3(.10, .085, .075), w * .55);
    coat *= 1. - w;
    if (uShell > .5) {
      vec3 fw = fwidth(vL) + 1e-5;
      float l = 0.;
      for (int i = 0; i < 3; i++) {
        float x = i == 0 ? .0665 : i == 1 ? -.0285 : -.1150;
        l = max(l, (1. - smoothstep(.0004, .0004 + fw.x * 1.2, abs(vL.x - x))) * min(1., .0008 / fw.x) *
            step(.094, vL.y) * step(vL.y, .2015) * step(.5, a.z));
      }
      l = max(l, (1. - smoothstep(.0004, .0004 + fw.y * 1.2, abs(vL.y - .1035))) * min(1., .0008 / fw.y) *
          step(vL.x, .0665) * step(-.115, vL.x) * step(.5, a.z));
      l = max(l, (1. - smoothstep(.0004, .0004 + fw.z * 1.2, abs(abs(vL.z) - .0625))) *
          min(1., .0008 / fw.z) * step(.074, vL.x) * step(.154, vL.y));
      l = 1. - l;
      float well = step(abs(vL.z), .0785) * step(vL.y, .146) * smoothstep(.0705, .0690,
          length(vec2(abs(vL.x) - .15, vL.y - .072)));
      well = max(well, step(.1040, vL.y) * step(vL.y, .2085) * step(abs(vL.z), vL.y < .1545 ? .0740 :
          .0700 - max(vL.y - .155, 0.) * .2) * step(vL.y < .1545 ? -.2130 : -.2170, vL.x) *
          step(vL.x, .0664));
      alb = mix(alb, vec3(.014), well);
      coat *= 1. - well;
      rough = mix(rough, .9, well);
      alb *= mix(.16, 1., l);
      ao *= mix(.4, 1., l);
    }
  } else if (k == 6) {
    float g = texture(uNoise, vL.xz * vec2(3., 26.) + vL.y * 20.).r;
    alb *= .62 + .75 * g;
  } else if (k == 7) {
    alb *= .80 + .32 * n2.r;
    float w = sin(uv.x * 2600.) * sin(uv.y * 2600.);
    alb *= 1. + .10 * w;
  } else if (k == 8) {  // stone: the made surface from three sides
    vec3 t = pow(a, vec3(5.));
    t /= t.x + t.y + t.z;
    vec3 q = vP * 2.1 + vTone * 3.;
    vec4 c0 = texture(uRock, q.zy) * t.x + texture(uRock, q.xz) * t.y + texture(uRock, q.xy) * t.z, sx =
        texture(uRockB, q.zy), sy = texture(uRockB, q.xz), sz = texture(uRockB, q.xy);
    vec4 r1 = texture(uNoise, vP.xz * 1.9 + vP.y), r2 = texture(uNoise, vP.zy * 6.5 + vTone);
    alb = c0.rgb * c0.rgb * (.70 + .60 * vTone) * mix(vec3(1), vec3(1.10, .98, .84), r1.g);
    float nook = sx.b * t.x + sy.b * t.y + sz.b * t.z;
    sx = (sx - .5) * 4.;
    sy = (sy - .5) * 4.;
    sz = (sz - .5) * 4.;
    vec3 g = vec3(0, sx.y, sx.x) * t.x + vec3(sy.x, 0, sy.y) * t.y + vec3(sz.xy, 0) * t.z;
    g -= N * dot(g, N);
    vec3 N0 = N;
    N = normalize(N - g * .75);
    rough = .80;
    float m = smoothstep(.62, .98, N0.y * .80 + r1.g * .55 + (r2.r - .5) * .5 + (nook - .7) * -.25) * .92;
    vec4 f = texture(uNoise, vP.xz * 8.7 + vP.y * 3.);
    alb = mix(alb, mix(vec3(.022, .034, .008), vec3(.120, .150, .036), f.r * f.r * 1.6), m);
    N = normalize(mix(N, normalize(N0 + vec3(f.g - .5, 0., f.b - .5) * .9), m));
    ao *= (.50 + .50 * smoothstep(-.35, .5, vN.y)) * mix(nook, 1., m * .5);
  } else if (k == 9) {  // bark: runs up a trunk, or along a root or log
#ifdef COPIES
    vec3 b = vL - vTone * 9.;
    float u = atan(b.z, b.x) * .15915, u2 = fract(u);
    u = fwidth(u) <= fwidth(u2) + 1e-4 ? u : u2;
    vec2 q = vec2(u * 2., b.y * 1.15 + vTone * 5.);
    vec3 side = normalize(vec3(-b.z, 0, b.x) + 1e-5), along = vec3(0, 1, 0);
#else
    vec2 q = vec2((vP.y + vP.x) * 1.6, vP.z * 1.3);
    vec3 side = normalize(vec3(.7, .7, 0)), along = vec3(0, 0, 1);
#endif
    vec4 c0 = texture(uBark, q), s0 = texture(uBarkB, q);
    alb = vC * c0.rgb * c0.rgb * 9.5;
    s0.xy = (s0.xy - .5) * 4.;
    vec3 N0 = N;
    N = normalize(N - (side * s0.x + along * s0.y) * .6);
    ao *= s0.b;
    rough = .88;
    vec4 f = texture(uNoise, vec2(q.x * 9., q.y * 11.));
    float m = smoothstep(.50, .74, n1.g + .30 * N0.y + (c0.a - .5) * .3 - smoothstep(.1, 1.4, vP.y) *
        .22) * .85;
    alb = mix(alb, mix(vec3(.022, .032, .008), vec3(.095, .120, .032), f.r * f.g * 2.4), m);
  } else if (k == 3) {
    alb *= .8 + .5 * n2.r;
  } else if (k == 4) {
    glow = vec3(1., .86, .62) * uBeam * 9.;
  } else if (k == 5) {
    glow = vec3(1., .03, .015) * (.10 + uBrake * 2.6);
  } else if (k == 10) {
    glow = vec3(1., .55, .18) * uGlowI;
  } else if (k == 11) {
    glow = vec3(1., .95, .84) * uBack * 7.;
  } else if (k == 12) {
    glow = vC * (.12 + uGlowI * .16);
  }  // what the drive leaves on it
  float mudy = 0.;
  if (uShell > .5) {
    float y = vL.y + (n1.r - .5) * .05 + (n2.r - .5) * .018, w = min(abs(abs(vL.x) - .15), .12);
    mudy = smoothstep(.150 - w * .30, .090 - w * .22, y) * uDirt.x;
    vec4 n3 = texture(uNoise, uv * 27.), n4 = texture(uNoise, uv * 61. + .3);
    float low = smoothstep(.185, .085, y) * (.35 + .65 * smoothstep(.16, .02, abs(abs(vL.x) - .165))) *
        uDirt.x;
    mudy = max(mudy, max(smoothstep(.07, .0, n3.b - low * .40) * .9, smoothstep(.07, .0, n4.b - low *
        .46) * .75) * step(.02, low));
    mudy = max(mudy, low * .35 * smoothstep(.3, .8, n1.r * .5 + n3.r * .5));
  } else if (k == 3) mudy = uDirt.x * smoothstep(.95 - uDirt.x * .7, .30, vM.w - (n1.r - .5) * .7) +
      uDirt.x * .35, mudy = max(mudy, smoothstep(.10, .62, vTone * 1.05 - n2.r * .62 - n1.g * .18));
  vec3 mc = mix(vec3(.165, .110, .067), vec3(.085, .054, .032), uDirt.y * .7) * (.75 + .5 * n2.g);
  mudy = clamp(mudy, 0., 1.);
  alb = mix(alb, mc, mudy * .93);
  rough = mix(rough, mix(.9, .38, uDirt.y), mudy);
  metal *= 1. - mudy;
  coat *= 1. - mudy;
  glow *= 1. - mudy * .6;
  vec2 sky = uDirt.zy;
  if (uWild > .5) {
    vec4 a = wild(vP);
    sky = vec2(a.r / .024, smoothstep(0., .30, a.g * 1.3 - .10 - (n1.g * .5 + n2.g * .5) * .75));
  }  // how much snow, how wet
  float w = sky.y;
  if (k != 8 && k != 9) w *= .8;
  float open = smoothstep(-.2, .5, N.y) * .5 + .5;
  alb *= mix(1., .62, w * open * (1. - metal) * (k == 1 ? .15 : 1.));
  rough = mix(rough, k == 1 ? rough : max(.22, rough * .5), w * open);
  if ((k == 1 || k == 0) && w > .3 && uShell > -.5) {
    float on;
    vec3 s = beads(vL, N, smoothstep(.3, 1., w), on);
    if (on > .5) {
      N = normalize(N + (a.y > .6 ? vec3(s.x, 0, s.y) : a.z > .5 ? vec3(s.xy, 0) : vec3(0, s.y, s.x)) *
          .55);
      rough = .06;
      coat = 1.;
    }
  }  // snow lies where it can
  float sn = whiten(sky.x, vN.y + (n1.r - .5) * .5 + (n2.r - .5) * .22, n2.g) *
      step(float(k == 4 || k == 10), .5);
  if (k == 3) sn = uDirt.w * smoothstep(.35, .75, n1.r * .6 + (1. - vM.w) * .9 + n2.g * .3 - .15) * .85;
  alb = mix(alb, mix(vec3(.86, .89, .94), vec3(.64, .68, .72), uSlush * .8), sn);
  rough = mix(rough, mix(.75, .42, uSlush), sn);
  metal *= 1. - sn;
  coat *= 1. - sn;
  if (sn > .01) N = normalize(mix(N, normalize(vN + vec3(0, .4, 0)), sn));
  if (uShell < .5) ao *= mix(1., under(vP), k == 3 ? .35 : k == 8 || k == 9 ? 1. : 0.);
  else ao *= mix(.42, 1., smoothstep(.070, .135, vL.y));
  vec3 c = light(vP, N, V, alb, clamp(rough, .05, 1.), metal, ao, coat) + glow;
  if (k == 1 && uShell > .5) {
    // metallic paint: sky, trees and ground run over the panels, which bulge a little, and slide along them
    // as the truck drives by
    vec3 B = normalize(N + vec3(uBody.z * vL.x * 1.8, clamp((vL.y - .128) * 7., -.3, .4), uBody.w * vL.x *
        1.8)), R = reflect(-V, B);
    float F = (.20 + .60 * pow(1. - max(dot(N, V), 0.), 4.)) * coat * mix(.4, 1., ao), go = vP.x * .55,
        az = atan(R.z, R.x) * .15915;
    float t = textureLod(uNoise, vec2(az * 9. + go * 1.8, .63), 1.5 + turn * 4.).r, up =
        smoothstep(-.06, .10, R.y), bars = mix(.55, mix(.35, 2.3, smoothstep(.44, .58, t + R.y * .12)), up);
    bars = mix(bars, 1., turn);  // trunks stand dark before the light between them
    c = c * (1. - F * .55) + env(R, .08 + turn * .5, go) * bars *
        mix(vec3(1), alb / max(max(alb.r, alb.g), max(alb.b, .05)), .55) * F;
  }
  if (k == 7) c += alb * uSunCol * .25 * max(dot(-N, uSun), 0.) * dapple(vP);
  o = vec4(haze(c, vP), 1.);
}
