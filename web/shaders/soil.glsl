//! corners
uniform mat4 uInvVP;
uniform vec3 uEye;
uniform vec2 uClip;
out vec2 vT;
out vec3 vRay;
void main() {
  vec2 p = vec2((gl_VertexID << 1) & 2, gl_VertexID & 2) * 2. - 1.;
  vT = p * .5 + .5;
  vec4 a = uInvVP * vec4(p, 1., 1.);
  vRay = (a.xyz / a.w - uEye) / uClip.y;
  gl_Position = vec4(p, 0., 1.);
}

//! colours
#define ONE_LANE
#include "common/sky.glsl"
#include "common/light.glsl"
#include "common/grid.glsl"
#include "common/scans.glsl"
#include "common/wild.glsl"
#include "common/nooks.glsl"
#include "common/mirror.glsl"
in vec2 vT;
in vec3 vRay;
vec3 vP;
const float uFar = 0.;
const vec3 vN = vec3(0, 1, 0);
const vec2 uHole = vec2(9e3);
uniform highp sampler2D uZ;
uniform vec2 uClip;
#include "common/land_tools.glsl"
void main() {
  ivec2 at = ivec2(gl_FragCoord.xy);
  float z = texelFetch(uZ, at, 0).r;
  if (z >= 1.) {
    ivec2 m = textureSize(uZ, 0) - 1;
    for (int i = 0; i < 4; i++) z =
        min(z, texelFetch(uZ, clamp(at + ivec2(i < 2 ? i * 2 - 1 : 0, i < 2 ? 0 : i * 2 - 5), ivec2(0), m),
        0).r);
  }
  vP = uEye + vRay * (uClip.x * uClip.y / (uClip.y - z * (uClip.y - uClip.x)));
#include "common/land_main.glsl"
