//! corners
#include "common/grid.glsl"
uniform mat4 uVP;
uniform float uTime;
uniform vec3 uAt, uRight, uUp;
uniform vec4 uPool[3];
uniform float uLevel[3];
out vec2 vT;
out float vA;
flat out float vK;
vec2 h2(vec2 p) {
  return fract(sin(vec2(dot(p, vec2(127.1, 311.7)), dot(p, vec2(269.5, 183.3)))) * 43758.5453);
}
void main() {
  float i = float(gl_InstanceID);
  vec2 q = vec2(gl_VertexID & 1, gl_VertexID >> 1) * 2. - 1.;
  float t = uTime * 3.2 + h2(vec2(i, 3.)).x * 7., n = floor(t), f = t - n;
  vec2 r = h2(vec2(i, n)), at = uAt.xz + (r - .5) * vec2(3.4, 2.4);
  vec4 on = skin(at);
  float y = max(ground(at).r + on.r, solid(at)), water = smoothstep(0., .001, on.a);
  for (int k = 0; k < 3; k++) {
    vec4 p = uPool[k];
    if (at.x > p.x && at.x < p.y && abs(at.y - middle(at.x)) < p.w && uLevel[k] > y) {
      y = uLevel[k];
      water = 1.;
    }
  }
  vec3 p = vec3(at.x, y + .0015, at.y);
  vK = mod(i, 3.);
  if (vK < .5) {
    float R = .003 + .012 * f;
    p.xz += q * R;
    vA = (1. - f) * .42 * water;
  } else {
    vec2 a = h2(vec2(i, n + 9.)) - .5;
    float s = .0011;
    p += vec3(a.x * .03, .030, a.y * .03) * f * 1.3;
    p.y -= .045 * f * f;
    p += (uRight * q.x + uUp * q.y) * s;
    vA = (1. - f) * .7;
  }
  vT = q;
  gl_Position = onGrid(at) ? uVP * vec4(p, 1.) : vec4(2, 2, 2, 1);
}

//! colours
in vec2 vT;
in float vA;
flat in float vK;
uniform float uMuch;
uniform vec3 uSkyLow;
out vec4 o;
void main() {
  float r = length(vT), a = vA * uMuch * (vK < .5 ? smoothstep(1., .85, r) * smoothstep(.55, .85, r) :
      smoothstep(1., .4, r));
  o = vec4(uSkyLow * 1.3 * a, a);
}
