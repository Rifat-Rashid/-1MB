//! corners
in vec3 aPos;
in vec4 iA, iB, iC;
uniform mat4 uVP;
uniform vec3 uRight, uUp, uEye;
out vec2 vT;
out vec4 vC;
flat out float vK;
out vec3 vP;
void main() {
  vec2 q = aPos.xz * 2.;
  vec3 v = iC.xyz, d = normalize(iA.xyz - uEye), r = uRight, u = uUp;
  float s = length(v);
  if (s > .001) {
    u = v / s;
    r = normalize(cross(u, d));
    u *= 1. + s;
  }
  vec3 p = iA.xyz + (r * q.x + u * q.y) * iA.w;
  vT = q;
  vC = iB;
  vK = iC.w;
  vP = p;
  gl_Position = uVP * vec4(p, 1.);
}

//! colours
#include "common/sky.glsl"
in vec2 vT;
in vec4 vC;
flat in float vK;
in vec3 vP;
out vec4 o;
void main() {
  float r = length(vT);
  if (r > 1.) discard;
  vec3 c = vC.rgb, L = uSkyLow * .7 + uSunCol * .55 * dapple(vP);
  float a = vC.a;
  if (vK < .5) {
    vec4 n = texture(uNoise, vT * .035 + vC.rg * 9.);
    r += (n.r - .5) * .9;
    a *= smoothstep(1., .82, r);
    vec3 m = normalize(vec3(vT.x + n.g - .5, vT.y * .8 + .35 + n.r - .5, .55));
    c *= (uSkyLow * (.35 + .35 * m.y) + uSunCol * .30 * max(m.y, 0.) * dapple(vP)) * .8;
    c += uSkyTop * .035 * pow(max(m.y, 0.), 6.);
  } else if (vK < 1.5) {
    a *= smoothstep(1., .5, r);
    c = env(normalize(vec3(vT.x, .4 + vT.y, .3)), .2) * .7 + uSunCol * .5 *
        smoothstep(.5, .2, length(vT - vec2(-.2, .35)));
  } else if (vK < 2.5) {
    a *= exp(-r * r * 3.) - .05;
    c *= L;
  } else {
    a *= smoothstep(1., .1, r);
  }
  a = clamp(a, 0., 1.);
  o = vK > 2.5 ? vec4(c * a, 0.) : vec4(haze(c, vP) * a, a);
}
