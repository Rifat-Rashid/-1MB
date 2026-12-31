//! corners
in vec3 aPos, aNrm;
uniform mat4 uVP, uModel;
out vec3 vP, vN, vL;
void main() {
  vec4 p = uModel * vec4(aPos, 1.);
  vP = p.xyz;
  vN = mat3(uModel) * aNrm;
  vL = aPos;
  gl_Position = uVP * p;
}

//! colours
#include "common/sky.glsl"
#include "common/light.glsl"
in vec3 vP, vN, vL;
uniform vec4 uDirt;
out vec4 o;
void main() {
  vec3 N = normalize(vN), V = normalize(uEye - vP);
  if (dot(N, V) < 0.) N = -N;
  vec2 q = abs(N.x) > .6 ? vL.zy : vL.xy;
  vec4 n = texture(uNoise, q * 7.);
  float drop = 0.;
  if (uDirt.y > .3) for (int k = 0; k < 2; k++) {
    vec2 u = q * (k == 0 ? 150. : 290.);
    float col = floor(u.x), run = k == 0 ? uTime * (.2 + h1(col) * .9) * uRain : 0.;
    u.y += run;
    vec2 c = floor(u), r = h2(c + float(k) * 7.), d = fract(u) - .25 - r * .5;
    d.y *= k == 0 ? .6 : 1.;
    float R = .12 + .2 * r.x, m = length(d);
    if (r.y < uDirt.y * .75 && m < R) {
      N = normalize(N + (abs(N.x) > .6 ? vec3(0, d.y, d.x) : vec3(d, 0)) / R * .6);
      drop = 1.;
    }
  }
  float nv = max(dot(N, V), 0.), F = .05 + .95 * pow(1. - nv, 5.);
  vec3 R = reflect(-V, N);
  float sh = shade(vP, N) * dapple(vP);
  vec3 c = env(R, .04) * F + uSunCol * sh * glare(N, V, uSun, .09, vec3(.05));
  float a = mix(.40, .55, drop);
  float dust = smoothstep(.55, .9, n.r + uDirt.x * .35) * .18 + smoothstep(.172, .158, vL.y) * uDirt.x *
      .35, frost = uDirt.z * smoothstep(.55, .95, n.g * .5 + smoothstep(.178, .160, vL.y) + .2);
  vec3 film = mix(vec3(.20, .16, .12), vec3(.8, .85, .92), step(.02, uDirt.z)) * (uSkyLow * .6 + uSunCol *
      .25 * sh);
  float f = max(dust, frost * .8);
  c = c * (1. - f) + film * f;
  a = max(max(a, F), f);
  o = vec4(haze(c / a + .004, vP) * a, a);
}
