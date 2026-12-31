//! corners
#include "common/sky.glsl"
#include "common/grid.glsl"
#include "common/wild.glsl"
in vec3 aPos, aNrm;
uniform mat4 uVP;
uniform vec2 uShift;
const float uFar = 1.;
out vec3 vP, vN;
void main() {
  vec3 p = aPos;
  if (uFar < .5) {
    p.xz += uShift;
    p.z += middle(p.x);
    p.y = ground(p.xz).r + skin(p.xz).r;
  } else {
    vec4 w = wild(p);
    p.y += w.r * w.a;
    vec2 q = p.xz - uGrid.xy - vec2(0, middle(p.x));
    float e = min(min(q.x, uGrid.z * uCell - q.x), min(q.y, uGrid.w * uCell - q.y));
    if (e > .05) p.y -= min(.02 + max(e - .2, 0.) * 1.5, .3);
  }
  vP = p;
  vN = aNrm;
  gl_Position = uVP * vec4(p, 1.);
}

//! colours
#include "common/sky.glsl"
#include "common/light.glsl"
#include "common/grid.glsl"
#include "common/scans.glsl"
#include "common/wild.glsl"
#include "common/nooks.glsl"
#include "common/mirror.glsl"
  in vec3 vP, vN;
  const float uFar = 1.;
  uniform vec2 uHole;
#include "common/land_tools.glsl"
void main() {
#include "common/land_main.glsl"
