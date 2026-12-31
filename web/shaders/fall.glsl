//! corners
#include "common/sky.glsl"
uniform mat4 uVP;
uniform vec3 uRight, uUp, uBox, uAhead;
uniform float uKind, uPixel;
uniform vec2 uIris;
out vec2 vT;
out float vA;
flat out vec3 vC;
vec3 seed(float i) {
  return fract(sin(vec3(i * 12.9898, i * 78.233, i * 39.425)) * 43758.5453);
}
void main() {
  float i = float(gl_InstanceID);
  vec2 q = vec2(gl_VertexID & 1, gl_VertexID >> 1) * 2. - 1.;
  vec3 r = seed(i + 1.), r2 = seed(i + 5000.), B = uBox, C = uEye + uAhead;
  vec3 v = uKind < .5 ? vec3(-.9 * uWind, -4.6 - r2.x * 1.4, .5 * uWind) : uKind < 1.5 ?
      vec3(-.22 * uWind, -.26 - .22 * r2.x, .16 * uWind) : vec3(-.05, .012 - .02 * r2.x, .02);
  vec3 p = r * B + v * uTime;
  if (uKind > .5) p += vec3(sin(uTime * (.8 + r2.y) + i), .3 * sin(uTime * .9 + i * 2.),
      cos(uTime * (.7 + r2.z) + i * 1.7)) * (uKind < 1.5 ? .035 : .06);
  p = mod(p - C + B * .5, B) + C - B * .5;
  float d = distance(p, uEye), px = uPixel * d;
  vec3 dir = (p - uEye) / d, at = p;
  float edge = smoothstep(.5, .4, max(abs(p.x - C.x) / B.x, abs(p.z - C.z) / B.z)) *
      (uKind < .5 ? smoothstep(.25, .8, d) : smoothstep(.12, .3, d));
  if (uKind < .5) {
    vec3 u = normalize(v), s = normalize(cross(u, dir));
    float w = max(.00055, px * .7);
    p += s * q.x * w + u * q.y * .042 * (.6 + r2.y * .8);
    vA = edge * min(1., .00055 / w) * .30;
  } else {
    float blur = abs(d - uIris.x) / uIris.x * uIris.y, z = (uKind < 1.5 ? .0022 + .0034 * r2.y * r2.y :
        uKind > 2.5 ? .0034 : .0006 + .0006 * r2.y) , w = max(z + blur, px) + (uKind > 2.5 ? .006 * d : 0.);
    p += (uRight * q.x + uUp * q.y) * w;
    vA = edge * clamp(z * z / (w * w) * 3.2, .0, 1.);
    if (uKind > 1.5) vA *= uKind > 2.5 ? pow(max(sin(uTime * (.5 + r2.x * .5) + i * 3.), 0.), 3.) * 3. :
        .5 + .5 * sin(uTime * 1.5 + i * 3.);
  }
  vT = q;
  vC = haze(uKind < .5 ? uSkyLow * 1.25 + uWood * .5 + uSunCol * .3 : uKind < 1.5 ? uSkyLow * 1.15 +
      uSkyTop * .45 + uSunCol * .6 * dapple(at) : uSunCol * (uKind > 2.5 ? 1. : dapple(at)) * 1.6, at);
  gl_Position = uVP * vec4(p, 1.);
}

//! colours
in vec2 vT;
in float vA;
flat in vec3 vC;
uniform float uKind, uMuch;
out vec4 o;
void main() {
  float a = vA * uMuch, r = length(vT);
  vec3 c = vC;
  if (uKind < .5) a *= (1. - vT.x * vT.x) * (1. - vT.y * vT.y);
  else if (uKind < 1.5) a *= smoothstep(1., .55, r);
  else a *= uKind > 2.5 ? exp(-r * r * 5.) * (1. - r * r) * 1.6 : smoothstep(1., .5, r) * .8;
  o = uKind > 1.5 ? vec4(c * a, 0.) : vec4(c * a, a);
}
